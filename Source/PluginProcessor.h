#pragma once
#include "Common.h"
#include "FX.h"
#include "Params.h"

class TunezProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    TunezProcessor();
    ~TunezProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Tunez"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // UI actions (message thread)
    void requestRandomize() { triggerAsyncUpdate(); }
    void requestBack();
    bool canGoBack() const { return ! history.empty(); }

    juce::AudioProcessorValueTreeState apvts;

    // Read by the editor
    std::atomic<float> outLevel { 0.f };
    std::atomic<int> recipeIndex { -1 };
    std::array<std::atomic<float>, NUM_FX> activity {};

private:
    struct Snapshot
    {
        Preset preset;
        std::array<float, NUM_MACROS> macros;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleAsyncUpdate() override;
    void generatePreset (Preset& out);
    void publish (const Preset& p);
    void setParam (const juce::String& id, float value01);

    static juce::String presetToString (const Preset& p);
    static bool presetFromString (const juce::String& s, Preset& out);

    // Preset hand-over from the UI thread to the audio thread (3 slots, no locks)
    Preset slots[3];
    std::atomic<int> activeSlot { 0 };

    std::array<std::unique_ptr<Effect>, NUM_FX> fx;
    std::array<int, NUM_FX> tailLeft {};
    std::array<std::atomic<float>*, NUM_MACROS> macroPtr {};
    P smoothP;
    bool smoothInit = false;
    juce::Random rng;
    std::vector<Snapshot> history;
    bool lastRandomizeParam = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TunezProcessor)
};
