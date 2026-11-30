// Swarana - sampled tanpura bank + sample voice (JUCE-free, real-time safe once loaded)
#pragma once
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace tanpura
{
struct SampleEntry
{
    int    reg = 0;            // 0 Low, 1 Mid, 2 High
    int    key = 0;            // key midi (nominal name)
    float  f0 = 130.0f;        // measured fundamental of the string tone
    int    loopStart = 0, loopEnd = 0;
    float  slopeDbPerSec = -3.0f;   // natural decay inside the loop region (negative)
    double sr = 48000.0;
    int    frames = 0;
    std::vector<int16_t> data; // interleaved stereo
};

class SampleBank
{
public:
    std::vector<SampleEntry> entries;
    bool ready() const noexcept { return ! entries.empty(); }

    // nearest entry by pitch inside a register; falls back to other registers if empty
    const SampleEntry* pick (int reg, float freq) const noexcept
    {
        const SampleEntry* best = nullptr; float bd = 1.0e9f;
        const float lf = std::log2 (std::max (1.0f, freq));
        for (const auto& e : entries)
        {
            const float d = std::fabs (lf - std::log2 (e.f0)) + (e.reg == reg ? 0.0f : 0.35f);
            if (d < bd) { bd = d; best = &e; }
        }
        return best;
    }
};

class SampleVoice
{
public:
    static constexpr int kSub = 5;

    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& s : sub) s.active = false; lpL = lpR = 0.0f; }

    void configure (const SampleBank* b, int reg, float freqHz, float level, float brightness01, float sustainSec)
    {
        bank = b; registerIdx = reg; freq = freqHz; lvl = level;
        decayScale = 12.0f / std::max(1.0f, sustainSec);
        const float fc = 1500.0f + 16000.0f * brightness01 * brightness01;   // brightness -> output low-pass
        lpA = 1.0f - std::exp (-6.2831853f * std::min (fc, 0.45f * (float) sr) / (float) sr);
    }

    void trigger (float velocity)
    {
        if (bank == nullptr || ! bank->ready()) return;
        const SampleEntry* e = bank->pick (registerIdx, freq);
        if (e == nullptr) return;
        // free slot, else steal the oldest (it is long decayed by then)
        int slot = -1; double oldest = -1.0; int oi = 0;
        for (int i = 0; i < kSub; ++i)
        {
            if (! sub[(size_t) i].active) { slot = i; break; }
            if (sub[(size_t) i].age > oldest) { oldest = sub[(size_t) i].age; oi = i; }
        }
        if (slot < 0) slot = oi;
        // gently release the previous pluck of this string so lows do not pile up
        for (auto& o : sub) if (o.active && ! o.fading && o.age > 0.0) { o.fading = true; o.fadeStep = (float) (1.0 / (6.0 * sr)); }
        auto& t = sub[(size_t) slot];
        t.e = e; t.pos = 0.0; t.rate = (double) freq / (double) e->f0 * e->sr / sr;
        t.age = 0.0; t.gain = lvl * (0.55f + 0.45f * velocity) * 1.1f; t.active = true; t.fading = false; t.fade = 1.0f; t.looped = false;
        t.dbPerSample = (double) e->slopeDbPerSec * decayScale / sr;
        t.loopDb = 0.0; t.fadeStep = 0.0f;
    }

    // returns mid and side
    void process (float& mid, float& side) noexcept
    {
        float l = 0.0f, r = 0.0f;
        for (auto& s : sub)
        {
            if (! s.active) continue;
            const SampleEntry& e = *s.e;
            const int16_t* d = e.data.data();
            const int ls = e.loopStart, le = e.loopEnd, L = le - ls;
            double p = s.pos;
            const int i0 = (int) p; const float f = (float) (p - (double) i0);
            float a[4][2];
            for (int k = 0; k < 4; ++k)
            {
                int ix = i0 - 1 + k;
                if (ix >= le) ix -= L * (1 + (ix - le) / L);
                if (ix < 0) ix = 0;
                a[k][0] = (float) d[2 * ix]; a[k][1] = (float) d[2 * ix + 1];
            }
            const float cm1 = -f * (f - 1.0f) * (f - 2.0f) * (1.0f / 6.0f);
            const float c0  = (f + 1.0f) * (f - 1.0f) * (f - 2.0f) * 0.5f;
            const float c1  = -(f + 1.0f) * f * (f - 2.0f) * 0.5f;
            const float c2  = (f + 1.0f) * f * (f - 1.0f) * (1.0f / 6.0f);
            const float yl = cm1 * a[0][0] + c0 * a[1][0] + c1 * a[2][0] + c2 * a[3][0];
            const float yr = cm1 * a[0][1] + c0 * a[1][1] + c1 * a[2][1] + c2 * a[3][1];

            // natural decay is re-applied only after the loop begins (loop body was gain-flattened)
            float g = s.gain * (1.0f / 32768.0f);
            if (p >= (double) ls || s.loopDb < 0.0 || s.looped)
            {
                s.looped = true;
                s.loopDb += s.dbPerSample * s.rate * (sr / e.sr);     // dB per output sample
                g *= std::pow (10.0f, (float) (s.loopDb * 0.05));
                if (s.loopDb < -70.0) s.active = false;
            }
            if (s.fading) { s.fade -= s.fadeStep; if (s.fade <= 0.0f) { s.active = false; continue; } g *= s.fade; }
            l += yl * g; r += yr * g;

            p += s.rate;
            if (p >= (double) le) p -= (double) L * std::floor ((p - (double) ls) / (double) L);
            s.pos = p; s.age += 1.0;
        }
        lpL += lpA * (l - lpL); lpR += lpA * (r - lpR);
        mid = 0.5f * (lpL + lpR); side = 0.5f * (lpL - lpR);
        energy += 0.0005f * (mid * mid * 40.0f - energy);
    }

    float getEnergy() const noexcept { return energy; }
    bool isActive() const noexcept { for (auto& s : sub) if (s.active) return true; return false; }

private:
    struct Sub
    {
        const SampleEntry* e = nullptr; double pos = 0, rate = 1, age = 0, dbPerSample = 0, loopDb = 0;
        float gain = 0, fade = 1, fadeStep = 0; bool active = false, fading = false, looped = false;
    };
    Sub sub[kSub];
    const SampleBank* bank = nullptr;
    double sr = 48000.0;
    int registerIdx = 1; float freq = 130.8f, lvl = 1.0f, decayScale = 1.0f, lpA = 0.5f, lpL = 0, lpR = 0, energy = 0;
};
}
