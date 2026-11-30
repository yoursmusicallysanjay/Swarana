// Sample-engine test: pitch accuracy, loop seams, loudness vs modelled, NaNs; renders demo WAVs.
#include "PluginProcessor.h"
#include <cstdio>

static void setParam (TanpuraAudioProcessor& p, const char* id, float v)
{ auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }

static juce::AudioBuffer<float> render (TanpuraAudioProcessor& p, double sec)
{
    const int n = (int) (sec * 48000); juce::AudioBuffer<float> out (2, n); juce::AudioBuffer<float> b (2, 512);
    for (int pos = 0; pos < n; pos += 512)
    {
        juce::MidiBuffer m; p.processBlock (b, m);
        const int k = std::min (512, n - pos);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, b, c, 0, k);
    }
    return out;
}
static double rms (const juce::AudioBuffer<float>& b, int a, int e)
{ double s = 0; for (int i = a; i < e; ++i) { double m = 0.5 * (b.getSample (0, i) + b.getSample (1, i)); s += m * m; } return std::sqrt (s / std::max (1, e - a)); }

// dominant frequency via autocorrelation-refined spectral peak (brute-force DFT near expected)
static double peakHz (const juce::AudioBuffer<float>& b, int a, int n, double f0)
{
    double best = 0, bf = f0;
    for (double f = f0 * 0.97; f <= f0 * 1.03; f += f0 * 0.0003)
    {
        double re = 0, im = 0; const double w = 2 * M_PI * f / 48000.0;
        for (int i = 0; i < n; i += 2) { const double x = b.getSample (0, a + i) * (0.5 - 0.5 * std::cos (2 * M_PI * i / n)); re += x * std::cos (w * i); im += x * std::sin (w * i); }
        const double m = re * re + im * im; if (m > best) { best = m; bf = f; }
    }
    return bf;
}
static void wav (const juce::AudioBuffer<float>& b, const char* path)
{
    juce::File f (path); f.deleteFile(); juce::WavAudioFormat fmt;
    std::unique_ptr<juce::AudioFormatWriter> w (fmt.createWriterFor (new juce::FileOutputStream (f), 48000.0, 2, 24, {}, 0));
    if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init; int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what); if (! ok) ++fails; };
    TanpuraAudioProcessor p; p.prepareToPlay (48000.0, 512);
    // wait for background bank decode
    for (int i = 0; i < 300 && ! TanpuraAudioProcessor::samplesLoaded(); ++i) juce::Thread::sleep (100);
    check (TanpuraAudioProcessor::samplesLoaded(), "sample bank decoded");

    setParam (p, "reverb", 0.0f);
    // single string: Sa madhya only, plucks 5 s apart
    for (int i = 2; i <= 6; ++i) { juce::String s (i); setParam (p, ("s" + s + "Deg").toRawUTF8(), 12); }
    setParam (p, "s1Deg", 0); setParam (p, "s1Oct", 2);
    const double sa = p.saHzDisplay.load();

    for (int tb = 0; tb < 3; ++tb)
    {
        setParam (p, "source", 0); setParam (p, "timbre", (float) tb);
        p.prepareToPlay (48000.0, 512);
        auto o = render (p, 20.0);
        bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < o.getNumSamples(); ++i) if (! std::isfinite (o.getSample (c, i))) finite = false;
        check (finite, "sampled render finite");
        const double hz = peakHz (o, 48000 * 3, 48000, sa);
        std::printf ("   timbre %d: Sa=%.2f Hz measured %.2f Hz (%.1f cents), rms %.4f\n", tb, sa, hz, 1200 * std::log2 (hz / sa), rms (o, 48000 * 3, 48000 * 8));
        check (std::abs (1200 * std::log2 (hz / sa)) < 12.0, "pitch within 12 cents of Sa");
        // continuity: max sample-to-sample jump relative to rms in the looping region
        double mj = 0, r = rms (o, 48000 * 8, 48000 * 20);
        for (int i = 48000 * 8; i < 48000 * 20; ++i) mj = std::max (mj, (double) std::abs (o.getSample (0, i) - o.getSample (0, i - 1)));
        std::printf("   max step/rms = %.2f\n", mj / r);
        check (mj / r < 12.0, "no clicks in sustained/looped region");
    }
    // loudness vs modelled
    setParam (p, "timbre", 1); setParam (p, "source", 1); p.prepareToPlay (48000.0, 512);
    auto mdl = render (p, 12.0); setParam (p, "source", 0); p.prepareToPlay (48000.0, 512); auto smp = render (p, 12.0);
    std::printf ("   rms modelled %.4f vs sampled %.4f\n", rms (mdl, 48000 * 4, 48000 * 12), rms (smp, 48000 * 4, 48000 * 12));

    // demo: full 4-string Sa Pa Sa Sa, each timbre
    p.applyPreset (0); setParam (p, "reverb", 0.18f);
    const char* names[3] = { "deep", "classic", "bright" };
    for (int tb = 0; tb < 3; ++tb)
    {
        setParam (p, "timbre", (float) tb); p.prepareToPlay (48000.0, 512);
        auto o = render (p, 30.0); float pk = o.getMagnitude (0, o.getNumSamples());
        std::printf ("   demo %s peak %.3f\n", names[tb], pk);
        check (pk > 0.05f && pk < 1.0f, "demo level sane");
        wav (o, (juce::String ("/home/claude/out/demo_sampled_") + names[tb] + ".wav").toRawUTF8());
    }
    std::printf ("%d failure(s)\n", fails); return fails;
}
