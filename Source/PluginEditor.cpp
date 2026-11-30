#include "PluginEditor.h"

namespace
{
    // same palette / type as the front panel (SwaranaEditor.cpp)
    const juce::Colour parchment (0xfff2dba3), parchmentDark (0xffe6c786);
    const juce::Colour gold (0xffd9962b), red (0xffb8341f);
    const juce::Colour ink (0xff2a1a12), ringDark (0xff2b2a22);

    juce::Font serif (float h, bool bold = false, bool italic = false)
    {
        int style = (bold ? juce::Font::bold : 0) | (italic ? juce::Font::italic : 0);
        return juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), h, style));
    }
}

//==============================================================================
// Folk-art look for the Advanced page: petal knobs, parchment fields, ink outlines, gold scrollbar.
struct FolkLaf : public juce::LookAndFeel_V4
{
    FolkLaf()
    {
        setColour (juce::Slider::textBoxTextColourId, ink);
        setColour (juce::Slider::textBoxBackgroundColourId, parchment);
        setColour (juce::Slider::textBoxOutlineColourId, ink.withAlpha (0.75f));
        setColour (juce::Slider::textBoxHighlightColourId, gold.withAlpha (0.5f));
        setColour (juce::Label::textColourId, ink);
        setColour (juce::ComboBox::textColourId, ink);
        setColour (juce::PopupMenu::backgroundColourId, parchment.brighter (0.1f));
        setColour (juce::PopupMenu::textColourId, ink);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, gold.withAlpha (0.55f));
        setColour (juce::PopupMenu::highlightedTextColourId, ink);
        setColour (juce::PopupMenu::headerTextColourId, red);
        setColour (juce::ScrollBar::thumbColourId, gold);
        setColour (juce::ScrollBar::backgroundColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider&) override
    {
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
        const auto c = b.getCentre();
        const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;

        g.setColour (red);                                              // scalloped petals
        for (int i = 0; i < 16; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 16.0f;
            g.fillEllipse (juce::Rectangle<float> (r * 0.2f, r * 0.2f).withCentre (c.getPointOnCircumference (r * 0.93f, a)));
        }
        g.setColour (gold);
        g.fillEllipse (b.withSizeKeepingCentre (r * 1.78f, r * 1.78f));
        g.setColour (ringDark);
        g.fillEllipse (b.withSizeKeepingCentre (r * 1.58f, r * 1.58f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffaf0d6), c.x - r * 0.3f, c.y - r * 0.4f,
                                                 juce::Colour (0xffd9c392), c.x + r * 0.5f, c.y + r * 0.6f, true));
        g.fillEllipse (b.withSizeKeepingCentre (r * 1.30f, r * 1.30f));

        const float ang = a0 + pos * (a1 - a0);
        const float pw = std::max (2.0f, r * 0.07f);
        juce::Path p;
        p.addRoundedRectangle (-pw * 0.5f, -r * 0.62f, pw, r * 0.30f, 1.5f);
        g.setColour (red);
        g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> ((float) w, (float) h).reduced (1.0f);
        g.setColour (down ? parchmentDark : parchment);
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (box.isEnabled() ? ink : ink.withAlpha (0.4f));
        g.drawRoundedRectangle (r, 9.0f, 1.5f);

        const float cx = (float) w - 16.0f, cy = (float) h * 0.5f;
        juce::Path chev;
        chev.startNewSubPath (cx - 5.0f, cy - 2.5f);
        chev.lineTo (cx, cy + 2.5f);
        chev.lineTo (cx + 5.0f, cy - 2.5f);
        g.setColour (ink);
        g.strokePath (chev, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return serif (16.0f, true); }
    juce::Font getPopupMenuFont() override { return serif (16.0f); }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (10, 1, box.getWidth() - 34, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        const auto r = b.getLocalBounds().toFloat();
        const auto dot = juce::Rectangle<float> (18.0f, 18.0f).withCentre ({ 14.0f, r.getCentreY() });
        g.setColour (ink);
        g.drawEllipse (dot, 1.6f);
        if (b.getToggleState())
        {
            g.setColour (red);
            g.fillEllipse (dot.reduced (3.0f));
        }
        g.setColour (ink);
        g.setFont (serif (16.5f));
        g.drawText (b.getButtonText(), (int) dot.getRight() + 10, 0, b.getWidth() - (int) dot.getRight() - 10, b.getHeight(),
                    juce::Justification::centredLeft);
    }
};

//==============================================================================
AdvancedPanel::AdvancedPanel (TanpuraAudioProcessor& p)
    : proc (p)
{
    // ---- header ----
    presetBox.setTextWhenNothingSelected ("Tuning preset...");
    presetBox.setScrollWheelEnabled (false);
    presetBox.onChange = [this] { proc.applyPreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    addToggle (runButton, runAtt, "run", "Run");
    addToggle (followButton, followAtt, "midiFollow", "Sa follows MIDI");
    addCombo (modeBox, "mode", "Mode");
    addCombo (notationBox, "notation", "Naming");

    // ---- Sa ----
    addCombo (saRoot, "saRoot", "Sa note");
    addCombo (saOct, "saOct", "Octave");
    addCombo (tuningBox, "tuning", "Intonation");
    addKnob (saCents, "saCents", "Fine", " ct", 1);
    addKnob (a4, "a4", "A4", " Hz", 1);
    saHzLabel.setJustificationType (juce::Justification::centredLeft);
    saHzLabel.setColour (juce::Label::textColourId, red);
    saHzLabel.setFont (serif (24.0f, true));
    addAndMakeVisible (saHzLabel);

    // ---- strings ----
    for (int i = 0; i < tanpura::kMaxStrings; ++i)
    {
        const juce::String n (i + 1);
        auto& s = strings[(size_t) i];
        addCombo (s.degree, "s" + n + "Deg", "");
        addCombo (s.octave, "s" + n + "Oct", "");
        addKnob (s.cents, "s" + n + "Cents", "Fine", " ct", 1);
        addKnob (s.level, "s" + n + "Level", "Level", "", 2);
    }

    // ---- sound ----
    addKnob (cycle, "cycle", "Cycle", " s", 1);
    addKnob (gap, "gap", "Gap", "", 2);
    addCombo (orderBox, "order", "Order");
    addKnob (humanize, "humanize", "Humanize", "", 2);
    addKnob (pluck, "pluck", "Pluck", "", 2);
    addKnob (pluckPos, "pluckPos", "Position", "", 2);
    addKnob (bright, "bright", "Brightness", "", 2);
    addKnob (sustain, "sustain", "Sustain", " s", 1);
    addKnob (jivari, "jivari", "Jivari", "", 2);
    addKnob (swell, "swell", "Swell", " s", 2);
    addKnob (body, "body", "Body", "", 2);
    addKnob (width, "width", "Width", "", 2);
    addKnob (reverb, "reverb", "Reverb", "", 2);
    addKnob (release, "release", "Release", " s", 1);
    addKnob (gain, "gain", "Output", " dB", 1);

    setSize (880, kContentHeight);
    startTimerHz (30);
}

AdvancedPanel::~AdvancedPanel() = default;

void AdvancedPanel::addKnob (Knob& k, const juce::String& id, const juce::String& name, const juce::String& suffix, int decimals)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    k.slider.setTextValueSuffix (suffix);
    k.slider.setNumDecimalPlacesToDisplay (decimals);
    k.slider.setScrollWheelEnabled (false);          // the wheel scrolls the page, it must not change values
    // value read-out under the knob: dark ink on parchment (set on the slider itself, the text box is created before the page look is attached)
    k.slider.setColour (juce::Slider::textBoxTextColourId, ink);
    k.slider.setColour (juce::Slider::textBoxBackgroundColourId, parchment);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, ink.withAlpha (0.75f));
    k.slider.setColour (juce::Slider::textBoxHighlightColourId, gold.withAlpha (0.5f));
    k.slider.setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (proc.apvts.getParameter (id)->getDefaultValue()));
    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (serif (14.5f, true));
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.att = std::make_unique<SliderAtt> (proc.apvts, id, k.slider);
    // set after the attachment, which installs its own (very long) text formatter
    k.slider.textFromValueFunction = [decimals] (double v) { return juce::String (v, decimals); };   // unit suffix is added by the slider itself
    k.slider.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue(); };
    k.slider.updateText();
}

void AdvancedPanel::addCombo (Combo& c, const juce::String& id, const juce::String& name)
{
    if (auto* cp = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.box.addItemList (cp->choices, 1);
    c.box.setScrollWheelEnabled (false);
    c.label.setText (name, juce::dontSendNotification);
    c.label.setJustificationType (juce::Justification::centredLeft);
    c.label.setFont (serif (14.5f, true));
    addAndMakeVisible (c.box);
    addAndMakeVisible (c.label);
    c.att = std::make_unique<ComboAtt> (proc.apvts, id, c.box);
}

void AdvancedPanel::addToggle (juce::ToggleButton& b, std::unique_ptr<ButtonAtt>& att, const juce::String& id, const juce::String& text)
{
    b.setButtonText (text);
    addAndMakeVisible (b);
    att = std::make_unique<ButtonAtt> (proc.apvts, id, b);
}

//==============================================================================
// Hindustani / Carnatic: relabel the swara, Sa-note and preset lists without touching the parameter values
void AdvancedPanel::applyNotationNames()
{
    const int n = proc.notation();
    if (n == shownNotation) return;
    shownNotation = n;
    const auto deg = TanpuraAudioProcessor::degreeNames (n);
    const auto roots = TanpuraAudioProcessor::saRootNames (n);
    auto relabel = [this] (juce::ComboBox& b, const juce::StringArray& names, const juce::String& paramId)
    {
        for (int i = 0; i < names.size(); ++i) b.changeItemText (i + 1, names[i]);
        const int idx = juce::jlimit (0, names.size() - 1, (int) proc.apvts.getRawParameterValue (paramId)->load());
        b.setSelectedItemIndex (-1, juce::dontSendNotification);          // force the label to refresh
        b.setSelectedItemIndex (idx, juce::dontSendNotification);
    };
    for (size_t i = 0; i < strings.size(); ++i) relabel (strings[i].degree.box, deg, "s" + juce::String ((int) i + 1) + "Deg");
    relabel (saRoot.box, roots, "saRoot");
    presetBox.clear (juce::dontSendNotification);
    juce::String lastCat;
    const auto& list = TanpuraAudioProcessor::presets (n);
    for (size_t i = 0; i < list.size(); ++i)
    {
        if (list[i].category != lastCat) { presetBox.addSectionHeading (list[i].category); lastCat = list[i].category; }
        presetBox.addItem (list[i].name, (int) i + 1);
    }
}

void AdvancedPanel::timerCallback()
{
    applyNotationNames();
    const float hz = proc.saHzDisplay.load();
    saHzLabel.setText ("Sa = " + juce::String (hz, 2) + " Hz", juce::dontSendNotification);

    bool changed = false;
    for (size_t i = 0; i < activity.size(); ++i)
    {
        const float target = std::min (1.0f, proc.stringActivity[i].load() * 6.0f);
        const float nv = activity[i] + 0.35f * (target - activity[i]);
        if (std::abs (nv - activity[i]) > 0.002f) changed = true;
        activity[i] = nv;
    }
    if (changed)
        for (const auto& r : stringBars) repaint (r.expanded (2));
}

void AdvancedPanel::paint (juce::Graphics& g)
{
    // transparent page: the front panel's parchment + border band is painted behind the scroll view
    auto section = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        const auto f = r.toFloat();
        g.setColour (parchment.brighter (0.08f));  g.fillRoundedRectangle (f, 20.0f);
        g.setColour (gold);                        g.drawRoundedRectangle (f.reduced (1.0f), 20.0f, 2.2f);
        g.setColour (red.withAlpha (0.8f));        g.drawRoundedRectangle (f.reduced (5.0f), 16.0f, 1.0f);
        g.setColour (ink);                         g.setFont (serif (15.5f, true));
        g.drawText (title.toUpperCase(), r.withHeight (28), juce::Justification::centred);
    };
    section (headPanel,   "Tuning & playback");
    section (saPanel,     "Sa  -  tonic & intonation");
    section (stringPanel, "Strings  -  any swara, any octave");
    section (soundPanel,  "Pluck cycle & sound");

    // string activity bars
    for (size_t i = 0; i < stringBars.size(); ++i)
    {
        const auto r = stringBars[i];
        g.setColour (ink.withAlpha (0.18f));
        g.fillRoundedRectangle (r.toFloat(), 3.0f);
        const float a = activity[i];
        g.setColour (red.withAlpha (0.35f + 0.65f * a));
        g.fillRoundedRectangle (r.toFloat().withWidth (std::max (4.0f, r.getWidth() * a)), 3.0f);
    }

    // string Hz read-outs
    g.setFont (serif (13.5f, false, true));
    for (size_t i = 0; i < strings.size(); ++i)
    {
        const float hz = proc.stringHzDisplay[i].load();
        g.setColour (hz > 0.0f ? ink : ink.withAlpha (0.5f));
        g.drawText (hz > 0.0f ? juce::String (hz, 1) + " Hz" : juce::String ("off"),
                    stringBars[i].translated (0, 8).withHeight (16), juce::Justification::centredLeft);
    }
}

void AdvancedPanel::resized()
{
    auto area = getLocalBounds().reduced (4, 4);

    // ---- tuning & playback ----
    headPanel = area.removeFromTop (84);
    {
        auto r = headPanel.reduced (16, 0).withTrimmedTop (32).withTrimmedBottom (10);      // 42 px: 14 label + 28 field
        auto fieldRow = [] (juce::Rectangle<int> c) { return c.withTrimmedTop (14).withHeight (28); };

        presetBox.setBounds (fieldRow (r.removeFromLeft (250)));
        r.removeFromLeft (14);
        runButton.setBounds (fieldRow (r.removeFromLeft (80)));
        r.removeFromLeft (14);
        auto n = r.removeFromLeft (130);
        notationBox.label.setBounds (n.removeFromTop (14));  notationBox.box.setBounds (n.withHeight (28));
        r.removeFromLeft (14);
        auto m = r.removeFromLeft (130);
        modeBox.label.setBounds (m.removeFromTop (14));  modeBox.box.setBounds (m.withHeight (28));
        r.removeFromLeft (14);
        followButton.setBounds (fieldRow (r.removeFromLeft (170)));
    }
    area.removeFromTop (8);

    // ---- Sa ----
    saPanel = area.removeFromTop (136);
    {
        auto r = saPanel.reduced (16, 0).withTrimmedTop (32).withTrimmedBottom (6);
        auto col = [&] (int w) { auto c = r.removeFromLeft (w); r.removeFromLeft (12); return c; };
        auto c1 = col (180);
        saRoot.label.setBounds (c1.removeFromTop (16));  saRoot.box.setBounds (c1.removeFromTop (28));
        c1.removeFromTop (8);
        saHzLabel.setBounds (c1.removeFromTop (34));
        auto c2 = col (120);
        saOct.label.setBounds (c2.removeFromTop (16));  saOct.box.setBounds (c2.removeFromTop (28));
        auto c3 = col (180);
        tuningBox.label.setBounds (c3.removeFromTop (16));  tuningBox.box.setBounds (c3.removeFromTop (28));
        auto c4 = col (100);
        saCents.label.setBounds (c4.removeFromTop (16));  saCents.slider.setBounds (c4);
        auto c5 = col (100);
        a4.label.setBounds (c5.removeFromTop (16));  a4.slider.setBounds (c5);
    }
    area.removeFromTop (8);

    // ---- strings ----
    stringPanel = area.removeFromTop (236);
    {
        auto r = stringPanel.reduced (12, 0).withTrimmedTop (32);
        const int w = r.getWidth() / tanpura::kMaxStrings;
        for (size_t i = 0; i < strings.size(); ++i)
        {
            auto c = r.removeFromLeft (w).reduced (5, 0);
            auto& s = strings[i];
            stringBars[i] = c.removeFromTop (8);
            c.removeFromTop (16);                              // Hz read-out is painted here
            s.degree.box.setBounds (c.removeFromTop (28));
            c.removeFromTop (6);
            s.octave.box.setBounds (c.removeFromTop (28));
            c.removeFromTop (4);
            auto k = c.removeFromTop (104);
            auto kl = k.removeFromLeft (k.getWidth() / 2);
            s.cents.label.setBounds (kl.removeFromTop (16));  s.cents.slider.setBounds (kl);
            s.level.label.setBounds (k.removeFromTop (16));   s.level.slider.setBounds (k);
        }
    }
    area.removeFromTop (8);

    // ---- sound ----
    soundPanel = area.removeFromTop (264);
    {
        auto r = soundPanel.reduced (12, 0).withTrimmedTop (32).withTrimmedBottom (8);
        const int cols = 8;
        const int w = r.getWidth() / cols;
        const int h = r.getHeight() / 2;

        Knob* row1[] = { &cycle, &gap, &humanize, &pluck, &pluckPos, &bright, &sustain, &jivari };
        Knob* row2[] = { &swell, &body, &width, &reverb, &release, &gain };

        auto top = r.removeFromTop (h);
        for (size_t i = 0; i < 8; ++i)
        {
            auto c = top.removeFromLeft (w).reduced (3, 0);
            row1[i]->label.setBounds (c.removeFromTop (16));
            row1[i]->slider.setBounds (c);
        }
        auto bottom = r;
        {
            auto c = bottom.removeFromLeft (w).reduced (6, 0);          // Order combo sits at the left of row 2
            orderBox.label.setBounds (c.removeFromTop (16));
            orderBox.box.setBounds (c.removeFromTop (28));
        }
        for (size_t i = 0; i < 6; ++i)
        {
            auto c = bottom.removeFromLeft (w).reduced (3, 0);
            row2[i]->label.setBounds (c.removeFromTop (16));
            row2[i]->slider.setBounds (c);
        }
    }
}

//==============================================================================
AdvancedPage::AdvancedPage (TanpuraAudioProcessor& p)
    : laf (std::make_unique<FolkLaf>()), content (p)
{
    setLookAndFeel (laf.get());
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    viewport.setSingleStepSizes (0, 40);
    addAndMakeVisible (viewport);
}

AdvancedPage::~AdvancedPage()
{
    setLookAndFeel (nullptr);
}

void AdvancedPage::resized()
{
    viewport.setBounds (getLocalBounds());
    content.setSize (std::max (400, viewport.getMaximumVisibleWidth()), AdvancedPanel::kContentHeight);
}
