#include "PluginProcessor.h"
#include "PluginEditor.h"

// ---------------------------------------------------------------------------
juce::AudioProcessorValueTreeState::ParameterLayout TunezProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto pct = [] (float v, int) { return String (juce::roundToInt (v * 100.f)) + "%"; };

    for (int m = 0; m < NUM_MACROS; ++m)
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { macroId (m), 1 }, macroName (m),
                                                           NormalisableRange<float> (0.f, 1.f), 0.f,
                                                           AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "randomize", 1 }, "Randomize", false));
    return layout;
}

// ---------------------------------------------------------------------------
TunezProcessor::TunezProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    fx[FX_HALF] = std::make_unique<HalftimeFx>();
    fx[FX_STR] = std::make_unique<StretchFx>();
    fx[FX_TST] = std::make_unique<TapeStopFx>();
    fx[FX_REV] = std::make_unique<ReverseFx>();
    fx[FX_STU] = std::make_unique<StutterFx>();
    fx[FX_VOL] = std::make_unique<VolumeFx>();
    fx[FX_PAN] = std::make_unique<PanFx>();
    fx[FX_WID] = std::make_unique<WidthFx>();
    fx[FX_SCR] = std::make_unique<ScrambleFx>();
    fx[FX_WOB] = std::make_unique<WobbleFx>();
    fx[FX_FLT] = std::make_unique<FilterFx>();
    fx[FX_PIT] = std::make_unique<PitchFx>();
    fx[FX_PHA] = std::make_unique<PhaserFx>();
    fx[FX_FL] = std::make_unique<FlangerFx>();
    fx[FX_VERB] = std::make_unique<ReverbFx>();
    fx[FX_RVB] = std::make_unique<RevVerbFx>();
    fx[FX_DL] = std::make_unique<DelayFx>();
    fx[FX_GRN] = std::make_unique<GranularFx>();

    for (int m = 0; m < NUM_MACROS; ++m)
        macroPtr[(size_t) m] = apvts.getRawParameterValue (macroId (m));
    for (auto& a : activity)
        a.store (0.f);

    rng.setSeedRandomly();
    generatePreset (slots[0]);   // so the knobs do something right away
    recipeIndex.store (slots[0].recipe);
}

TunezProcessor::~TunezProcessor()
{
    cancelPendingUpdate();
}

bool TunezProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
           && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TunezProcessor::prepareToPlay (double sr, int block)
{
    for (auto& e : fx)
        e->prepare (sr, block);
    tailLeft.fill (0);
    smoothInit = false;
    lastRandomizeParam = false;
}

// ---------------------------------------------------------------------------
void TunezProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nc = juce::jmin (2, buffer.getNumChannels());

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, n);

    // Automatable "Randomize" trigger (rising edge)
    const bool r = apvts.getRawParameterValue ("randomize")->load() > 0.5f;
    if (r && ! lastRandomizeParam)
        triggerAsyncUpdate();
    lastRandomizeParam = r;

    // Transport info
    Ctx c;
    c.sr = getSampleRate();
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())
                c.bpm = juce::jlimit (30.0, 400.0, *bpm);
            if (auto q = pos->getPpqPosition())
            {
                c.ppq = *q;
                c.hasPpq = true;
            }
            c.playing = pos->getIsPlaying();
        }
    }

    // Current preset + the four macro knobs -> parameters of every effect
    const Preset cur = slots[activeSlot.load()];
    float macro[NUM_MACROS];
    for (int m = 0; m < NUM_MACROS; ++m)
        macro[m] = macroPtr[(size_t) m]->load();

    P p;
    const auto& defs = effectDefs();
    for (int e = 0; e < NUM_FX; ++e)
    {
        float amt = 0.f;
        for (int m = 0; m < NUM_MACROS; ++m)
            amt += cur.sens[e][m] * macro[m];
        amt = juce::jlimit (0.f, 1.f, amt);
        p.v[e][0] = amt;
        const float own = macro[defs[(size_t) e].macro] - 0.5f;
        for (int k = 1; k < defs[(size_t) e].numParams; ++k)
            p.v[e][k] = juce::jlimit (0.f, 1.f, cur.base[e][k] + cur.mod[e][k] * own);
        activity[(size_t) e].store (amt);
    }
    for (int k = 0; k < 3; ++k)
        for (int i = 0; i < 16; ++i)
            p.curve[k][i] = cur.curve[k][i];

    // Glide all settings (not the amounts, which the effects smooth themselves) towards their
    // new values over ~80 ms, so Randomize and the knobs never make clicks.
    if (! smoothInit)
    {
        smoothP = p;
        smoothInit = true;
    }
    else
    {
        const float k = 1.f - std::exp (-(float) n / (0.08f * (float) c.sr));
        for (int e = 0; e < NUM_FX; ++e)
            for (int j = 1; j < MAX_PARAMS; ++j)
                smoothP.v[e][j] += (p.v[e][j] - smoothP.v[e][j]) * k;
        for (int e = 0; e < NUM_FX; ++e)
            smoothP.v[e][0] = p.v[e][0];
        for (int cv = 0; cv < 3; ++cv)
            for (int i = 0; i < 16; ++i)
                smoothP.curve[cv][i] += (p.curve[cv][i] - smoothP.curve[cv][i]) * k;
    }
    p = smoothP;

    // Effect chain in the preset's order. Effects that are off are skipped once their
    // tail has died away, which keeps the CPU load low.
    const int tailSamples = (int) (c.sr * 4.0);
    for (int i = 0; i < NUM_FX; ++i)
    {
        const int idx = juce::jlimit (0, NUM_FX - 1, cur.order[i]);
        if (p.v[idx][0] > 0.002f)
            tailLeft[(size_t) idx] = tailSamples;
        else
            tailLeft[(size_t) idx] -= n;
        if (tailLeft[(size_t) idx] > 0)
            fx[(size_t) idx]->process (buffer, c, p);
    }

    // Safety + level meter for the UI
    float peak = 0.f;
    for (int ch = 0; ch < nc; ++ch)
    {
        float* d = buffer.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            float out = d[i];
            if (! std::isfinite (out))
                out = 0.f;
            out = juce::jlimit (-8.f, 8.f, out);
            d[i] = out;
            peak = juce::jmax (peak, std::abs (out));
        }
    }
    outLevel.store (juce::jmax (juce::jmin (1.f, peak * 1.5f), outLevel.load() * 0.9f));
}

// ---------------------------------------------------------------------------
// Preset generator: this is what the RANDOMIZE button does
// ---------------------------------------------------------------------------
static void makeCurve (float* c, juce::Random& rng)
{
    const int style = rng.nextInt (4);
    const float k = (float) (1 << rng.nextInt (3));
    for (int i = 0; i < 16; ++i)
    {
        const float x = (float) i / 16.f;
        switch (style)
        {
            case 0:  c[i] = rng.nextFloat() < 0.35f ? 0.05f + 0.2f * rng.nextFloat() : 0.55f + 0.45f * rng.nextFloat(); break;  // chop
            case 1:  c[i] = rng.nextBool() ? std::pow (x, 1.4f) : 1.f - std::pow (x, 1.4f); break;                            // ramp
            case 2:  c[i] = 0.1f + 0.9f * std::pow ((float) (i % 4) / 4.f, 0.7f); break;                                    // pump
            default: c[i] = 0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * x * k); break;                      // wave
        }
        c[i] = juce::jlimit (0.f, 1.f, c[i]);
    }
}

void TunezProcessor::generatePreset (Preset& pr)
{
    pr = Preset {};
    const auto& defs = effectDefs();

    std::array<bool, NUM_FX> on {};
    int recipe = -1;
    if (rng.nextFloat() < 0.6f)
    {
        recipe = rng.nextInt ((int) recipes().size());
        for (int e : recipes()[(size_t) recipe].fx)
            on[(size_t) e] = true;
    }
    pr.recipe = recipe;

    const float pOn = recipe >= 0 ? 0.07f : 0.22f;
    for (int e = 0; e < NUM_FX; ++e)
        if (! on[(size_t) e] && rng.nextFloat() < pOn)
            on[(size_t) e] = true;

    // every knob must control at least one effect
    for (int m = 0; m < NUM_MACROS; ++m)
    {
        bool has = false;
        std::vector<int> group;
        for (int e = 0; e < NUM_FX; ++e)
            if (defs[(size_t) e].macro == m)
            {
                group.push_back (e);
                has |= on[(size_t) e];
            }
        if (! has)
            on[(size_t) group[(size_t) rng.nextInt ((int) group.size())]] = true;
    }

    for (int e = 0; e < NUM_FX; ++e)
    {
        const auto& d = defs[(size_t) e];
        if (on[(size_t) e])
        {
            pr.sens[e][d.macro] = 0.7f + 0.3f * rng.nextFloat();
            if (rng.nextFloat() < 0.3f)
                pr.sens[e][(d.macro + 1 + rng.nextInt (3)) % NUM_MACROS] = 0.25f + 0.3f * rng.nextFloat();
        }
        for (int k = 1; k < d.numParams; ++k)
        {
            pr.base[e][k] = (k == d.chanceIdx) ? 0.35f + 0.65f * rng.nextFloat() : rng.nextFloat();
            pr.mod[e][k] = rng.nextBool() ? 0.f : (rng.nextFloat() - 0.5f) * 0.8f;
        }
    }

    // musical pitch intervals instead of random detune
    static const float semis[] = { -12.f, -7.f, -5.f, 5.f, 7.f, 12.f };
    pr.base[FX_PIT][1] = 0.5f + semis[rng.nextInt (6)] / 24.f;
    pr.mod[FX_PIT][1] = 0.f;
    static const float gsem[] = { -12.f, -7.f, 0.f, 0.f, 5.f, 7.f, 12.f };
    pr.base[FX_GRN][3] = 0.5f + gsem[rng.nextInt (7)] / 48.f;
    pr.mod[FX_GRN][3] = 0.f;

    // processing order: shuffled, usually with the space effects last
    std::array<int, NUM_FX> o;
    for (int i = 0; i < NUM_FX; ++i)
        o[(size_t) i] = i;
    for (int i = NUM_FX - 1; i > 0; --i)
        std::swap (o[(size_t) i], o[(size_t) rng.nextInt (i + 1)]);
    if (rng.nextFloat() < 0.75f)
        std::stable_partition (o.begin(), o.end(), [&] (int e) { return defs[(size_t) e].macro != 3; });
    for (int i = 0; i < NUM_FX; ++i)
        pr.order[i] = o[(size_t) i];

    for (int k = 0; k < 3; ++k)
        makeCurve (pr.curve[k], rng);
}

void TunezProcessor::publish (const Preset& p)
{
    const int next = (activeSlot.load() + 1) % 3;
    slots[next] = p;
    activeSlot.store (next);
    recipeIndex.store (p.recipe);
}

void TunezProcessor::setParam (const juce::String& id, float value01)
{
    if (auto* prmt = apvts.getParameter (id))
    {
        prmt->beginChangeGesture();
        prmt->setValueNotifyingHost (juce::jlimit (0.f, 1.f, value01));
        prmt->endChangeGesture();
    }
}

void TunezProcessor::handleAsyncUpdate()
{
    Snapshot s;
    s.preset = slots[activeSlot.load()];
    for (int m = 0; m < NUM_MACROS; ++m)
        s.macros[(size_t) m] = macroPtr[(size_t) m]->load();
    history.push_back (s);
    if (history.size() > 32)
        history.erase (history.begin());

    Preset pr;
    generatePreset (pr);
    publish (pr);
    for (int m = 0; m < NUM_MACROS; ++m)
        setParam (macroId (m), 0.45f + 0.5f * rng.nextFloat());
}

void TunezProcessor::requestBack()
{
    if (history.empty())
        return;
    const auto s = history.back();
    history.pop_back();
    publish (s.preset);
    for (int m = 0; m < NUM_MACROS; ++m)
        setParam (macroId (m), s.macros[(size_t) m]);
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
juce::String TunezProcessor::presetToString (const Preset& p)
{
    juce::StringArray a;
    for (int e = 0; e < NUM_FX; ++e)
        for (int m = 0; m < NUM_MACROS; ++m)
            a.add (juce::String (p.sens[e][m], 4));
    for (int e = 0; e < NUM_FX; ++e)
        for (int k = 0; k < MAX_PARAMS; ++k)
            a.add (juce::String (p.base[e][k], 4));
    for (int e = 0; e < NUM_FX; ++e)
        for (int k = 0; k < MAX_PARAMS; ++k)
            a.add (juce::String (p.mod[e][k], 4));
    for (int e = 0; e < NUM_FX; ++e)
        a.add (juce::String (p.order[e]));
    for (int k = 0; k < 3; ++k)
        for (int i = 0; i < 16; ++i)
            a.add (juce::String (p.curve[k][i], 4));
    a.add (juce::String (p.recipe));
    return a.joinIntoString (",");
}

bool TunezProcessor::presetFromString (const juce::String& s, Preset& out)
{
    const auto t = juce::StringArray::fromTokens (s, ",", "");
    const int expected = NUM_FX * NUM_MACROS + 2 * NUM_FX * MAX_PARAMS + NUM_FX + 48 + 1;
    if (t.size() != expected)
        return false;

    Preset p;
    int i = 0;
    for (int e = 0; e < NUM_FX; ++e)
        for (int m = 0; m < NUM_MACROS; ++m)
            p.sens[e][m] = t[i++].getFloatValue();
    for (int e = 0; e < NUM_FX; ++e)
        for (int k = 0; k < MAX_PARAMS; ++k)
            p.base[e][k] = t[i++].getFloatValue();
    for (int e = 0; e < NUM_FX; ++e)
        for (int k = 0; k < MAX_PARAMS; ++k)
            p.mod[e][k] = t[i++].getFloatValue();

    std::array<bool, NUM_FX> seen {};
    for (int e = 0; e < NUM_FX; ++e)
    {
        const int v = t[i++].getIntValue();
        if (v < 0 || v >= NUM_FX || seen[(size_t) v])
            return false;
        seen[(size_t) v] = true;
        p.order[e] = v;
    }
    for (int k = 0; k < 3; ++k)
        for (int j = 0; j < 16; ++j)
            p.curve[k][j] = juce::jlimit (0.f, 1.f, t[i++].getFloatValue());
    p.recipe = t[i++].getIntValue();
    if (p.recipe >= (int) recipes().size())
        p.recipe = -1;
    out = p;
    return true;
}

void TunezProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", presetToString (slots[activeSlot.load()]), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void TunezProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (vt);
            Preset p;
            if (presetFromString (vt.getProperty ("preset").toString(), p))
                publish (p);
        }
    }
}

juce::AudioProcessorEditor* TunezProcessor::createEditor()
{
    return new TunezEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TunezProcessor();
}
