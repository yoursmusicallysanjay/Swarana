#include "SwaranaEditor.h"
#include <BinaryData.h>
#include <string>
#include <cstdio>
#include <cstdlib>

namespace
{
    const juce::Colour parchment (0xfff2dba3), parchmentDark (0xffe6c786);
    const juce::Colour gold (0xffd9962b), red (0xffb8341f), green (0xff2f6b3a), teal (0xff1f5b5b);
    const juce::Colour ink (0xff2a1a12), ringDark (0xff2b2a22);

    juce::Font serif (float h, bool bold = false, bool italic = false)
    {
        int style = (bold ? juce::Font::bold : 0) | (italic ? juce::Font::italic : 0);
        return juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), h, style));
    }
}

//==============================================================================
void SwaranaContent::Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                            float a0, float a1, juce::Slider&)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const auto c = b.getCentre();
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;

    // scalloped petals
    g.setColour (red);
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
    juce::Path p;
    p.addRoundedRectangle (-2.5f, -r * 0.62f, 5.0f, r * 0.30f, 2.0f);
    g.setColour (red);
    g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void SwaranaContent::Look::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    if (b.getName() == "gear")
    {
        const auto c = r.getCentre();
        const float R0 = std::min (r.getWidth(), r.getHeight()) * 0.5f * 0.58f;      // gear sits inside a round medallion
        g.setColour (b.getToggleState() ? juce::Colour (0xff1a140f) : parchment.brighter (0.1f));
        g.fillEllipse (r);
        g.setColour (over || down ? red : gold);
        g.drawEllipse (r.reduced (1.0f), 2.2f);
        juce::Path gear;
        gear.setUsingNonZeroWinding (false);                       // even-odd: centre hole stays open
        gear.addEllipse (c.x - R0 * 0.58f, c.y - R0 * 0.58f, R0 * 1.16f, R0 * 1.16f);
        for (int i = 0; i < 8; ++i)
        {
            juce::Path tooth;
            tooth.addRoundedRectangle (-R0 * 0.17f, -R0 * 0.86f, R0 * 0.34f, R0 * 0.38f, R0 * 0.06f);
            gear.addPath (tooth, juce::AffineTransform::rotation (juce::MathConstants<float>::twoPi * (float) i / 8.0f).translated (c.x, c.y));
        }
        gear.addEllipse (c.x - R0 * 0.27f, c.y - R0 * 0.27f, R0 * 0.54f, R0 * 0.54f);
        g.setColour (b.getToggleState() ? parchment : ink);
        g.fillPath (gear);
        return;
    }
    if (over || down)
    {
        g.setColour (gold.withAlpha (down ? 0.38f : 0.20f));
        g.fillRoundedRectangle (r, 12.0f);
    }
    if (b.getButtonText().isNotEmpty())          // text buttons (Advanced) keep a thin outline
    {
        g.setColour (ink.withAlpha (0.45f));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }
}

void SwaranaContent::Look::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    const auto r = b.getLocalBounds().toFloat();
    const auto dot = juce::Rectangle<float> (18.0f, 18.0f).withCentre ({ 16.0f, r.getCentreY() });
    g.setColour (ink);
    g.drawEllipse (dot, 1.6f);
    if (b.getToggleState())
    {
        g.setColour (red);
        g.fillEllipse (dot.reduced (3.0f));
    }
    g.setColour (ink);
    g.setFont (serif (17.0f));
    g.drawText (b.getButtonText(), (int) dot.getRight() + 14, 0, b.getWidth() - 40, b.getHeight(), juce::Justification::centredLeft);
}


//==============================================================================
// Preset browser: a themed card with a category list (left), preset list (right) and a search box.
class PresetBrowser : public juce::Component
{
public:
    PresetBrowser (std::function<int()> getNot, std::function<void (int)> setNot, std::function<void (int)> pick, std::function<void()> close)
        : getNotation (std::move (getNot)), setNotation (std::move (setNot)), onPick (std::move (pick)), onClose (std::move (close)),
          catModel (*this), presetModel (*this), catList ("cats", &catModel), presetList ("presets", &presetModel)
    {
        list = &TanpuraAudioProcessor::presets (getNotation());
        for (size_t i = 0; i < list->size(); ++i)
        {
            const auto& cat = (*list)[i].category;
            if (cats.empty() || cats.back().full != cat)
            {
                Cat c; c.full = cat; const int p = cat.indexOf ("  -  ");
                c.title = p >= 0 ? cat.substring (0, p) : cat;  c.sub = p >= 0 ? cat.substring (p + 5) : juce::String();
                cats.push_back (c);
            }
            cats.back().idx.push_back ((int) i);
        }
        for (auto* lb : { &catList, &presetList })
        {
            lb->setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
            lb->setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
            lb->getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, gold);
            lb->setOutlineThickness (0);
            addAndMakeVisible (*lb);
        }
        catList.setRowHeight (54);  presetList.setRowHeight (40);
        search.setTextToShowWhenEmpty ("Search swara or strings...  (e.g. Pa, Ma, 5 strings)", ink.withAlpha (0.45f));
        search.setColour (juce::TextEditor::backgroundColourId, parchment.brighter (0.1f));
        search.setColour (juce::TextEditor::textColourId, ink);
        search.setColour (juce::TextEditor::outlineColourId, gold);
        search.setColour (juce::TextEditor::focusedOutlineColourId, red);
        search.setColour (juce::CaretComponent::caretColourId, red);
        search.setFont (serif (17.0f));
        search.onTextChange = [this] { refresh(); };
        search.onEscapeKey = [this] { if (onClose) onClose(); };
        search.onReturnKey = [this] { if (! shown.empty() && onPick) onPick (shown.front()); };
        addAndMakeVisible (search);
        setWantsKeyboardFocus (true);
    }

    void open (int currentIndex)
    {
        list = &TanpuraAudioProcessor::presets (getNotation());
        current = currentIndex;  search.clear();
        int cat = 0;
        for (size_t k = 0; k < cats.size(); ++k)
            for (int i : cats[k].idx) if (i == currentIndex) cat = (int) k;
        category = cat;  refresh();
        catList.selectRow (cat, false, true);
        const auto it = std::find (shown.begin(), shown.end(), currentIndex);
        if (it != shown.end()) presetList.scrollToEnsureRowIsOnscreen ((int) (it - shown.begin()));
        search.grabKeyboardFocus();
    }

    juce::Rectangle<int> card() const
    {
        const int w = std::min (getWidth() - 40, 700), h = std::min (getHeight() - 24, 440);
        return juce::Rectangle<int> (w, h).withCentre (getLocalBounds().getCentre());
    }

    void resized() override
    {
        auto r = card().reduced (22, 0);
        r.removeFromTop (62);
        search.setBounds (r.removeFromTop (34));
        r.removeFromTop (12);  r.removeFromBottom (20);
        catList.setBounds (r.removeFromLeft (230));
        r.removeFromLeft (14);
        presetList.setBounds (r);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.55f));
        const auto c = card().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.35f));  g.fillRoundedRectangle (c.translated (0, 5), 24.0f);
        g.setColour (parchment);  g.fillRoundedRectangle (c, 24.0f);
        g.setColour (gold);  g.drawRoundedRectangle (c, 24.0f, 3.0f);
        g.setColour (red.withAlpha (0.8f));  g.drawRoundedRectangle (c.reduced (6.0f), 19.0f, 1.2f);
        g.setColour (ink);  g.setFont (serif (24.0f, true));
        g.drawText ("TUNING PRESETS", c.withHeight (46.0f).withTrimmedTop (10.0f).toNearestInt(), juce::Justification::centred);
        g.setColour (red);  g.setFont (serif (14.0f, false, true));
        g.drawText ("Choose how many strings, then which swara the first string is tuned to", c.withTrimmedTop (42.0f).withHeight (20.0f).toNearestInt(), juce::Justification::centred);
        // Hindustani / Carnatic naming switch
        for (int k = 0; k < 2; ++k)
        {
            const auto r = notationRect (k).toFloat();  const bool on = getNotation() == k;
            g.setColour (on ? red : parchmentDark.withAlpha (0.6f));  g.fillRoundedRectangle (r, 14.0f);
            g.setColour (on ? red : gold);  g.drawRoundedRectangle (r, 14.0f, 1.5f);
            g.setColour (on ? parchment : ink);  g.setFont (serif (15.0f, true));
            g.drawText (k == 0 ? "Hindustani" : "Carnatic", r.toNearestInt(), juce::Justification::centred);
        }
        // close button
        const auto x = closeRect().toFloat();
        g.setColour (red.withAlpha (0.12f));  g.fillEllipse (x);
        g.setColour (red);  g.drawEllipse (x, 1.6f);
        g.drawLine (x.getX() + 9, x.getY() + 9, x.getRight() - 9, x.getBottom() - 9, 2.0f);
        g.drawLine (x.getRight() - 9, x.getY() + 9, x.getX() + 9, x.getBottom() - 9, 2.0f);
        // divider between the two lists
        const auto cl = catList.getBounds();
        g.setColour (gold.withAlpha (0.7f));  g.drawLine ((float) cl.getRight() + 7.0f, (float) cl.getY(), (float) cl.getRight() + 7.0f, (float) cl.getBottom(), 1.5f);
        if (shown.empty())
        {
            g.setColour (ink.withAlpha (0.6f));  g.setFont (serif (17.0f, false, true));
            g.drawText ("No presets match", presetList.getBounds(), juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int k = 0; k < 2; ++k)
            if (notationRect (k).contains (e.getPosition()))
            {
                setNotation (k);  list = &TanpuraAudioProcessor::presets (k);  refresh();  repaint();  return;
            }
        if (closeRect().contains (e.getPosition()) || ! card().contains (e.getPosition())) { if (onClose) onClose(); }
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
        return false;
    }

private:
    struct Cat { juce::String full, title, sub; std::vector<int> idx; };

    juce::Rectangle<int> notationRect (int which) const
    {
        const auto c = card();
        return { c.getX() + 22 + which * 108, c.getY() + 16, 104, 28 };
    }
    juce::Rectangle<int> closeRect() const { const auto c = card(); return { c.getRight() - 46, c.getY() + 14, 30, 30 }; }

    static void splitName (const juce::String& n, juce::String& a, juce::String& b)
    {
        const int p = n.indexOf ("  -  ");
        a = p >= 0 ? n.substring (0, p) : n;  b = p >= 0 ? n.substring (p + 5) : juce::String();
    }

    void refresh()
    {
        shown.clear();
        const auto q = search.getText().trim();
        if (q.isNotEmpty())
        {
            for (size_t i = 0; i < list->size(); ++i)
                if (((*list)[i].name + " " + (*list)[i].category).containsIgnoreCase (q)) shown.push_back ((int) i);
        }
        else if (! cats.empty())
            shown = cats[(size_t) juce::jlimit (0, (int) cats.size() - 1, category)].idx;
        presetList.updateContent();  presetList.repaint();  catList.repaint();  repaint();
    }

    struct CatModel : public juce::ListBoxModel
    {
        explicit CatModel (PresetBrowser& o) : owner (o) {}
        int getNumRows() override { return (int) owner.cats.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
        {
            if (row < 0 || row >= (int) owner.cats.size()) return;
            const bool on = owner.search.isEmpty() && row == owner.category;
            const auto b = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (2.0f, 3.0f);
            if (on) { g.setColour (red); g.fillRoundedRectangle (b, 12.0f); }
            else    { g.setColour (parchmentDark.withAlpha (0.55f)); g.fillRoundedRectangle (b, 12.0f); }
            const auto& c = owner.cats[(size_t) row];
            g.setColour (on ? parchment : ink);  g.setFont (serif (18.0f, true));
            g.drawText (c.title, b.reduced (12.0f, 0).withTrimmedBottom (b.getHeight() * 0.46f).toNearestInt(), juce::Justification::bottomLeft);
            g.setColour (on ? parchment.withAlpha (0.85f) : ink.withAlpha (0.65f));  g.setFont (serif (12.5f, false, true));
            g.drawText (c.sub, b.reduced (12.0f, 0).withTrimmedTop (b.getHeight() * 0.56f).toNearestInt(), juce::Justification::topLeft);
            g.setFont (serif (13.0f, true));
            g.drawText (juce::String ((int) c.idx.size()), b.reduced (12.0f, 0).toNearestInt(), juce::Justification::centredRight);
        }
        void selectedRowsChanged (int row) override
        {
            if (row < 0 || row >= (int) owner.cats.size()) return;
            owner.search.clear();  owner.category = row;  owner.refresh();
        }
        void listBoxItemClicked (int row, const juce::MouseEvent&) override { selectedRowsChanged (row); }
        PresetBrowser& owner;
    };

    struct PresetModel : public juce::ListBoxModel
    {
        explicit PresetModel (PresetBrowser& o) : owner (o) {}
        int getNumRows() override { return (int) owner.shown.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
        {
            if (row < 0 || row >= (int) owner.shown.size()) return;
            const int idx = owner.shown[(size_t) row];
            const bool cur = idx == owner.current;
            const auto b = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (2.0f, 2.0f);
            g.setColour (cur ? gold.withAlpha (0.55f) : ((row & 1) ? parchmentDark.withAlpha (0.35f) : parchmentDark.withAlpha (0.15f)));
            g.fillRoundedRectangle (b, 10.0f);
            if (cur) { g.setColour (red); g.drawRoundedRectangle (b, 10.0f, 2.0f);  g.fillEllipse (b.getX() + 10.0f, b.getCentreY() - 4.0f, 8.0f, 8.0f); }
            juce::String a, p;  splitName ((*owner.list)[(size_t) idx].name, a, p);
            g.setColour (ink);  g.setFont (serif (19.0f, true));
            g.drawText (a, b.withTrimmedLeft (cur ? 26.0f : 14.0f).withTrimmedRight (140.0f).toNearestInt(), juce::Justification::centredLeft);
            g.setColour (ink.withAlpha (0.7f));  g.setFont (serif (15.0f, false, true));
            g.drawText (p, b.withTrimmedLeft (b.getWidth() - 140.0f).withTrimmedRight (12.0f).toNearestInt(), juce::Justification::centredRight);
        }
        void listBoxItemClicked (int row, const juce::MouseEvent&) override
        {
            if (row >= 0 && row < (int) owner.shown.size() && owner.onPick) owner.onPick (owner.shown[(size_t) row]);
        }
        PresetBrowser& owner;
    };

    const std::vector<TanpuraPreset>* list = nullptr;
    std::function<int()> getNotation;
    std::function<void (int)> setNotation, onPick;
    std::function<void()> onClose;
    std::vector<Cat> cats;
    std::vector<int> shown;
    int category = 0, current = -1;
    CatModel catModel;  PresetModel presetModel;
    juce::ListBox catList, presetList;
    juce::TextEditor search;
};

//==============================================================================
SwaranaContent::SwaranaContent (TanpuraAudioProcessor& p)
    : proc (p), advanced (p)
{
    art = juce::ImageCache::getFromMemory (BinaryData::center_art_png, BinaryData::center_art_pngSize);
    setLookAndFeel (&look);

    auto setupKnob = [] (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    };
    setupKnob (pitchKnob);  setupKnob (volumeKnob);
    addAndMakeVisible (pitchKnob);  addAndMakeVisible (volumeKnob);
    pitchAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "saRoot", pitchKnob);
    volumeAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "gain", volumeKnob);
    pitchKnob.setMouseDragSensitivity (220);

    prevBtn.setButtonText ({});  nextBtn.setButtonText ({});
    for (auto* b : { &prevBtn, &nextBtn, &advancedBtn })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        b->setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
        b->setColour (juce::TextButton::textColourOffId, ink);
        addAndMakeVisible (*b);
    }
    prevBtn.onClick = [this] { stepRoot (-1); };
    nextBtn.onClick = [this] { stepRoot (+1); };
    advancedBtn.setButtonText ({});
    advancedBtn.setName ("gear");
    advancedBtn.setTooltip ("Advanced settings");
    advancedBtn.onClick = [this] { showAdvanced (! showingAdvanced); };
    for (auto* b : { &presetPrev, &presetNext, &presetPill })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        b->setColour (juce::TextButton::buttonOnColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (*b);
    }
    presetPrev.onClick = [this] { stepPreset (-1); };
    presetNext.onClick = [this] { stepPreset (+1); };
    presetPill.onClick = [this] { showPresetMenu(); };

    const char* modes[] = { "Deep", "Classic", "Bright" };
    for (int i = 0; i < 3; ++i)
    {
        modeBtn[(size_t) i].setButtonText (modes[i]);
        modeBtn[(size_t) i].setRadioGroupId (101);
        modeBtn[(size_t) i].onClick = [this, i] { setChoiceParam ("timbre", i); };
        addAndMakeVisible (modeBtn[(size_t) i]);
    }

    addChildComponent (advanced);
    advancedBtn.toFront (false);
    setSize (960, 568);
    startTimerHz (30);
    timerCallback();
}

SwaranaContent::~SwaranaContent() { browser.reset(); setLookAndFeel (nullptr); }

void SwaranaContent::setChoiceParam (const char* id, int index)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
}
int SwaranaContent::getChoiceParam (const char* id) const
{
    return (int) proc.apvts.getRawParameterValue (id)->load();
}
juce::Rectangle<float> SwaranaContent::archBounds() const
{
    const float s = (float) getWidth() / 1536.0f;
    return { 450.0f * s, 169.0f * s, 650.0f * s, 684.0f * s };
}
bool SwaranaContent::isRunning() const { return proc.apvts.getRawParameterValue ("run")->load() > 0.5f; }

// click the tanpura in the centre: stop the drone, click again: start it
void SwaranaContent::mouseDown (const juce::MouseEvent& e)
{
    if (showingAdvanced || ! archBounds().contains (e.position)) return;
    if (auto* prm = proc.apvts.getParameter ("run"))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (isRunning() ? 0.0f : 1.0f);
        prm->endChangeGesture();
    }
    repaint();
}
void SwaranaContent::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (! showingAdvanced && archBounds().contains (e.position) ? juce::MouseCursor::PointingHandCursor
                                                                           : juce::MouseCursor::NormalCursor);
}

void SwaranaContent::stepRoot (int d)
{
    setChoiceParam ("saRoot", (getChoiceParam ("saRoot") + d + 12) % 12);
}

void SwaranaContent::stepPreset (int d)
{
    const int n = (int) TanpuraAudioProcessor::presets().size();
    const int cur = presetIndex >= 0 ? presetIndex : (d > 0 ? -1 : 0);
    proc.applyPreset (((cur + d) % n + n) % n);
}

void SwaranaContent::showPresetMenu()
{
    if (browser == nullptr)
    {
        browser = std::make_unique<PresetBrowser> (
            [this] { return getChoiceParam ("notation"); },
            [this] (int n) { setChoiceParam ("notation", n); },
            [this] (int i) { proc.applyPreset (i); browser->setVisible (false); },
            [this] { browser->setVisible (false); });
        addChildComponent (*browser);
    }
    browser->setBounds (getLocalBounds());
    browser->open (presetIndex);
    browser->setVisible (true);
    browser->toFront (true);
}

void SwaranaContent::showAdvanced (bool on)
{
    showingAdvanced = on;
    advanced.setVisible (on);
    for (auto* c : std::initializer_list<juce::Component*> { &pitchKnob, &volumeKnob, &prevBtn, &nextBtn, &presetPrev, &presetNext, &presetPill })
        c->setVisible (! on);
    for (auto& b : modeBtn) b.setVisible (! on);
    advancedBtn.setToggleState (on, juce::dontSendNotification);
    advancedBtn.setTooltip (on ? "Back to front panel" : "Advanced settings");
    repaint();
}

void SwaranaContent::timerCallback()
{
    static const char* kRoots[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int root = getChoiceParam ("saRoot");
    pitchText  = kRoots[root];
    const int nt = getChoiceParam ("notation");
    const auto rootNames = TanpuraAudioProcessor::saRootNames (nt);
    saHzText = juce::String (proc.saHzDisplay.load(), 1) + " Hz";
    noteText = rootNames[root];
    {
        juce::StringArray hz;
        for (auto& a : proc.stringHzDisplay) if (a.load() > 0.0f) hz.add (juce::String (a.load(), 1));
        stringsText = hz.joinIntoString ("   ");
    }
    volumeText = juce::String ((double) proc.apvts.getRawParameterValue ("gain")->load(), 1) + " dB";

    for (int i = 0; i < 3; ++i)
    {
        modeBtn[(size_t) i].setToggleState (getChoiceParam ("timbre") == i, juce::dontSendNotification);
    }
    presetIndex = proc.findMatchingPreset();
    presetText = presetIndex >= 0 ? TanpuraAudioProcessor::presets (nt)[(size_t) presetIndex].name : juce::String ("Custom tuning");
    const float pl = proc.outputPeakL.load(), pr = proc.outputPeakR.load();
    meterL += (pl > meterL ? 0.6f : 0.10f) * (pl - meterL);
    meterR += (pr > meterR ? 0.6f : 0.10f) * (pr - meterR);
    if (! showingAdvanced) repaint();
}

//==============================================================================
void SwaranaContent::paintFrame (juce::Graphics& g)
{
    // faint paper grain
    juce::Random rnd (7);
    g.setColour (parchmentDark.withAlpha (0.35f));
    for (int i = 0; i < 900; ++i) g.fillRect (rnd.nextFloat() * (float) getWidth(), rnd.nextFloat() * (float) getHeight(), 1.5f, 1.5f);

    // patterned border band
    const float band = 17.0f;
    g.setColour (gold);   g.drawRect (getLocalBounds().toFloat().reduced (2.0f), 2.0f);
    g.drawRect (getLocalBounds().toFloat().reduced (band + 3.0f), 1.5f);
    for (float x = 6; x < (float) getWidth() - 12; x += 10.0f)
        for (float y : { 7.0f, (float) getHeight() - 14.0f })
        {
            juce::Path t; const bool up = ((int) (x / 10.0f) % 2) == 0;
            t.addTriangle (x, up ? y + 8 : y, x + 10, up ? y + 8 : y, x + 5, up ? y : y + 8);
            g.setColour (((int) (x / 10.0f) % 4 < 2) ? red : green);  g.fillPath (t);
        }
    for (float y = 20; y < (float) getHeight() - 20; y += 10.0f)
        for (float x : { 7.0f, (float) getWidth() - 14.0f })
        {
            juce::Path t; const bool up = ((int) (y / 10.0f) % 2) == 0;
            t.addTriangle (up ? x + 8 : x, y, up ? x + 8 : x, y + 10, up ? x : x + 8, y + 5);
            g.setColour (((int) (y / 10.0f) % 4 < 2) ? green : red);  g.fillPath (t);
        }
}

void SwaranaContent::paint (juce::Graphics& g)
{
    if (showingAdvanced)
    {
        g.fillAll (parchment);
        paintFrame (g);
        const auto b = juce::Rectangle<float> (300.0f, 16.0f, 360.0f, 62.0f);
        g.setColour (parchment.brighter (0.1f));  g.fillRoundedRectangle (b, 24.0f);
        g.setColour (gold);  g.drawRoundedRectangle (b, 24.0f, 2.0f);
        g.setColour (ink);   g.setFont (serif (30.0f));
        g.drawText ("SWARANA", b.withHeight (38.0f).toNearestInt(), juce::Justification::centred);
        g.setFont (serif (13.5f, false, true));
        g.drawText ("advanced settings", b.withTrimmedTop (36.0f).withHeight (20.0f).toNearestInt(), juce::Justification::centred);
        return;
    }

    const float s = (float) getWidth() / 1536.0f;
    auto R = [s] (float x, float y, float w, float h) { return juce::Rectangle<float> (x * s, y * s, w * s, h * s); };

    g.fillAll (parchment);
    // folk-art pattern (vector, re-rasterised whenever the window size changes)
    if (bgImage.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (bgImage, getLocalBounds().toFloat());
    }
    paintFrame (g);

    // title banner with preset browser
    {
        auto b = R (470, 18, 596, 172);
        g.setColour (parchment.brighter (0.1f));  g.fillRoundedRectangle (b, 30.0f);
        g.setColour (gold);  g.drawRoundedRectangle (b, 30.0f, 2.0f);
        g.setColour (ink);   g.setFont (serif (38.0f));
        g.drawText ("SWARANA", R (470, 34, 596, 60).toNearestInt(), juce::Justification::centred);
        g.setFont (serif (14.0f, false, true));
        g.drawText ("by Sanjay Ramakrishnan", R (470, 90, 596, 24).toNearestInt(), juce::Justification::centred);
        g.setColour (red);
        for (float dx : { -270.0f, 270.0f }) { juce::Path d; d.addStar (R (768 + dx, 64, 0, 0).getPosition(), 4, 3.0f, 7.0f); g.fillPath (d); }

        auto pill = R (520, 126, 496, 46);
        g.setColour (parchment);  g.fillRoundedRectangle (pill, 14.0f);
        g.setColour (ink);        g.drawRoundedRectangle (pill, 14.0f, 1.6f);
        g.setFont (serif (17.0f, true));
        g.drawFittedText (presetText, pill.reduced (46.0f, 0).toNearestInt(), juce::Justification::centred, 1, 0.62f);   // long Carnatic names shrink to fit
        g.setFont (serif (20.0f, true));
        g.drawText ("<", pill.withWidth (44.0f).toNearestInt(), juce::Justification::centred);
        g.drawText (">", pill.withTrimmedLeft (pill.getWidth() - 44.0f).toNearestInt(), juce::Justification::centred);
    }

    // central arch + artwork: the artwork's own arch ring is the clip edge, so the art fills the arch exactly
    {
        auto archPath = [] (juce::Rectangle<float> r, float br)
        {
            const float rad = r.getWidth() * 0.5f, cx = r.getCentreX(), yc = r.getY() + rad;
            juce::Path p;
            p.startNewSubPath (r.getX(), r.getBottom() - br);
            p.lineTo (r.getX(), yc);
            p.addCentredArc (cx, yc, rad, rad, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, false);
            p.lineTo (r.getRight(), r.getBottom() - br);
            p.quadraticTo (r.getRight(), r.getBottom(), r.getRight() - br, r.getBottom());
            p.lineTo (r.getX() + br, r.getBottom());
            p.quadraticTo (r.getX(), r.getBottom(), r.getX(), r.getBottom() - br);
            p.closeSubPath();
            return p;
        };
        const auto a = R (450, 169, 650, 684);
        const auto inner = a.reduced (16.0f * s);

        g.setColour (juce::Colour (0xfff0b84a));  g.fillPath (archPath (a, 22.0f * s));          // gold mat behind the art
        if (art.isValid())
        {
            const float sc = juce::jmax (inner.getWidth() / (float) art.getWidth(), inner.getHeight() / (float) art.getHeight());
            const float dw = (float) art.getWidth() * sc, dh = (float) art.getHeight() * sc;
            g.saveState();
            g.reduceClipRegion (archPath (inner, 12.0f * s));
            g.drawImage (art, inner.getCentreX() - dw * 0.5f, inner.getBottom() - dh, dw, dh,
                         0, 0, art.getWidth(), art.getHeight());
            if (! isRunning())                                   // stopped: veil the art and show a play hint
            {
                g.setColour (parchment.withAlpha (0.55f));  g.fillPath (archPath (inner, 12.0f * s));
                const auto c = inner.getCentre();  const float r = 46.0f * s;
                g.setColour (parchment.brighter (0.1f));  g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
                g.setColour (red);  g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 3.0f);
                juce::Path tri;  tri.addTriangle (c.x - r * 0.28f, c.y - r * 0.42f, c.x - r * 0.28f, c.y + r * 0.42f, c.x + r * 0.46f, c.y);
                g.fillPath (tri);
                g.setFont (serif (20.0f, true));  g.setColour (ink);
                g.drawText ("Tap to play", juce::Rectangle<float> (c.x - 120.0f * s, c.y + r + 8.0f * s, 240.0f * s, 34.0f * s).toNearestInt(), juce::Justification::centred);
            }
            g.restoreState();
        }
        g.setColour (red);   g.strokePath (archPath (a.reduced (1.5f), 22.0f * s), juce::PathStrokeType (3.0f));
        g.setColour (gold);  g.strokePath (archPath (a.reduced (8.0f * s), 18.0f * s), juce::PathStrokeType (1.5f));
        g.setColour (red.withAlpha (0.85f));  g.strokePath (archPath (inner, 12.0f * s), juce::PathStrokeType (1.6f));
    }

    auto panel = [&] (juce::Rectangle<float> r, const juce::String& title, bool centredTitle)
    {
        g.setColour (parchment.brighter (0.08f));  g.fillRoundedRectangle (r, 26.0f * s * 1.5f);
        g.setColour (gold);  g.drawRoundedRectangle (r, 26.0f * s * 1.5f, 2.5f);
        g.setColour (red.withAlpha (0.8f));  g.drawRoundedRectangle (r.reduced (5), 22.0f * s * 1.5f, 1.0f);
        g.setColour (ink);  g.setFont (serif (centredTitle ? 21.0f : 20.0f, true));
        g.drawText (title.toUpperCase(), r.withHeight (46.0f * s * 1.5f).toNearestInt(), juce::Justification::centred);
    };
    panel (R (63, 211, 344, 386), "Pitch", true);
    panel (R (1129, 211, 344, 386), "Volume", true);
    panel (R (60, 600, 350, 250), "Tanpura Mode", true);
    panel (R (1128, 600, 352, 250), "Tonic", true);

    auto display = [&] (juce::Rectangle<float> r, const juce::String& t)
    {
        g.setColour (parchment);  g.fillRoundedRectangle (r, 14.0f);
        g.setColour (ink);        g.drawRoundedRectangle (r, 14.0f, 1.6f);
        g.setFont (serif (19.0f));  g.drawText (t, r.toNearestInt(), juce::Justification::centred);
    };
    display (R (130, 500, 215, 62), pitchText);
    g.setColour (ink);  g.setFont (serif (22.0f, true));
    g.drawText ("<", R (136, 500, 50, 62).toNearestInt(), juce::Justification::centred);
    g.drawText (">", R (289, 500, 50, 62).toNearestInt(), juce::Justification::centred);
    display (R (1203, 500, 200, 62), volumeText);

    // tonic read-out (right-bottom panel)
    g.setColour (red);  g.setFont (serif (34.0f, true));
    g.drawText (saHzText, R (1148, 640, 312, 80).toNearestInt(), juce::Justification::centred);
    g.setColour (ink);  g.setFont (serif (17.0f, false, true));
    g.drawText ("Sa  -  " + noteText, R (1148, 716, 312, 40).toNearestInt(), juce::Justification::centred);
    g.setColour (gold);  g.fillRect (R (1190, 765, 228, 1.5f / s).toNearestInt().toFloat());
    g.setColour (juce::Colour (0xff6b5a44));  g.setFont (serif (13.0f));
    g.drawText ("STRINGS  (Hz)", R (1148, 772, 312, 30).toNearestInt(), juce::Justification::centred);
    g.setColour (ink);  g.setFont (serif (15.0f, true));
    g.drawFittedText (stringsText, R (1160, 800, 288, 40).toNearestInt(), juce::Justification::centred, 2);

    // stereo level meter, top right
    {
        const auto m = juce::Rectangle<float> (42.0f, 29.0f, 204.0f, 44.0f);
        g.setColour (teal);  g.fillRoundedRectangle (m, 10.0f);
        g.setColour (gold);  g.drawRoundedRectangle (m.reduced (0.5f), 10.0f, 1.8f);
        const int N = 24;
        const float x0 = m.getX() + 28.0f, w = m.getWidth() - 40.0f, segW = w / (float) N;
        auto row = [&] (float level, float y, const juce::String& tag)
        {
            const float db = juce::Decibels::gainToDecibels (level, -60.0f);
            const int lit = juce::jlimit (0, N, (int) std::lround ((db + 54.0f) / 54.0f * (float) N));
            for (int k = 0; k < N; ++k)
            {
                juce::Colour c = k < (int) (N * 0.68f) ? juce::Colour (0xffb9dc7a)
                               : k < (int) (N * 0.88f) ? juce::Colour (0xffe8c25a) : juce::Colour (0xffe8602a);
                g.setColour (k < lit ? c : juce::Colour (0xff2a4a47));
                g.fillRoundedRectangle (x0 + (float) k * segW + 0.5f, y, segW - 1.5f, 9.0f, 1.5f);
            }
            g.setColour (parchment.withAlpha (0.9f));  g.setFont (serif (12.0f, true));
            g.drawText (tag, juce::Rectangle<float> (m.getX() + 6.0f, y - 3.0f, 18.0f, 15.0f).toNearestInt(), juce::Justification::centred);
        };
        row (meterL, m.getY() + 9.0f, "L");
        row (meterR, m.getY() + 25.0f, "R");
    }
}

void SwaranaContent::renderBackground()
{
    const int w = getWidth(), h = getHeight();
    const int pw = (int) (w * 2 * pixelScale), ph = (int) (h * 2 * pixelScale);   // 2x for hi-dpi, more when the window is enlarged
    if (showingAdvanced || w <= 0 || h <= 0 || bgRenderedFor == juce::Point<int> (pw, ph)) return;
    bgRenderedFor = { pw, ph };
    const int gen = ++bgGeneration;
    juce::Component::SafePointer<SwaranaContent> safe (this);

    juce::Thread::launch ([safe, gen, w, pw, ph]
    {
        // BinaryData is a gzip'd SVG made of plain <path fill d> elements. Each path is turned into a juce::Path
        // (no Components are created, so this is safe off the message thread) and filled at the current size.
        juce::MemoryInputStream raw (BinaryData::bg_pattern_svgz, (size_t) BinaryData::bg_pattern_svgzSize, false);
        juce::GZIPDecompressorInputStream gz (&raw, false, juce::GZIPDecompressorInputStream::gzipFormat);
        juce::MemoryBlock blk;  gz.readIntoMemoryBlock (blk);
        const std::string svg ((const char*) blk.getData(), blk.getSize());

        // Fit the pattern to the window width, top-anchored. At this scale its two side frames land exactly behind
        // the Pitch / Volume panels (which are drawn slightly larger so they fully cover them) and its arch
        // ring lands behind the arch frame drawn by paint().
        const auto view = juce::AffineTransform::scale ((float) pw / 1652.0f);

        juce::Image img (juce::Image::ARGB, pw, ph, true);
        {
            juce::Graphics g (img);
            size_t pos = 0;
            for (;;)
            {
                pos = svg.find ("<path fill=\"#", pos);
                if (pos == std::string::npos) break;
                const auto colour = juce::Colour ((juce::uint32) (0xff000000u | (juce::uint32) std::strtoul (svg.substr (pos + 13, 6).c_str(), nullptr, 16)));
                const size_t d0 = svg.find (" d=\"", pos);
                if (d0 == std::string::npos) break;
                const size_t d1 = svg.find ('"', d0 + 4);
                if (d1 == std::string::npos) break;
                const auto path = juce::Drawable::parseSVGPath (juce::String (svg.substr (d0 + 4, d1 - d0 - 4)));
                g.setColour (colour);
                g.fillPath (path, view);
                pos = d1;
            }
        }

        juce::MessageManager::callAsync ([safe, gen, img]
        {
            if (safe != nullptr && gen == safe->bgGeneration) { safe->bgImage = img; safe->repaint(); }
        });
    });
}

void SwaranaContent::resized()
{
    renderBackground();
    if (browser != nullptr) browser->setBounds (getLocalBounds());
    const float s = (float) getWidth() / 1536.0f;
    auto I = [s] (float x, float y, float w, float h) { return juce::Rectangle<int> ((int) (x * s), (int) (y * s), (int) (w * s), (int) (h * s)); };

    advanced.setBounds (30, 86, 900, 456);          // scroll view inside the border band, below the title banner
    advancedBtn.setBounds (getWidth() - 88, 28, 46, 46);                          // gear stays top-right on both pages

    presetPrev.setBounds (I (460, 126, 70, 46));
    presetNext.setBounds (I (946, 126, 70, 46));
    presetPill.setBounds (I (590, 126, 356, 46));
    pitchKnob.setBounds (I (130, 275, 210, 210));
    volumeKnob.setBounds (I (1196, 275, 210, 210));
    prevBtn.setBounds (I (136, 508, 44, 46));
    nextBtn.setBounds (I (295, 508, 44, 46));

    for (int i = 0; i < 3; ++i)
    {
        modeBtn[(size_t) i].setBounds (I (140, 672.0f + 46.0f * (float) i, 240, 44));
    }
}

void SwaranaContent::setPixelScale (float k)
{
    const float q = juce::jlimit (1.0f, 2.0f, std::ceil (k * 2.0f) / 2.0f);    // steps, so dragging does not re-render constantly
    if (std::abs (q - pixelScale) > 0.01f) { pixelScale = q; renderBackground(); repaint(); }
}

//==============================================================================
SwaranaEditor::SwaranaEditor (TanpuraAudioProcessor& p)
    : AudioProcessorEditor (&p), content (p)
{
    addAndMakeVisible (content);
    content.onHeightChanged = [this] (int h) { applyPage (h); };
    setConstrainer (&constrainer);
    setResizable (true, true);
    contentH = 568;
    constrainer.setFixedAspectRatio (960.0 / 568.0);
    constrainer.setSizeLimits (640, (int) (640.0 * 568.0 / 960.0), 2200, (int) (2200.0 * 568.0 / 960.0));
    setSize (960, 568);
}

void SwaranaEditor::applyPage (int h)
{
    contentH = h;
    const double aspect = 960.0 / (double) h;
    constrainer.setFixedAspectRatio (aspect);
    constrainer.setSizeLimits (640, (int) (640.0 / aspect), 2200, (int) (2200.0 / aspect));
    const int w = std::max (640, getWidth());
    setSize (w, (int) std::lround ((double) w / aspect));
}

void SwaranaEditor::resized()
{
    const float k = (float) getWidth() / 960.0f;
    content.setBounds (0, 0, 960, contentH);
    content.setTransform (juce::AffineTransform::scale (k));
    content.setPixelScale (k);
}
