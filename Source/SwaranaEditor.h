#pragma once

#include "PluginProcessor.h"
#include "PluginEditor.h"

class PresetBrowser;

// Folk-art front panel (Pitch / Volume / Tanpura Mode / Drone Type) with an
// "Advanced" page that exposes every string, tuning and sound control.
class SwaranaContent : public juce::Component,
                       private juce::Timer
{
public:
    explicit SwaranaContent (TanpuraAudioProcessor&);
    ~SwaranaContent() override;
    std::function<void (int)> onHeightChanged;     // logical (960-wide) page height changed
    void setPixelScale (float k);

    void paint (juce::Graphics&) override;
    void resized() override;
    void showAdvanced (bool);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    struct Look : public juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    };

    void timerCallback() override;
    void setChoiceParam (const char* id, int index);
    int  getChoiceParam (const char* id) const;
    void stepRoot (int delta);
    void stepPreset (int delta);
    void showPresetMenu();
    juce::Rectangle<float> archBounds() const;
    bool isRunning() const;

    TanpuraAudioProcessor& proc;
    Look look;

    juce::Slider pitchKnob, volumeKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchAtt, volumeAtt;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, advancedBtn { "Advanced" };
    juce::TextButton presetPrev, presetNext, presetPill;
    std::array<juce::ToggleButton, 3> modeBtn;

    std::unique_ptr<PresetBrowser> browser;
    juce::TooltipWindow tooltip { this, 600 };
    AdvancedPage advanced;
    bool showingAdvanced = false;

    juce::Image art;
    juce::Image bgImage;                 // vector pattern, rasterised at the current size
    juce::Point<int> bgRenderedFor;
    int bgGeneration = 0;
    float pixelScale = 1.0f;
    void renderBackground();
    void paintFrame (juce::Graphics&);     // paper grain + patterned border band (shared by both pages)
    float meterL = 0.0f, meterR = 0.0f;
    juce::String pitchText, volumeText, saHzText, noteText, stringsText, presetText { "Custom" };
    int presetIndex = -1;
    juce::Rectangle<int> pitchBox, volumeBox, meterBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SwaranaContent)
};

// Resizable plugin window: the whole 960-wide front panel / advanced page is scaled uniformly.
class SwaranaEditor : public juce::AudioProcessorEditor
{
public:
    explicit SwaranaEditor (TanpuraAudioProcessor&);
    void resized() override;

private:
    void applyPage (int logicalHeight);
    SwaranaContent content;
    juce::ComponentBoundsConstrainer constrainer;
    int contentH = 568;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SwaranaEditor)
};
