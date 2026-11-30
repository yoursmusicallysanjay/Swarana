// TanpuraEngine.h
// Header-only, JUCE-free physical-model tanpura engine.
//
//  * Up to 6 digital-waveguide strings (fractional delay + loop filter)
//  * "Jivari" bridge: (a) small energy-preserving bridge-graze delay modulation in the loop,
//    (b) a buzz layer = asymmetric waveshaper on the string output, high-passed and
//    scaled by the string envelope with a post-pluck "bloom", (c) loop brightness swell
//  * Endless pluck-cycle scheduler (traditional / reverse / ping-pong / random order)
//  * Body resonances, stereo spread, soft limiter
//
// All pitches are supplied by the caller (Hz per string), so every swara /
// octave / tuning system combination is just a frequency.

#pragma once
#include "SampleBank.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace tanpura
{
constexpr int    kMaxStrings = 6;
constexpr double kPi         = 3.14159265358979323846;

//==============================================================================
inline float fastTanh (float x) noexcept
{
    x = std::max (-3.0f, std::min (3.0f, x));
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

struct Rng
{
    uint32_t s = 2463534242u;
    void seed (uint32_t v) noexcept { s = v != 0 ? v : 2463534242u; }
    uint32_t next() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() noexcept { return (float) (next() >> 8) * (1.0f / 16777216.0f); }   // [0,1)
    float bi()  noexcept { return uni() * 2.0f - 1.0f; }                              // [-1,1)
};

// H(z) = (b0 + b1 z^-1) / (1 + a1 z^-1)  -> phase delay in samples at angular freq w
inline double phaseDelay (double b0, double b1, double a1, double w) noexcept
{
    const std::complex<double> zi = std::polar (1.0, -w);
    const std::complex<double> h  = (b0 + b1 * zi) / (1.0 + a1 * zi);
    return -std::arg (h) / w;
}
inline double magnitudeAt (double b0, double b1, double a1, double w) noexcept
{
    const std::complex<double> zi = std::polar (1.0, -w);
    return std::abs ((b0 + b1 * zi) / (1.0 + a1 * zi));
}

//==============================================================================
struct BandPass
{
    float b0 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void set (double fs, double f, double q)
    {
        const double w  = 2.0 * kPi * f / fs;
        const double al = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + al;
        b0 = (float) (al / a0);
        b2 = (float) (-al / a0);
        a1 = (float) (-2.0 * std::cos (w) / a0);
        a2 = (float) ((1.0 - al) / a0);
    }
    void reset() { z1 = z2 = 0; }
    float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = -a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

//==============================================================================
class StringVoice
{
public:
    void prepare (double sampleRate, uint32_t seed)
    {
        sr = sampleRate;
        rng.seed (seed);

        const int need = (int) std::ceil (sr / 10.0) + 16;      // lowest usable f ~ 12 Hz
        int size = 1;
        while (size < need) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;

        exc.assign ((size_t) need, 0.0f);
        noiseTmp.assign ((size_t) need, 0.0f);

        dcR = 1.0 - 2.0 * kPi * 0.8 / sr;                       // ~0.8 Hz DC blocker (phase-compensated)
        envDecay = (float) std::exp (-1.0 / (sr * 0.25));
        smooth   = (float) (1.0 - std::exp (-1.0 / (sr * 0.03)));

        mAvgCoef = (float) (1.0 - std::exp (-1.0 / (sr * 0.3)));

        reset();
    }

    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        wr = 0; lpState = 0; dcX = dcY = 0; env = 0; mAvg = 0; lastY = 0;
        excPos = excLen = 0; s1 = s2 = s3 = 0; energy = 0; hp1 = hp2 = pl1 = pl2 = 0;
        first = true; ctr = 0;
    }

    void configure (float freqHz, float levelIn, float brightness01, float sustainSec,
                    float jivari01, float swellSec, float pluckStrength01)
    {
        freq     = std::max (12.0f, std::min (freqHz, (float) (sr * 0.2)));
        level    = levelIn;
        sustain  = std::max (0.2f, sustainSec);
        jiv      = std::max (0.0f, std::min (1.0f, jivari01));
        strength = pluckStrength01;

        // how many harmonics the loop passes: ~3 (dark) .. ~60 (bright)
        const double reach = 3.0 * std::pow (20.0, (double) std::max (0.0f, std::min (1.0f, brightness01)));
        fcBase = std::min (reach * (double) freq, 0.42 * sr);

        const double tau = std::max (0.02f, swellSec);
        d1 = (float) std::exp (-1.0 / (sr * 2.5 * tau));
        d2 = (float) std::exp (-1.0 / (sr * 0.4 * tau));
        d3 = (float) std::exp (-1.0 / (sr * tau));
        brightness = std::max (0.0f, std::min (1.0f, brightness01));
    }

    // Re-excite the string (works while it is still ringing = endless cycle)
    void pluck (float velocity, float pos01)
    {
        int N = (int) std::lround (sr / (double) freq);
        N = std::max (8, std::min (N, (int) exc.size() - 1));

        const float c = std::max (0.04f, std::min (0.98f, 0.10f + 0.85f * strength * velocity));
        float y = 0.0f;
        for (int k = 0; k < N; ++k)
        {
            y += c * (rng.bi() - y);
            noiseTmp[(size_t) k] = y;
        }

        const int p = std::max (1, (int) std::lround (std::max (0.03f, pos01) * (float) N));
        double mean = 0.0;
        for (int k = 0; k < N; ++k)
        {
            const float e = noiseTmp[(size_t) k] - (k >= p ? noiseTmp[(size_t) (k - p)] : 0.0f);
            exc[(size_t) k] = e;
            mean += e;
        }
        mean /= (double) N;

        float pk = 1.0e-9f;
        for (int k = 0; k < N; ++k)
        {
            const float w = std::sin ((float) kPi * ((float) k + 0.5f) / (float) N);
            exc[(size_t) k] = ((exc[(size_t) k] - (float) mean)) * w;
            pk = std::max (pk, std::fabs (exc[(size_t) k]));
        }
        const float amp = 0.6f * velocity * level / pk;
        for (int k = 0; k < N; ++k) exc[(size_t) k] *= amp;

        excLen = N; excPos = 0;
        s1 = s2 = s3 = 1.0f;     // restart jivari swell / bloom
    }

    float process() noexcept
    {
        if (ctr <= 0 || first) { updateControl(); ctr = 16; }
        --ctr;

        if (first) { delayCur = delayTarget; first = false; }
        else       delayCur += (delayTarget - delayCur) * smooth;

        s1 *= d1; s2 *= d2; s3 *= d3;

        // ---- jivari: bridge "graze" = amplitude-dependent delay modulation ----
        // The string effectively shortens while it presses on the curved bridge.
        // A time-warp preserves energy, so the waveform steepens (harmonics swell in)
        // over many passes instead of simply being clipped away.
        float dEff = delayCur;
        if (jiv > 0.001f && env > 1.0e-7f)
        {
            const float xn = lastY / env;                         // ~[-1,1]
            const float m  = std::max (0.0f, xn);                 // one-sided contact
            mAvg += mAvgCoef * (m - mAvg);
            dEff = delayCur - jivDepth * (m - mAvg);
        }
        dEff = std::max (2.01f, dEff);

        // ---- read (cubic Lagrange) ----
        const double D  = (double) dEff;
        const int    i0 = (int) D;
        const float  f  = (float) (D - (double) i0);
        const float p0 = buf[(size_t) ((wr - (i0 - 1)) & mask)];
        const float p1 = buf[(size_t) ((wr - i0) & mask)];
        const float p2 = buf[(size_t) ((wr - (i0 + 1)) & mask)];
        const float p3 = buf[(size_t) ((wr - (i0 + 2)) & mask)];
        const float cm1 = -f * (f - 1.0f) * (f - 2.0f) * (1.0f / 6.0f);
        const float c0  = (f + 1.0f) * (f - 1.0f) * (f - 2.0f) * 0.5f;
        const float c1  = -(f + 1.0f) * f * (f - 2.0f) * 0.5f;
        const float c2  = (f + 1.0f) * f * (f - 1.0f) * (1.0f / 6.0f);
        const float y   = cm1 * p0 + c0 * p1 + c1 * p2 + c2 * p3;
        lastY = y;
        env = std::max (std::fabs (y), env * envDecay);

        // ---- loop filter: one-pole low-pass ----
        const float out = lpB0 * y + lpA * lpState;
        lpState = out;

        // ---- DC blocker (inside loop, phase accounted for in tuning) ----
        const float dc = out - dcX + (float) dcR * dcY;
        dcX = out; dcY = dc;

        float v = dc * gLoop;
        if (excPos < excLen) v += exc[(size_t) excPos++];

        buf[(size_t) wr] = v;
        wr = (wr + 1) & mask;

        energy += 0.0005f * (y * y - energy);

        // ---- jivari buzz layer (outside the loop: sustain stays exact) ----
        float buzz = 0.0f;
        if (jiv > 0.001f && env > 1.0e-7f)
        {
            const float u  = y / env;
            const float w  = fastTanh (3.0f * (u + 0.35f)) - 0.7299f;      // asymmetric -> even + odd harmonics
            hp1 += (1.0f - hpA) * (w - hp1);   const float h1 = w - hp1;   // 2 x one-pole high-pass
            hp2 += (1.0f - hpA) * (h1 - hp2);  const float h2 = h1 - hp2;
            pl1 += (1.0f - postA) * (h2 - pl1);                            // 2 x one-pole low-pass
            pl2 += (1.0f - postA) * (pl1 - pl2);
            buzz = pl2 * env * jiv * 1.1f * (1.0f - s3);
        }
        return (y + buzz) * level;
    }

    float getEnergy() const noexcept { return energy; }
    float getFrequency() const noexcept { return freq; }

private:
    void updateControl() noexcept
    {
        const float bump = (s1 - s2) * 1.6875f;                         // 0..1 swell bump
        double fc = fcBase * (1.0 + 2.5 * (double) jiv * (double) bump);
        fc = std::min (fc, 0.45 * sr);

        const double a = std::exp (-2.0 * kPi * fc / sr);
        lpA  = (float) a;
        lpB0 = (float) (1.0 - a);

        const double w   = 2.0 * kPi * (double) freq / sr;
        const double pdL = phaseDelay (1.0 - a, 0.0, -a, w);
        const double pdD = phaseDelay (1.0, -1.0, -dcR, w);
        delayTarget = (float) std::max (2.5, sr / (double) freq - pdL - pdD);

        jivDepth = jiv * 0.003f * (float) (sr / (double) freq);   // samples

        hpA = (float) std::exp (-2.0 * kPi * 1.7 * (double) freq / sr);
        postA = (float) std::exp (-2.0 * kPi * std::min (0.42 * sr, (double) freq * (6.0 + 26.0 * (double) brightness)) / sr);

        // per-period loop gain that gives the requested T60 at the fundamental
        const double period = 1.0 / (double) freq;
        double g = std::pow (10.0, -3.0 * period / (double) sustain);
        const double mL = magnitudeAt (1.0 - a, 0.0, -a, w);
        const double mD = magnitudeAt (1.0, -1.0, -dcR, w);
        g /= std::max (0.5, mL * mD);
        gLoop = (float) std::min (g, 0.99995);
    }

    double sr = 48000.0;
    Rng rng;
    std::vector<float> buf, exc, noiseTmp;
    int mask = 0, wr = 0, excPos = 0, excLen = 0, ctr = 0;
    bool first = true;

    float freq = 130.0f, level = 1.0f, sustain = 10.0f, jiv = 0.5f, strength = 0.7f;
    double fcBase = 5000.0, dcR = 0.9999;
    float lpA = 0.5f, lpB0 = 0.5f, lpState = 0.0f;
    float dcX = 0.0f, dcY = 0.0f, env = 0.0f, envDecay = 0.999f;
    float mAvg = 0.0f, mAvgCoef = 0.001f, lastY = 0.0f, jivDepth = 0.0f;
    float delayTarget = 100.0f, delayCur = 100.0f, smooth = 0.001f, gLoop = 0.999f;
    float s1 = 0.0f, s2 = 0.0f, s3 = 0.0f, d1 = 0.9999f, d2 = 0.999f, d3 = 0.999f;
    float hpA = 0.9f, postA = 0.5f, hp1 = 0.0f, hp2 = 0.0f, pl1 = 0.0f, pl2 = 0.0f, brightness = 0.6f;
    float energy = 0.0f;
};

//==============================================================================
struct EngineParams
{
    struct Str { float freq = 130.8f; float level = 0.85f; bool on = false; };
    std::array<Str, kMaxStrings> str {};

    bool  run           = true;
    float cycleSec      = 5.0f;     // length of one full pluck cycle
    float gap           = 0.20f;    // fraction of the cycle left silent at the end
    int   order         = 0;        // 0 traditional, 1 reverse, 2 ping-pong, 3 random
    float humanize      = 0.25f;
    float pluckStrength = 0.70f;
    float pluckPos      = 0.20f;
    float brightness    = 0.60f;
    float sustainSec    = 12.0f;
    float jivari        = 0.60f;
    float swellSec      = 0.80f;
    float body          = 0.40f;
    float width         = 0.70f;
    float releaseSec    = 3.0f;
    float outTrim       = 1.60f;
    bool  useSamples    = false;   // true -> sampled tanpura voices (when a bank is loaded)
    int   sampleReg     = 1;       // 0 Low (Deep), 1 Mid (Classic), 2 High (Bright)
    bool  bankPending   = false;   // sampled source chosen but the bank is still decoding: stay silent, do not fall back to the modelled voices
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < kMaxStrings; ++i)
            voices[(size_t) i].prepare (sr, 0x9E3779B9u * (uint32_t) (i + 1));
        rng.seed (0xC0FFEEu);
        for (auto& v : svoices) v.prepare (sr);

        const double f[4] = { 120.0, 230.0, 380.0, 720.0 };
        const double q[4] = { 7.0, 8.0, 6.0, 5.0 };
        for (size_t i = 0; i < 4; ++i) { body[i].set (sr, f[i], q[i]); body[i].reset(); }

        atk = (float) (1.0 - std::exp (-1.0 / (0.02 * sr)));
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v.reset();
        for (auto& v : svoices) v.reset();
        for (auto& b : body) b.reset();
        masterEnv = 0.0f; cyclePos = 0.0; cycleLen = 1.0; planCount = planIdx = 0;
        wasRunning = false; pingDir = 0; dcL = dcR = 0; dxL = dxR = 0;
    }

    void setBank (const SampleBank* b) noexcept { bank = b; }
    bool sampling() const noexcept { return params.useSamples && bank != nullptr && bank->ready(); }

    void setParams (const EngineParams& p)
    {
        params = p;
        for (int i = 0; i < kMaxStrings; ++i)
            voices[(size_t) i].configure (p.str[(size_t) i].freq, p.str[(size_t) i].level,
                                          p.brightness, p.sustainSec, p.jivari,
                                          p.swellSec, p.pluckStrength);
        for (int i = 0; i < kMaxStrings; ++i)
            svoices[(size_t) i].configure (bank, p.sampleReg, p.str[(size_t) i].freq, p.str[(size_t) i].level, p.brightness, p.sustainSec);
        relCoef = (float) std::exp (-6.9078 / std::max (0.05, (double) p.releaseSec * sr));
        panGainsDirty = true;
    }

    void process (float* outL, float* outR, int n)
    {
        if (panGainsDirty) updatePan();

        const bool run = params.run && ! params.bankPending;      // wait for the sample bank rather than start with the modelled voices
        if (run && ! wasRunning) { cyclePos = 0.0; buildPlan(); }
        wasRunning = run;
        const float target = run ? 1.0f : 0.0f;
        const bool smp = sampling();

        for (int s = 0; s < n; ++s)
        {
            if (target > masterEnv) masterEnv += (1.0f - masterEnv) * atk;
            else                    masterEnv *= relCoef;
            if (! run && masterEnv < 1.0e-5f)
            {
                if (masterEnv > 0.0f) { for (auto& v : voices) v.reset(); for (auto& v : svoices) v.reset(); masterEnv = 0.0f; }
                outL[s] = outR[s] = 0.0f;
                continue;
            }

            if (run)
            {
                while (planIdx < planCount && cyclePos >= plan[(size_t) planIdx].t)
                {
                    const auto& e = plan[(size_t) planIdx++];
                    if (smp) svoices[(size_t) e.str].trigger (e.vel);
                    else     voices[(size_t) e.str].pluck (e.vel, params.pluckPos * (0.9f + 0.2f * rng.uni()));
                }
                cyclePos += 1.0;
                if (cyclePos >= cycleLen) { cyclePos -= cycleLen; buildPlan(); }
            }

            float l = 0.0f, r = 0.0f, mono = 0.0f;
            for (int i = 0; i < kMaxStrings; ++i)
            {
                if (smp)
                {
                    float m, sd; svoices[(size_t) i].process (m, sd);
                    const float sw = params.width * 0.9f;
                    l += m * panL[(size_t) i] + sd * sw;
                    r += m * panR[(size_t) i] - sd * sw;
                    mono += m;
                }
                else
                {
                    const float y = voices[(size_t) i].process();
                    l += y * panL[(size_t) i];
                    r += y * panR[(size_t) i];
                    mono += y;
                }
            }

            float bsum = 0.0f;
            for (auto& b : body) bsum += b.process (mono);
            bsum *= params.body * 0.9f;
            l += bsum; r += bsum;

            // output DC blocker
            const float yl = l - dxL + 0.9995f * dcL; dxL = l; dcL = yl;
            const float yr = r - dxR + 0.9995f * dcR; dxR = r; dcR = yr;

            const float g = params.outTrim * masterEnv;
            outL[s] = fastTanh (yl * g);
            outR[s] = fastTanh (yr * g);
        }
    }

    float stringEnergy (int i) const noexcept { return std::max (voices[(size_t) i].getEnergy(), svoices[(size_t) i].getEnergy()); }

private:
    struct Event { double t; int str; float vel; };

    void updatePan()
    {
        panGainsDirty = false;
        for (int i = 0; i < kMaxStrings; ++i)
        {
            const float pos = ((float) i - 0.5f * (float) (kMaxStrings - 1)) / (0.5f * (float) (kMaxStrings - 1));
            const float p   = std::max (-1.0f, std::min (1.0f, pos * params.width * 0.8f));
            const float a   = (p + 1.0f) * 0.25f * (float) kPi;
            panL[(size_t) i] = std::cos (a);
            panR[(size_t) i] = std::sin (a);
        }
    }

    void buildPlan()
    {
        int idx[kMaxStrings], n = 0;
        for (int i = 0; i < kMaxStrings; ++i)
            if (params.str[(size_t) i].on) idx[n++] = i;

        planCount = planIdx = 0;
        cycleLen = std::max (0.2, (double) params.cycleSec * sr * (1.0 + 0.03 * (double) params.humanize * (double) rng.bi()));
        if (n == 0) return;

        switch (params.order)
        {
            case 1:  std::reverse (idx, idx + n); break;
            case 2:  if (pingDir) std::reverse (idx, idx + n); pingDir ^= 1; break;
            case 3:  for (int i = n - 1; i > 0; --i) std::swap (idx[i], idx[(int) (rng.uni() * (float) (i + 1)) % (i + 1)]); break;
            default: break;
        }

        const double interval = cycleLen * (1.0 - (double) std::max (0.0f, std::min (0.8f, params.gap))) / (double) n;
        double prev = 0.0;
        for (int k = 0; k < n; ++k)
        {
            double t = (double) k * interval;
            const double j = (double) params.humanize * interval * 0.25 * (double) rng.bi();
            t = (k == 0) ? std::fabs (j) : std::max (prev + 0.05 * interval, t + j);
            prev = t;
            plan[(size_t) k] = { t, idx[k], 1.0f - params.humanize * 0.30f * rng.uni() };
        }
        planCount = n;
    }

    double sr = 48000.0;
    EngineParams params;
    std::array<StringVoice, kMaxStrings> voices;
    std::array<BandPass, 4> body;
    Rng rng;

    std::array<Event, kMaxStrings> plan {};
    int planCount = 0, planIdx = 0, pingDir = 0;
    double cyclePos = 0.0, cycleLen = 1.0;
    bool wasRunning = false, panGainsDirty = true;

    const SampleBank* bank = nullptr;
    SampleVoice svoices[kMaxStrings];
    float masterEnv = 0.0f, atk = 0.001f, relCoef = 0.9999f;
    std::array<float, kMaxStrings> panL {}, panR {};
    float dcL = 0, dcR = 0, dxL = 0, dxR = 0;
};

//==============================================================================
// Pitch tables shared by plugin + tests
namespace tuning
{
    enum System { Just = 0, Equal = 1, Pythagorean = 2 };

    inline double ratio (int degree, int system)
    {
        static const double just[12] = { 1.0, 16.0/15, 9.0/8, 6.0/5, 5.0/4, 4.0/3, 45.0/32, 3.0/2, 8.0/5, 5.0/3, 9.0/5, 15.0/8 };
        static const double pyth[12] = { 1.0, 256.0/243, 9.0/8, 32.0/27, 81.0/64, 4.0/3, 729.0/512, 3.0/2, 128.0/81, 27.0/16, 16.0/9, 243.0/128 };
        degree = std::max (0, std::min (11, degree));
        if (system == Equal)       return std::pow (2.0, degree / 12.0);
        if (system == Pythagorean) return pyth[degree];
        return just[degree];
    }

    // octave: -2 = ati-mandra, -1 = mandra, 0 = madhya, +1 = tara
    inline double stringHz (double saHz, int degree, int octave, double cents, int system)
    {
        return saHz * ratio (degree, system) * std::pow (2.0, (double) octave) * std::pow (2.0, cents / 1200.0);
    }
}

} // namespace tanpura
