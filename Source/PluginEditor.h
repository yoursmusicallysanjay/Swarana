#pragma once

#include "PluginProcessor.h"

struct FolkLaf;   // parchment / gold / red look shared with the front panel (defined in PluginEditor.cpp)

// The controls themselves. Lives inside a scrolling viewport (see AdvancedPage), so it has a fixed
// content height that is taller than the visible area.
class AdvancedPanel : public juce::Component,
                      private juce::Timer
{
public:
    static constexpr int kContentHeight = 762;

    explicit AdvancedPanel (TanpuraAudioProcessor&);
    ~AdvancedPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAtt> att;
    };
    struct Combo
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<ComboAtt> att;
    };

    void timerCallback() override;
    void addKnob (Knob&, const juce::String& id, const juce::String& name, const juce::String& suffix = {}, int decimals = 2);
    void addCombo (Combo&, const juce::String& id, const juce::String& name);
    void addToggle (juce::ToggleButton&, std::unique_ptr<ButtonAtt>&, const juce::String& id, const juce::String& text);

    TanpuraAudioProcessor& proc;

    // header
    juce::ComboBox presetBox;
    juce::ToggleButton runButton, followButton;
    std::unique_ptr<ButtonAtt> runAtt, followAtt;
    Combo modeBox, notationBox;
    int shownNotation = -1;
    void applyNotationNames();

    // Sa
    Combo saRoot, saOct, tuningBox;
    Knob saCents, a4;
    juce::Label saHzLabel;

    // strings
    struct StringUI { Combo degree, octave; Knob cents, level; };
    std::array<StringUI, tanpura::kMaxStrings> strings;
    std::array<float, tanpura::kMaxStrings> activity {};

    // sound
    Combo orderBox;
    Knob cycle, gap, humanize, pluck, pluckPos, bright, sustain, jivari, swell, body, width, reverb, release, gain;

    juce::Rectangle<int> headPanel, saPanel, stringPanel, soundPanel;
    std::array<juce::Rectangle<int>, tanpura::kMaxStrings> stringBars;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdvancedPanel)
};

// Fixed-size page (same size as the front panel) that scrolls the AdvancedPanel up and down.
class AdvancedPage : public juce::Component
{
public:
    explicit AdvancedPage (TanpuraAudioProcessor&);
    ~AdvancedPage() override;

    void resized() override;

private:
    std::unique_ptr<FolkLaf> laf;
    AdvancedPanel content;
    juce::Viewport viewport;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AdvancedPage)
};
