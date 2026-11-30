// Offline render harness for the tanpura engine (no JUCE needed).
//   g++ -O2 -std=c++17 -I../Source render_test.cpp -o render_test
//   ./render_test <outdir>
#include "TanpuraEngine.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace tanpura;

static void writeWav24 (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) { std::perror (path.c_str()); return; }
    const uint32_t n = (uint32_t) L.size(), dataBytes = n * 2 * 3, riff = 36 + dataBytes;
    const uint16_t ch = 2, bits = 24, fmt = 1, align = ch * bits / 8;
    const uint32_t byteRate = (uint32_t) sr * align, fmtLen = 16, srU = (uint32_t) sr;
    std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f);
    std::fwrite (&fmtLen, 4, 1, f); std::fwrite (&fmt, 2, 1, f); std::fwrite (&ch, 2, 1, f);
    std::fwrite (&srU, 4, 1, f); std::fwrite (&byteRate, 4, 1, f); std::fwrite (&align, 2, 1, f);
    std::fwrite (&bits, 2, 1, f); std::fwrite ("data", 1, 4, f); std::fwrite (&dataBytes, 4, 1, f);
    auto put = [&] (float x)
    {
        int v = (int) std::lround (std::max (-1.0f, std::min (1.0f, x)) * 8388607.0f);
        unsigned char b[3] = { (unsigned char) (v & 0xFF), (unsigned char) ((v >> 8) & 0xFF), (unsigned char) ((v >> 16) & 0xFF) };
        std::fwrite (b, 1, 3, f);
    };
    for (uint32_t i = 0; i < n; ++i) { put (L[i]); put (R[i]); }
    std::fclose (f);
}

static void render (const EngineParams& p, double seconds, int sr, std::vector<float>& L, std::vector<float>& R)
{
    Engine e;
    e.prepare ((double) sr);
    e.setParams (p);
    const int total = (int) (seconds * sr);
    L.assign ((size_t) total, 0.0f); R.assign ((size_t) total, 0.0f);
    const int block = 512;
    for (int i = 0; i < total; i += block)
    {
        const int n = std::min (block, total - i);
        e.process (L.data() + i, R.data() + i, n);
    }
}

struct Preset { const char* name; int deg[4]; int oct[4]; };

int main (int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : ".";
    const int sr = 48000;
    std::vector<float> L, R;

    // ---- 1. pitch accuracy: single string, no jivari / with jivari
    {
        const double freqs[] = { 32.7, 65.4, 98.0, 130.8, 196.0, 261.6, 392.0, 523.3, 1046.5, 1568.0 };
        for (double jv : { 0.0, 0.6 })
            for (double f : freqs)
            {
                EngineParams p;
                p.str[0] = { (float) f, 1.0f, true };
                p.humanize = 0.0f; p.cycleSec = 40.0f; p.jivari = (float) jv; p.body = 0.0f;
                render (p, 8.0, sr, L, R);
                char name[128];
                std::snprintf (name, sizeof name, "/pitch_f%07.1f_j%.1f.wav", f, jv);
                writeWav24 (out + name, L, R, sr);
            }
    }

    // ---- 2. decay / jivari sweep at Sa = 130.8 Hz
    for (double jv : { 0.0, 0.3, 0.6, 1.0 })
    {
        EngineParams p;
        p.str[0] = { 130.8f, 1.0f, true };
        p.humanize = 0.0f; p.cycleSec = 60.0f; p.jivari = (float) jv; p.body = 0.0f; p.sustainSec = 12.0f;
        render (p, 20.0, sr, L, R);
        char name[96]; std::snprintf (name, sizeof name, "/decay_j%.1f.wav", jv);
        writeWav24 (out + name, L, R, sr);
    }

    // ---- 3. demos: classical tunings, Sa = C# (Kali 1) ~ 138.6 Hz, just intonation
    const Preset presets[] = {
        { "SaPaSaSa",        { 7, 0, 0, 0 },  { -1, 0, 0, -1 } },
        { "SaMaSaSa",        { 5, 0, 0, 0 },  { -1, 0, 0, -1 } },
        { "SaNiSaSa",        { 11, 0, 0, 0 }, { -1, 0, 0, -1 } },
        { "SaTeevraMaSaSa",  { 6, 0, 0, 0 },  { -1, 0, 0, -1 } },
        { "SaSaSaSa",        { 0, 0, 0, 0 },  { 0, 0, 0, -1 } },
    };
    const double sa = 440.0 * std::pow (2.0, (49 - 69) / 12.0);   // C#3 ~ 138.6 Hz
    for (const auto& pr : presets)
    {
        EngineParams p;
        for (int i = 0; i < 4; ++i)
            p.str[(size_t) i] = { (float) tuning::stringHz (sa, pr.deg[i], pr.oct[i], 0.0, tuning::Just), 0.85f, true };
        render (p, 45.0, sr, L, R);

        float pk = 0; double dc = 0;
        for (size_t i = 0; i < L.size(); ++i) { pk = std::max ({ pk, std::fabs (L[i]), std::fabs (R[i]) }); dc += L[i]; }
        std::printf ("%-18s peak %.3f  dc %.2e  finite:%d\n", pr.name, pk, dc / (double) L.size(),
                     (int) std::isfinite (pk));
        writeWav24 (out + "/demo_" + pr.name + ".wav", L, R, sr);
    }

    // ---- 4. stress: all 6 strings, jivari 1, bright 1, short cycle, long sustain, 90 s -> must stay bounded
    {
        EngineParams p;
        for (int i = 0; i < 6; ++i) p.str[(size_t) i] = { 80.0f + 55.0f * (float) i, 1.0f, true };
        p.jivari = 1.0f; p.brightness = 1.0f; p.sustainSec = 30.0f; p.cycleSec = 1.5f; p.gap = 0.0f; p.pluckStrength = 1.0f;
        render (p, 90.0, sr, L, R);
        float pkEarly = 0, pkLate = 0;
        for (size_t i = 0; i < L.size(); ++i)
        {
            const float a = std::max (std::fabs (L[i]), std::fabs (R[i]));
            if (i < (size_t) (10 * sr)) pkEarly = std::max (pkEarly, a); else pkLate = std::max (pkLate, a);
            if (! std::isfinite (a)) { std::printf ("STRESS: NaN/inf at %zu\n", i); return 1; }
        }
        std::printf ("stress  peak first10s %.3f  later %.3f\n", pkEarly, pkLate);
        writeWav24 (out + "/stress.wav", L, R, sr);
    }
    return 0;
}
