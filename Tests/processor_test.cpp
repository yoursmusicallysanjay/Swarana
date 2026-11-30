// Headless test of the JUCE processor: parameter wiring, presets, MIDI gate/follow.
#include "PluginProcessor.h"
#include <cstdio>

static float peakOf (const juce::AudioBuffer<float>& b)
{
    float pk = 0; for (int c = 0; c < b.getNumChannels(); ++c) pk = std::max (pk, b.getMagnitude (c, 0, b.getNumSamples()));
    return pk;
}

static float run (TanpuraAudioProcessor& p, double seconds, juce::MidiBuffer firstBlockMidi = {})
{
    juce::AudioBuffer<float> buf (2, 512);
    float pk = 0;
    const int blocks = (int) (seconds * 48000 / 512);
    for (int i = 0; i < blocks; ++i)
    {
        juce::MidiBuffer m; if (i == 0) m = firstBlockMidi;
        p.processBlock (buf, m);
        pk = std::max (pk, peakOf (buf));
        for (int c = 0; c < 2; ++c) for (int s = 0; s < 512; ++s) if (! std::isfinite (buf.getSample (c, s))) { std::printf ("NaN!\n"); return -1; }
    }
    return pk;
}

static void setParam (TanpuraAudioProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };

    TanpuraAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    // the sample bank decodes on a background thread; the engine stays silent until it is ready
    for (int i = 0; i < 400 && ! TanpuraAudioProcessor::samplesLoaded(); ++i) juce::Thread::sleep (25);
    check (TanpuraAudioProcessor::samplesLoaded(), "sample bank loaded");

    // default: Sa = C#3 just, Pa mandra / Sa / Sa / Sa mandra
    float pk = run (p, 3.0);
    std::printf ("   (peak over first 3 s = %.3f)\n", pk);
    check (pk > 0.05f && pk < 1.0f, "default state makes sound");
    const float sa = p.saHzDisplay.load();
    check (std::abs (sa - 138.59f) < 0.1f, "Sa = C#3 = 138.59 Hz");
    check (std::abs (p.stringHzDisplay[0].load() - sa * 1.5f * 0.5f) < 0.05f, "string 1 = mandra Pa (3/2 just, -1 octave)");
    check (std::abs (p.stringHzDisplay[1].load() - sa) < 0.05f, "string 2 = Sa madhya");
    check (std::abs (p.stringHzDisplay[3].load() - sa * 0.5f) < 0.05f, "string 4 = Sa mandra");
    check (p.stringHzDisplay[4].load() == 0.0f, "string 5 off");

    check (TanpuraAudioProcessor::presets().size() >= 100, "100+ tuning presets generated");
    check (p.findMatchingPreset() == 0, "default state matches preset 0 (Sa Pa Sa Sa)");
    // preset 1 = Sa Ma Sa Sa, then Teevra Ma preset 4, in just: 45/32
    p.applyPreset (1); run (p, 0.2);
    check (std::abs (p.stringHzDisplay[0].load() - sa * 4.0f / 3.0f * 0.5f) < 0.05f, "preset Sa Ma Sa Sa -> string 1 = mandra Ma 4/3");
    p.applyPreset (4); run (p, 0.2);
    check (p.findMatchingPreset() == 4, "preset detection follows applyPreset");
    check (std::abs (p.stringHzDisplay[0].load() - sa * 45.0f / 32.0f * 0.5f) < 0.05f, "preset Teevra Ma -> 45/32");
    setParam (p, "tuning", 1); run (p, 0.2);
    check (std::abs (p.stringHzDisplay[0].load() - sa * std::pow (2.0f, 6.0f / 12.0f) * 0.5f) < 0.05f, "equal temperament Teevra Ma = 2^(6/12)");
    setParam (p, "tuning", 0);

    // Sa root change: D (index 2), oct 3 -> D3 = 146.83
    setParam (p, "saRoot", 2); run (p, 0.2);
    check (std::abs (p.saHzDisplay.load() - 146.83f) < 0.1f, "Sa root D -> 146.83 Hz");
    setParam (p, "saRoot", 1);

    // MIDI gate: silent without notes, sound with note, rings out after note off
    setParam (p, "mode", 1);
    TanpuraAudioProcessor g; g.prepareToPlay (48000.0, 512);
    { auto* prm = g.apvts.getParameter ("mode"); prm->setValueNotifyingHost (prm->convertTo0to1 (1.0f)); }
    check (run (g, 2.0) < 1.0e-4f, "MIDI gate: silent with no note held");
    juce::MidiBuffer on; on.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), 0);   // A2 = 110 Hz
    { auto* prm = g.apvts.getParameter ("midiFollow"); prm->setValueNotifyingHost (1.0f); }
    check (run (g, 3.0, on) > 0.05f, "MIDI gate: note-on starts the drone");
    check (std::abs (g.saHzDisplay.load() - 220.0f) < 0.2f, "Sa follows MIDI note 57 -> 220 Hz");
    juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 57), 0);
    const float tail = run (g, 0.3, off);
    check (tail > 0.005f, "rings during release after note-off");
    run (g, 8.0);
    check (run (g, 0.5) < 1.0e-3f, "silent 8 s after note-off (release 3 s)");

    std::printf (fails ? "\n%d FAILED\n" : "\nall passed\n", fails);
    return fails;
}
