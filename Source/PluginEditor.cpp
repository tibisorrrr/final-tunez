#include "PluginEditor.h"

namespace
{
namespace Colours = juce::Colours;
using juce::Colour;
using juce::Graphics;
using juce::Path;
using juce::PathStrokeType;
using juce::Point;
using juce::Rectangle;

constexpr float kPi = juce::MathConstants<float>::pi;
const Colour kInk = Colours::black;
const Colour kCream (0xfffaf0cf);

// Reference layout (everything is scaled from this when the window is resized)
constexpr float kRefW = 1200.f, kRefH = 760.f;
constexpr float kKnobW = 295.f, kKnobH = 354.f, kKnobX0 = 20.f, kKnobY = 135.f;

juce::Font toon (float size)
{
    return juce::Font (juce::FontOptions ("Comic Sans MS", size, juce::Font::bold));
}

void drawToonText (Graphics& g, const juce::String& s, Rectangle<float> r, juce::Justification j, Colour fill, float outline = 2.f)
{
    g.setColour (kInk);
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
            if (dx != 0 || dy != 0)
                g.drawText (s, r.translated ((float) dx * outline, (float) dy * outline), j, false);
    g.setColour (fill);
    g.drawText (s, r, j, false);
}

void outlineFill (Graphics& g, const Path& p, Colour fill, float w = 4.f)
{
    g.setColour (fill);
    g.fillPath (p);
    g.setColour (kInk);
    g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
}

void outlineEllipse (Graphics& g, Rectangle<float> r, Colour fill, float w = 4.f)
{
    g.setColour (fill);
    g.fillEllipse (r);
    g.setColour (kInk);
    g.drawEllipse (r, w);
}

Path starPath (Point<float> c, int points, float inner, float outer, float rot = 0.f)
{
    Path p;
    p.addStar (c, points, inner, outer, rot);
    return p;
}

// white cartoon glove with a wavy "rubber hose" arm
void drawArm (Graphics& g, Point<float> from, Point<float> ctrl, Point<float> to)
{
    Path p;
    p.startNewSubPath (from);
    p.quadraticTo (ctrl, to);
    g.setColour (kInk);
    g.strokePath (p, PathStrokeType (5.f, PathStrokeType::curved, PathStrokeType::rounded));
    outlineEllipse (g, Rectangle<float> (22.f, 22.f).withCentre (to), Colours::white, 3.5f);
}
} // namespace

// ===========================================================================
// ToonButton (no animation: just a flat colour change while pressed)
// ===========================================================================
void ToonButton::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (juce::jmax (3.f, getHeight() * 0.05f));
    const float corner = r.getHeight() * 0.28f;
    const float line = juce::jmax (2.5f, r.getHeight() * 0.05f);
    const bool on = isEnabled();

    g.setColour (kInk);
    g.fillRoundedRectangle (r.translated (0.f, line * 1.2f), corner);
    Colour face = colour;
    if (! on)
        face = Colour (0xff8b8b8b);
    else if (down)
        face = colour.darker (0.25f);
    else if (over)
        face = colour.brighter (0.12f);
    g.setColour (face);
    g.fillRoundedRectangle (r, corner);
    g.setColour (Colours::white.withAlpha (0.25f));
    g.fillRoundedRectangle (r.reduced (r.getHeight() * 0.1f, r.getHeight() * 0.07f).withHeight (r.getHeight() * 0.3f), corner * 0.6f);
    g.setColour (kInk);
    g.drawRoundedRectangle (r, corner, line);

    g.setFont (toon (r.getHeight() * 0.42f));
    drawToonText (g, getButtonText(), r, juce::Justification::centred, Colours::white, juce::jmax (1.5f, r.getHeight() * 0.02f));
}

// ===========================================================================
// ActiveStrip
// ===========================================================================
void ActiveStrip::paint (Graphics& g)
{
    const auto& defs = effectDefs();
    static const uint32_t macroCols[4] = { 0xff2fd6c2, 0xffff6a2b, 0xff8ee04a, 0xff5b9bff };
    const int cols = 9, rows = 2;
    const float cw = (float) getWidth() / (float) cols;
    const float rh = (float) getHeight() / (float) rows;

    g.setFont (toon (rh * 0.42f));
    for (int e = 0; e < NUM_FX; ++e)
    {
        const auto cell = Rectangle<float> ((float) (e % cols) * cw, (float) (e / cols) * rh, cw, rh).reduced (3.f, 2.f);
        const bool active = proc.activity[(size_t) e].load() > 0.02f;
        g.setColour (active ? Colour (macroCols[defs[(size_t) e].macro]) : Colour (0x55000000));
        g.fillRoundedRectangle (cell, cell.getHeight() * 0.4f);
        g.setColour (kInk.withAlpha (active ? 1.f : 0.5f));
        g.drawRoundedRectangle (cell, cell.getHeight() * 0.4f, 2.f);
        g.setColour (active ? kInk : Colours::white.withAlpha (0.55f));
        g.drawText (defs[(size_t) e].name, cell, juce::Justification::centred, false);
    }
}

// ===========================================================================
// CharKnob
// ===========================================================================
CharKnob::CharKnob (int t, const juce::String& n, const juce::String& cap, Colour dial, const Anim& a)
    : type (t), name (n), caption (cap), dialColour (dial), anim (a)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setPopupDisplayEnabled (true, true, nullptr);
    setRotaryParameters (1.2f * kPi, 2.8f * kPi, true);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

Point<float> CharKnob::lookOffset (Point<float> eye, float maxDist) const
{
    const Point<float> m ((getMouseXYRelative().toFloat().x - offX) / scale, getMouseXYRelative().toFloat().y / scale);
    Point<float> d = m - eye;
    const float len = d.getDistanceFromOrigin();
    if (len < 1.f)
        return { 0.f, 0.f };
    return d * (std::min (len * 0.2f, maxDist) / len);
}

void CharKnob::drawDial (Graphics& g, float cx, float cy, float R, float prop)
{
    const float a0 = 1.2f * kPi, a1 = 2.8f * kPi;
    Path track;
    track.addCentredArc (cx, cy, R, R, 0.f, a0, a1, true);
    g.setColour (kInk);
    g.strokePath (track, PathStrokeType (16.f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colour (0xff5a3d2b));
    g.strokePath (track, PathStrokeType (9.f, PathStrokeType::curved, PathStrokeType::rounded));

    const float a = a0 + (a1 - a0) * prop;
    if (prop > 0.003f)
    {
        Path v;
        v.addCentredArc (cx, cy, R, R, 0.f, a0, a, true);
        g.setColour (dialColour);
        g.strokePath (v, PathStrokeType (9.f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    g.setColour (kInk.withAlpha (0.45f));
    for (int i = 0; i <= 10; ++i)
    {
        const float ta = a0 + (a1 - a0) * (float) i / 10.f;
        g.drawLine (cx + (R + 12.f) * std::sin (ta), cy - (R + 12.f) * std::cos (ta),
                    cx + (R + 17.f) * std::sin (ta), cy - (R + 17.f) * std::cos (ta), 2.f);
    }

    const Point<float> pt (cx + R * std::sin (a), cy - R * std::cos (a));
    outlineEllipse (g, Rectangle<float> (26.f, 26.f).withCentre (pt), Colours::white, 3.5f);
    g.setColour (kInk);
    g.drawLine (pt.x - 6.f, pt.y - 1.f, pt.x + 6.f, pt.y - 1.f, 2.f);
}

void CharKnob::drawBonk (Graphics& g, float cx, float cy, float val, bool drag)
{
    const float lv = anim.level, t = anim.t;
    cy += std::sin (t * 3.f) * 3.f - lv * 4.f;

    for (int s = -1; s <= 1; s += 2)
    {
        const float lift = std::max (0.f, std::sin (t * 6.f + (float) s)) * 3.f * (0.4f + lv);
        outlineEllipse (g, Rectangle<float> (30.f, 17.f).withCentre ({ cx + (float) s * 26.f, cy + 58.f - lift }), Colour (0xffff8c42), 3.5f);
    }

    Path fuzz = starPath ({ cx, cy }, 26, 57.f, 66.f, 0.f).createPathWithRoundedCorners (5.f);
    fuzz.applyTransform (juce::AffineTransform::scale (1.f + 0.05f * lv, 1.f - 0.05f * lv, cx, cy + 50.f));
    outlineFill (g, fuzz, Colour (0xff2ec4b6), 4.f);
    g.setColour (Colour (0xff6eeadd).withAlpha (0.7f));
    g.fillEllipse (Rectangle<float> (60.f, 30.f).withCentre ({ cx - 14.f, cy - 38.f }));

    for (int i = -1; i <= 1; ++i)
    {
        Path p;
        const float bx = cx + (float) i * 11.f;
        p.startNewSubPath (bx, cy - 62.f);
        p.quadraticTo (bx + std::sin (t * 4.f + (float) i) * 9.f, cy - 80.f, bx + (float) i * 8.f + std::sin (t * 5.f + (float) i) * 10.f, cy - 92.f);
        g.setColour (kInk);
        g.strokePath (p, PathStrokeType (4.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const Point<float> eye (cx, cy - 10.f);
    const bool blink = std::fmod (t, 3.7f) < 0.12f;
    if (blink || drag)
    {
        g.setColour (kInk);
        g.drawLine (eye.x - 25.f, eye.y, eye.x + 25.f, eye.y, 5.f);
    }
    else
    {
        outlineEllipse (g, Rectangle<float> (58.f, 58.f).withCentre (eye), Colours::white, 4.f);
        const auto pc = eye + lookOffset (eye, 14.f);
        g.setColour (kInk);
        g.fillEllipse (Rectangle<float> (26.f, 26.f).withCentre (pc));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (8.f, 8.f).withCentre (pc + Point<float> (-4.f, -5.f)));
    }
    g.setColour (kInk);
    const float tilt = (val - 0.5f) * 16.f;
    g.drawLine (eye.x - 26.f, eye.y - 38.f - tilt, eye.x + 26.f, eye.y - 38.f + tilt, 6.f);

    const float open = 6.f + 18.f * lv + (drag ? 12.f : 0.f) + val * 6.f;
    const Point<float> mc (cx, cy + 40.f);
    g.setColour (kInk);
    g.fillEllipse (Rectangle<float> (46.f, open).withCentre (mc));
    g.setColour (Colour (0xffff5d73));
    g.fillEllipse (Rectangle<float> (24.f, open * 0.5f).withCentre ({ mc.x, mc.y + open * 0.18f }));
    g.setColour (Colours::white);
    g.fillRect (Rectangle<float> (26.f, std::min (8.f, open * 0.4f)).withPosition (mc.x - 13.f, mc.y - open * 0.5f + 1.f));
}

void CharKnob::drawSquig (Graphics& g, float cx, float cy, float val, bool drag)
{
    const float lv = anim.level, t = anim.t;
    cy += std::sin (t * 3.4f + 1.f) * 3.f - lv * 4.f;

    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::rotation (std::sin (t * 1.7f) * 0.07f + (val - 0.5f) * 0.12f, cx, cy + 62.f));

    for (int s = -1; s <= 1; s += 2)
    {
        const float sway = std::sin (t * 4.f + (float) s * 1.3f + lv * 3.f) * 12.f;
        const float bx = cx + (float) s * 16.f;
        Path p;
        p.startNewSubPath (bx, cy - 60.f);
        p.quadraticTo (bx + (float) s * 8.f + sway * 0.5f, cy - 82.f, bx + (float) s * 14.f + sway, cy - 98.f);
        g.setColour (kInk);
        g.strokePath (p, PathStrokeType (4.f, PathStrokeType::curved, PathStrokeType::rounded));
        outlineEllipse (g, Rectangle<float> (14.f, 14.f).withCentre ({ bx + (float) s * 14.f + sway, cy - 100.f }), Colour (0xffffe066), 3.5f);
    }
    for (int s = -1; s <= 1; s += 2)
        outlineEllipse (g, Rectangle<float> (34.f, 18.f).withCentre ({ cx + (float) s * 24.f, cy + 66.f }), Colour (0xffffd23f), 3.5f);

    Path body;
    body.addRoundedRectangle (cx - 42.f, cy - 62.f, 84.f, 130.f, 42.f);
    outlineFill (g, body, Colour (0xffff7b24), 4.f);
    g.setColour (Colour (0xffffc58a));
    g.fillEllipse (Rectangle<float> (52.f, 56.f).withCentre ({ cx, cy + 34.f }));

    for (int s = -1; s <= 1; s += 2)
    {
        const Point<float> ec (cx + (float) s * 21.f, cy - 22.f);
        outlineEllipse (g, Rectangle<float> (40.f, 40.f).withCentre (ec), Colours::white, 3.5f);
        Path sp;
        const float spin = t * (2.f + val * 6.f + (drag ? 5.f : 0.f)) * (float) -s;
        for (int i = 0; i <= 40; ++i)
        {
            const float th = (float) i * 0.16f, rr = th * 2.9f;
            const Point<float> pt (ec.x + rr * std::cos (th + spin), ec.y + rr * std::sin (th + spin));
            if (i == 0)
                sp.startNewSubPath (pt);
            else
                sp.lineTo (pt);
        }
        g.setColour (kInk);
        g.strokePath (sp, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float open = 6.f + 16.f * lv + (drag ? 10.f : 0.f);
    Path mouth;
    mouth.startNewSubPath (cx - 26.f, cy + 12.f);
    mouth.quadraticTo (cx, cy + 30.f + open, cx + 26.f, cy + 12.f);
    mouth.closeSubPath();
    outlineFill (g, mouth, kInk, 3.f);
    g.setColour (Colours::white);
    g.fillRect (Rectangle<float> (36.f, 7.f).withPosition (cx - 18.f, cy + 13.f));
    g.setColour (kInk);
    for (int i = 1; i < 4; ++i)
        g.drawLine (cx - 18.f + (float) i * 9.f, cy + 13.f, cx - 18.f + (float) i * 9.f, cy + 20.f, 1.5f);
}

void CharKnob::drawGloop (Graphics& g, float cx, float cy, float val, bool drag)
{
    const float lv = anim.level, t = anim.t;
    cy += std::sin (t * 2.8f + 0.5f) * 3.f - lv * 3.f;

    // body: dome with wobbly drips
    Path body;
    body.startNewSubPath (cx - 58.f, cy + 52.f);
    body.cubicTo (cx - 74.f, cy - 30.f, cx - 32.f, cy - 66.f, cx, cy - 66.f);
    body.cubicTo (cx + 32.f, cy - 66.f, cx + 74.f, cy - 30.f, cx + 58.f, cy + 52.f);
    for (int i = 0; i < 4; ++i)
    {
        const float x0 = cx + 58.f - (float) i * 29.f;
        const float drip = 10.f + 8.f * std::sin (t * 2.f + (float) i * 1.7f) + (i % 2 == 0 ? 8.f : 0.f);
        body.quadraticTo (x0 - 14.5f, cy + 52.f + drip * 2.f, x0 - 29.f, cy + 52.f);
    }
    body.closeSubPath();
    outlineFill (g, body, Colour (0xff7bd957), 4.f);
    g.setColour (Colour (0xff4fae3a));
    for (int i = 0; i < 3; ++i)
        g.fillEllipse (Rectangle<float> (12.f + (float) i * 3.f, 12.f + (float) i * 3.f).withCentre ({ cx - 30.f + (float) i * 30.f, cy + 20.f - (float) (i % 2) * 16.f }));
    g.setColour (Colours::white.withAlpha (0.5f));
    g.fillEllipse (Rectangle<float> (34.f, 16.f).withCentre ({ cx - 22.f, cy - 40.f }));

    // three eyes on stalks
    for (int i = -1; i <= 1; ++i)
    {
        const float sway = std::sin (t * 3.f + (float) i * 1.4f) * 4.f;
        const Point<float> base (cx + (float) i * 22.f, cy - 62.f);
        const Point<float> eye (cx + (float) i * 30.f + sway, cy - 90.f - (i == 0 ? 8.f : 0.f));
        Path st;
        st.startNewSubPath (base);
        st.quadraticTo (base.x + sway, (base.y + eye.y) * 0.5f, eye.x, eye.y + 8.f);
        g.setColour (kInk);
        g.strokePath (st, PathStrokeType (4.5f, PathStrokeType::curved, PathStrokeType::rounded));
        outlineEllipse (g, Rectangle<float> (26.f, 26.f).withCentre (eye), Colours::white, 3.5f);
        const auto pc = eye + lookOffset (eye, 6.f);
        g.setColour (kInk);
        g.fillEllipse (Rectangle<float> (11.f, 11.f).withCentre (pc));
    }

    // mouth
    const float open = 8.f + 16.f * lv + (drag ? 12.f : 0.f) + val * 6.f;
    Path m;
    m.startNewSubPath (cx - 30.f, cy + 8.f);
    m.quadraticTo (cx, cy + 22.f + open, cx + 30.f, cy + 8.f);
    m.closeSubPath();
    outlineFill (g, m, kInk, 3.f);
    g.setColour (Colour (0xffff5d73));
    g.fillEllipse (Rectangle<float> (26.f, open * 0.6f).withCentre ({ cx, cy + 16.f + open * 0.5f }));

    // little arms waving
    drawArm (g, { cx - 58.f, cy + 20.f }, { cx - 80.f, cy + 40.f }, { cx - 82.f, cy + 10.f + std::sin (t * 5.f) * 8.f * (0.4f + lv) });
    drawArm (g, { cx + 58.f, cy + 20.f }, { cx + 80.f, cy + 40.f }, { cx + 82.f, cy + 10.f + std::sin (t * 5.f + 2.f) * 8.f * (0.4f + lv) });
}

void CharKnob::drawZonk (Graphics& g, float cx, float cy, float val, bool drag)
{
    const float lv = anim.level, t = anim.t;
    cy += std::sin (t * 3.6f + 2.f) * 3.f - lv * 4.f;

    for (int s = -1; s <= 1; s += 2)
    {
        const float lift = std::max (0.f, std::sin (t * 5.f + (float) s * 1.5f)) * 3.f * (0.4f + lv);
        outlineEllipse (g, Rectangle<float> (38.f, 18.f).withCentre ({ cx + (float) s * 24.f, cy + 64.f - lift }), Colour (0xffffd23f), 3.5f);
    }

    drawArm (g, { cx - 50.f, cy + 6.f }, { cx - 76.f, cy + 30.f }, { cx - 78.f, cy + 14.f + std::sin (t * 4.f) * 8.f * (0.4f + lv) });
    drawArm (g, { cx + 50.f, cy + 6.f }, { cx + 76.f, cy + 30.f }, { cx + 78.f, cy + 14.f + std::sin (t * 4.f + 2.f) * 8.f * (0.4f + lv) });

    // horns
    for (int s = -1; s <= 1; s += 2)
    {
        Path h;
        h.addTriangle (cx + (float) s * 14.f, cy - 46.f, cx + (float) s * 38.f, cy - 46.f, cx + (float) s * 30.f + (float) s * 4.f * std::sin (t * 3.f), cy - 80.f);
        outlineFill (g, h, Colour (0xffffd23f), 3.5f);
    }

    Path body;
    body.addRoundedRectangle (cx - 54.f, cy - 50.f, 108.f, 112.f, 24.f);
    outlineFill (g, body, Colour (0xff4d8dff), 4.f);
    g.setColour (Colour (0xff8fb8ff).withAlpha (0.7f));
    g.fillRoundedRectangle (cx - 44.f, cy - 42.f, 40.f, 14.f, 7.f);

    const bool blink = std::fmod (t + 1.3f, 4.2f) < 0.12f;
    for (int s = -1; s <= 1; s += 2)
    {
        const Point<float> eye (cx + (float) s * 24.f, cy - 12.f);
        if (blink || drag)
        {
            g.setColour (kInk);
            g.drawLine (eye.x - 14.f, eye.y, eye.x + 14.f, eye.y, 4.5f);
        }
        else
        {
            outlineEllipse (g, Rectangle<float> (36.f, 36.f).withCentre (eye), Colours::white, 3.5f);
            const auto pc = eye + lookOffset (eye, 7.f);
            g.setColour (kInk);
            g.fillRect (Rectangle<float> (13.f, 13.f).withCentre (pc));
        }
    }

    const float open = 8.f + 18.f * lv + (drag ? 10.f : 0.f) + val * 5.f;
    const Rectangle<float> mouth (cx - 28.f, cy + 20.f, 56.f, open);
    g.setColour (kInk);
    g.fillRoundedRectangle (mouth, 6.f);
    g.setColour (Colours::white);
    g.fillRect (Rectangle<float> (13.f, std::min (11.f, open * 0.6f)).withPosition (cx - 18.f, mouth.getY() + 1.f));
    g.setColour (Colour (0xffff5d73));
    g.fillEllipse (Rectangle<float> (22.f, open * 0.45f).withCentre ({ cx + 8.f, mouth.getBottom() - open * 0.2f }));
}

void CharKnob::paint (Graphics& g)
{
    const float val = (float) valueToProportionOfLength (getValue());
    const bool drag = isMouseButtonDown();

    scale = std::min ((float) getWidth() / 250.f, (float) getHeight() / 300.f);
    offX = ((float) getWidth() - 250.f * scale) * 0.5f;
    g.addTransform (juce::AffineTransform::scale (scale).translated (offX, 0.f));

    const float cx = 125.f, cy = 122.f;
    drawDial (g, cx, cy, 100.f, val);
    switch (type)
    {
        case 0: drawBonk (g, cx, cy, val, drag); break;
        case 1: drawSquig (g, cx, cy, val, drag); break;
        case 2: drawGloop (g, cx, cy, val, drag); break;
        default: drawZonk (g, cx, cy, val, drag); break;
    }

    g.setFont (toon (30.f));
    drawToonText (g, name + "  " + juce::String (juce::roundToInt (val * 100.f)) + "%", Rectangle<float> (0.f, 228.f, 250.f, 36.f),
                  juce::Justification::centred, Colours::white, 2.f);
    g.setFont (toon (13.f));
    g.setColour (kInk.withAlpha (0.75f));
    g.drawText (caption, Rectangle<float> (0.f, 266.f, 250.f, 20.f), juce::Justification::centred, false);
}

// ===========================================================================
// Editor
// ===========================================================================
TunezEditor::TunezEditor (TunezProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setResizable (true, true);
    setResizeLimits (640, 405, 2400, 1520);
    getConstrainer()->setFixedAspectRatio ((double) kRefW / (double) kRefH);
    setSize (1200, 760);

    addAndMakeVisible (randomBtn);
    randomBtn.onClick = [this] { proc.requestRandomize(); };
    addAndMakeVisible (backBtn);
    backBtn.onClick = [this] { proc.requestBack(); };
    addAndMakeVisible (strip);

    for (int i = 0; i < 4; ++i)
    {
        addAndMakeVisible (knobs[i]);
        attach[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, macroId (i), knobs[i]);
    }

    startTimerHz (24);
}

TunezEditor::~TunezEditor()
{
    stopTimer();
}

void TunezEditor::timerCallback()
{
    anim.t += 1.f / 24.f;
    anim.level += (proc.outLevel.load() - anim.level) * 0.35f;

    for (auto& k : knobs)
        k.repaint();

    backBtn.setEnabled (proc.canGoBack());

    ++tick;
    const int ri = proc.recipeIndex.load();
    if (ri != recipeShown)
    {
        recipeShown = ri;
        repaint (0, (int) (556.f * (float) getWidth() / kRefW), getWidth(), (int) (36.f * (float) getWidth() / kRefW));
    }
    if (tick % 2 == 0)
        strip.repaint();
}

void TunezEditor::rebuildBackground()
{
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0)
        return;
    const float s = (float) w / kRefW;

    bg = juce::Image (juce::Image::RGB, w, h, true);
    Graphics g (bg);

    // warm sunburst
    g.setColour (Colour (0xffffb938));
    g.fillAll();
    {
        const float cx = (float) w * 0.5f, cy = (float) h * 0.45f, L = (float) (w + h);
        const int rays = 32;
        g.setColour (Colour (0xffff9a2e));
        for (int i = 0; i < rays; i += 2)
        {
            const float a0 = (float) i * 2.f * kPi / (float) rays, a1 = (float) (i + 1) * 2.f * kPi / (float) rays;
            Path wedge;
            wedge.addTriangle (cx, cy, cx + L * std::cos (a0), cy + L * std::sin (a0), cx + L * std::cos (a1), cy + L * std::sin (a1));
            g.fillPath (wedge);
        }
    }
    // halftone dots
    g.setColour (Colour (0x22e4262f));
    for (float y = 8.f * s; y < (float) h; y += 22.f * s)
        for (float x = ((int) (y / (22.f * s)) % 2 ? 19.f : 8.f) * s; x < (float) w; x += 22.f * s)
            g.fillEllipse (x - 3.f * s, y - 3.f * s, 6.f * s, 6.f * s);

    // title banner
    const Rectangle<float> ban (230.f * s, 12.f * s, 740.f * s, 112.f * s);
    g.setColour (kInk);
    g.fillRoundedRectangle (ban.translated (0.f, 6.f * s), 28.f * s);
    g.setColour (kCream);
    g.fillRoundedRectangle (ban, 28.f * s);
    g.setColour (kInk);
    g.drawRoundedRectangle (ban, 28.f * s, 5.f * s);

    static const char* letters[] = { "T", "U", "N", "E", "Z" };
    static const uint32_t cols[] = { 0xffe4262f, 0xff2fd6c2, 0xff7a5cff, 0xffff6a2b, 0xff3a8fd9 };
    static const float tilts[] = { -0.10f, 0.06f, -0.04f, 0.09f, -0.07f };
    static const float lifts[] = { 4.f, -5.f, 3.f, -4.f, 5.f };
    const float cell = 92.f * s;
    const float x0 = ban.getCentreX() - cell * 2.5f;
    for (int i = 0; i < 5; ++i)
    {
        juce::Graphics::ScopedSaveState ss (g);
        const float lx = x0 + (float) i * cell + cell * 0.5f, ly = ban.getCentreY() + lifts[i] * s;
        g.addTransform (juce::AffineTransform::rotation (tilts[i], lx, ly));
        g.setFont (toon (102.f * s));
        drawToonText (g, letters[i], Rectangle<float> (x0 + (float) i * cell, ly - 60.f * s, cell, 120.f * s),
                      juce::Justification::centred, Colour (cols[i]), 4.f * s);
    }
    // a few stars around the banner
    for (int i = 0; i < 3; ++i)
    {
        const float sx = (i == 0 ? 130.f : (i == 1 ? 1070.f : 1020.f)) * s, sy = (i == 0 ? 70.f : (i == 1 ? 50.f : 108.f)) * s;
        Path st = starPath ({ sx, sy }, 5, 13.f * s, 30.f * s, 0.2f * (float) i);
        g.setColour (kInk);
        g.strokePath (st, PathStrokeType (4.f * s, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colour (0xffffef5a));
        g.fillPath (st);
    }

    // cream cards behind the four characters
    for (int i = 0; i < 4; ++i)
    {
        const Rectangle<float> card ((kKnobX0 + (float) i * kKnobW + 5.f) * s, kKnobY * s, (kKnobW - 10.f) * s, kKnobH * s);
        g.setColour (kInk);
        g.fillRoundedRectangle (card.translated (0.f, 6.f * s), 26.f * s);
        g.setColour (kCream);
        g.fillRoundedRectangle (card, 26.f * s);
        g.setColour (kInk);
        g.drawRoundedRectangle (card, 26.f * s, 5.f * s);
    }

    // panel behind the effect lights
    const Rectangle<float> sp (40.f * s, 492.f * s, 1120.f * s, 68.f * s);
    g.setColour (kInk);
    g.fillRoundedRectangle (sp.translated (0.f, 5.f * s), 18.f * s);
    g.setColour (Colour (0xff3b2415));
    g.fillRoundedRectangle (sp, 18.f * s);
    g.setColour (kInk);
    g.drawRoundedRectangle (sp, 18.f * s, 4.f * s);
}

void TunezEditor::paint (Graphics& g)
{
    if (bg.isNull() || bg.getWidth() != getWidth() || bg.getHeight() != getHeight())
        rebuildBackground();
    g.drawImageAt (bg, 0, 0);

    const float s = (float) getWidth() / kRefW;
    const int ri = proc.recipeIndex.load();
    const juce::String tag = ri >= 0 ? ("combo: " + juce::String (recipes()[(size_t) ri].name)) : "freestyle";
    g.setFont (toon (22.f * s));
    drawToonText (g, tag, Rectangle<float> (300.f * s, 562.f * s, 600.f * s, 28.f * s), juce::Justification::centred, Colours::white, 2.f * s);
}

void TunezEditor::resized()
{
    const float s = (float) getWidth() / kRefW;
    auto sc = [s] (float x, float y, float w, float h) { return Rectangle<int> ((int) (x * s), (int) (y * s), (int) (w * s), (int) (h * s)); };

    for (int i = 0; i < 4; ++i)
        knobs[i].setBounds (sc (kKnobX0 + (float) i * kKnobW + 10.f, kKnobY + 6.f, kKnobW - 20.f, kKnobH - 12.f));

    strip.setBounds (sc (52.f, 498.f, 1096.f, 56.f));
    randomBtn.setBounds (sc (330.f, 596.f, 540.f, 128.f));
    backBtn.setBounds (sc (900.f, 634.f, 150.f, 56.f));
    bg = juce::Image();
}
