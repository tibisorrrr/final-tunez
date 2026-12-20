#pragma once
#include "PluginProcessor.h"

// Shared animation state, updated by the editor's timer
struct Anim
{
    float t = 0.f;      // seconds
    float level = 0.f;  // smoothed output level 0..1
};

// A big macro knob drawn as an original cartoon character holding a dial.
// type 0 = Bonk (fuzzy one-eyed blob), 1 = Squig (spiral-eyed noodle),
//      2 = Gloop (slime with eye stalks), 3 = Zonk (boxy blue monster)
class CharKnob : public juce::Slider
{
public:
    CharKnob (int type, const juce::String& name, const juce::String& caption, juce::Colour dial, const Anim& a);
    void paint (juce::Graphics&) override;

private:
    void drawBonk (juce::Graphics&, float cx, float cy, float val, bool drag);
    void drawSquig (juce::Graphics&, float cx, float cy, float val, bool drag);
    void drawGloop (juce::Graphics&, float cx, float cy, float val, bool drag);
    void drawZonk (juce::Graphics&, float cx, float cy, float val, bool drag);
    void drawDial (juce::Graphics&, float cx, float cy, float radius, float prop);
    juce::Point<float> lookOffset (juce::Point<float> eye, float maxDist) const;

    int type;
    juce::String name, caption;
    juce::Colour dialColour;
    const Anim& anim;
    float scale = 1.f, offX = 0.f;
};

// Static (non-animated) chunky button
class ToonButton : public juce::Button
{
public:
    ToonButton (const juce::String& text, juce::Colour c) : juce::Button (text), colour (c) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    juce::Colour colour;
};

// Row of little lights that show which effects the current preset is using
class ActiveStrip : public juce::Component
{
public:
    explicit ActiveStrip (TunezProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;

private:
    TunezProcessor& proc;
};

class TunezEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TunezEditor (TunezProcessor&);
    ~TunezEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void rebuildBackground();

    TunezProcessor& proc;
    Anim anim;

    ToonButton randomBtn { "RANDOMIZE!", juce::Colour (0xffe4262f) };
    ToonButton backBtn { "BACK", juce::Colour (0xff3a8fd9) };
    ActiveStrip strip { proc };
    CharKnob knobs[4] {
        { 0, "TIME", macroCaption (0), juce::Colour (0xff2fd6c2), anim },
        { 1, "MOTION", macroCaption (1), juce::Colour (0xffff6a2b), anim },
        { 2, "TONE", macroCaption (2), juce::Colour (0xff8ee04a), anim },
        { 3, "SPACE", macroCaption (3), juce::Colour (0xff5b9bff), anim },
    };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach[4];

    juce::Image bg;
    int recipeShown = -2;
    int tick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TunezEditor)
};
