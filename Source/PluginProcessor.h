#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "TanpuraEngine.h"

//==============================================================================
struct TanpuraPreset
{
    juce::String category, name;
    int degree[tanpura::kMaxStrings];   // 0..11 swara (Sa, komal Re, Re ... Ni), 12 = off
    int octave[tanpura::kMaxStrings];   // 0 ati-mandra, 1 mandra, 2 madhya, 3 tara
};

class TanpuraAudioProcessor : public juce::AudioProcessor
{
public:
    TanpuraAudioProcessor();
    ~TanpuraAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Swarana"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void applyPreset (int index);

    static bool samplesLoaded();
    static const std::vector<TanpuraPreset>& presets (int notation = 0);   // 0 Hindustani, 1 Carnatic names (same order)
    int findMatchingPreset() const;      // index into presets(), or -1 for a custom tuning
    static juce::StringArray degreeNames (int notation = 0);
    static juce::StringArray saRootNames (int notation = 0);
    int notation() const { return (int) get ("notation"); }
    static juce::StringArray octaveNames();

    juce::AudioProcessorValueTreeState apvts;

    // UI read-outs (written on the audio thread)
    std::atomic<float> saHzDisplay { 138.6f };
    std::atomic<float> outputPeak { 0.0f }, outputPeakL { 0.0f }, outputPeakR { 0.0f };
    std::array<std::atomic<float>, tanpura::kMaxStrings> stringActivity {};
    std::array<std::atomic<float>, tanpura::kMaxStrings> stringHzDisplay {};

private:
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void setChoice (const juce::String& id, int index);

    tanpura::Engine engine;
    juce::Reverb reverb;
    float lastGain = 1.0f;
    int heldNotes = 0, lastNote = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TanpuraAudioProcessor)
};
