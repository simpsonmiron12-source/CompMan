// ProStages.h - CompMan 4-band EQ and 3-band multiband compressor. Plain C++17, no JUCE dependency.
#pragma once

#include "CompManEngine.h"   // Biquad, LR4 (via Ducker.h), computeGainReductionDb

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace compman
{

//==============================================================================
// 4-band EQ: low shelf, two bells, high shelf
//==============================================================================
struct EQParams
{
    bool  on = false;
    float lowHz = 100.0f,  lowDb = 0.0f;
    float lmHz  = 400.0f,  lmDb  = 0.0f, lmQ = 1.0f;
    float hmHz  = 3000.0f, hmDb  = 0.0f, hmQ = 1.0f;
    float highHz = 10000.0f, highDb = 0.0f;

    bool operator== (const EQParams& o) const
    {
        auto same = [] (float a, float b) { return ! (a < b) && ! (b < a); };
        return on == o.on && same (lowHz, o.lowHz) && same (lowDb, o.lowDb) && same (lmHz, o.lmHz) && same (lmDb, o.lmDb)
            && same (lmQ, o.lmQ) && same (hmHz, o.hmHz) && same (hmDb, o.hmDb) && same (hmQ, o.hmQ)
            && same (highHz, o.highHz) && same (highDb, o.highDb);
    }
    bool operator!= (const EQParams& o) const { return ! (*this == o); }
};

class FourBandEQ
{
public:
    static constexpr int kMaxChannels = 2;

    void prepare (double sampleRate) { sr = sampleRate > 0 ? sampleRate : 44100.0; reset(); design (params); }
    void reset() { for (auto& c : bands) for (auto& b : c) b.reset(); }

    void setParams (const EQParams& p)
    {
        if (p != params) { params = p; design (p); }
    }

    void process (float* const* ch, int numChannels, int numSamples) noexcept
    {
        if (! params.on) return;
        numChannels = std::min (numChannels, kMaxChannels);
        for (int c = 0; c < numChannels; ++c)
        {
            auto& b = bands[(size_t) c];
            float* x = ch[c];
            for (int n = 0; n < numSamples; ++n)
            {
                float v = x[n];
                for (int k = 0; k < 4; ++k) if (active[(size_t) k]) v = b[(size_t) k].process (v);
                x[n] = v;
            }
        }
    }

    // Combined response in dB (for the GUI curve)
    static float responseDb (const EQParams& p, double sr, double hz)
    {
        Biquad f[4]; designInto (p, sr, f);
        float db = 0.0f;
        const float gains[4] = { p.lowDb, p.lmDb, p.hmDb, p.highDb };
        for (int k = 0; k < 4; ++k) if (std::abs (gains[k]) > 0.01f) db += f[k].magnitudeDb (sr, hz);
        return db;
    }

private:
    static void designInto (const EQParams& p, double sr, Biquad* f)
    {
        f[0].setLowShelf  (sr, p.lowHz, 0.7071, p.lowDb);
        f[1].setPeak      (sr, p.lmHz, std::max (0.1f, p.lmQ), p.lmDb);
        f[2].setPeak      (sr, p.hmHz, std::max (0.1f, p.hmQ), p.hmDb);
        f[3].setHighShelf (sr, p.highHz, 0.7071, p.highDb);
    }

    void design (const EQParams& p)
    {
        Biquad f[4]; designInto (p, sr, f);
        const float gains[4] = { p.lowDb, p.lmDb, p.hmDb, p.highDb };
        for (int k = 0; k < 4; ++k)
        {
            active[(size_t) k] = std::abs (gains[k]) > 0.01f;
            for (auto& c : bands) c[(size_t) k].copyCoeffs (f[k]);
        }
    }

    double sr = 44100.0;
    EQParams params;
    std::array<bool, 4> active {};
    std::array<std::array<Biquad, 4>, kMaxChannels> bands {};
};

//==============================================================================
// 3-band multiband compressor (Linkwitz-Riley split, sums back flat)
//==============================================================================
struct MBParams
{
    bool  on = false;
    float xLowHz = 200.0f, xHighHz = 3000.0f;
    std::array<float, 3> thresholdDb { -20.0f, -20.0f, -20.0f };
    std::array<float, 3> ratio       { 3.0f, 3.0f, 3.0f };
    std::array<float, 3> gainDb      { 0.0f, 0.0f, 0.0f };
    float attackMs = 10.0f, releaseMs = 120.0f;
};

class MultibandComp
{
public:
    static constexpr int kMaxChannels = 2;

    void prepare (double sampleRate)
    {
        sr = sampleRate > 0 ? sampleRate : 44100.0;
        for (auto& path : split) for (auto& s : path) s = Split {};
        env.fill (0.0f); gr.fill (0.0f);
        curLow = params.xLowHz; curHigh = params.xHighHz;
        updateCoeffs (true);
    }

    void setParams (const MBParams& p) { params = p; }

    // Process the compressed (wet) and the dry signal. The dry signal goes through the same
    // crossover at unity gain so both stay phase-aligned for parallel mixing.
    void process (float* const* wet, float* const* dry, int numChannels, int numSamples) noexcept
    {
        if (! params.on) { for (auto& m : meterGr) m.store (0.0f); return; }
        numChannels = std::min (numChannels, kMaxChannels);
        updateCoeffs (false);

        const float atk = coef (std::max (0.1f, params.attackMs)), rel = coef (std::max (5.0f, params.releaseMs));
        const float envAtk = coef (0.5f), envRel = coef (30.0f);
        std::array<float, 3> makeup {}, blockGr {};
        for (int b = 0; b < 3; ++b) makeup[(size_t) b] = std::pow (10.0f, params.gainDb[(size_t) b] * 0.05f);

        for (int n = 0; n < numSamples; ++n)
        {
            float bands[kMaxChannels][3] {};
            float peak[3] {};
            for (int c = 0; c < numChannels; ++c)
            {
                splitSample (split[0][(size_t) c], wet[c][n], bands[c]);
                for (int b = 0; b < 3; ++b) peak[b] = std::max (peak[b], std::abs (bands[c][b]));
            }

            float g[3];
            for (int b = 0; b < 3; ++b)
            {
                auto& e = env[(size_t) b];
                e = peak[b] > e ? peak[b] + (e - peak[b]) * envAtk : peak[b] + (e - peak[b]) * envRel;
                const float L = 20.0f * std::log10 (e + 1.0e-9f);
                const float target = computeGainReductionDb (L, params.thresholdDb[(size_t) b], params.ratio[(size_t) b], 6.0f, 0.0f, 40.0f);
                auto& r = gr[(size_t) b];
                r = target > r ? target + (r - target) * atk : target + (r - target) * rel;
                g[b] = std::pow (10.0f, -r * 0.05f) * makeup[(size_t) b];
                blockGr[(size_t) b] = std::max (blockGr[(size_t) b], r);
            }

            for (int c = 0; c < numChannels; ++c)
            {
                wet[c][n] = bands[c][0] * g[0] + bands[c][1] * g[1] + bands[c][2] * g[2];
                float d[3];
                splitSample (split[1][(size_t) c], dry[c][n], d);
                dry[c][n] = d[0] + d[1] + d[2];
            }
        }
        for (int b = 0; b < 3; ++b) meterGr[(size_t) b].store (blockGr[(size_t) b]);
    }

    std::array<std::atomic<float>, 3> meterGr {};

private:
    struct Split { LR4 lowLP, lowHP, highLP, highHP, apLP, apHP; };

    static void splitSample (Split& s, float x, float* out) noexcept
    {
        const float lo = s.lowLP.process (x), rest = s.lowHP.process (x);
        out[1] = s.highLP.process (rest);
        out[2] = s.highHP.process (rest);
        out[0] = s.apLP.process (lo) + s.apHP.process (lo);      // all-pass so the low band stays in phase
    }

    void updateCoeffs (bool force) noexcept
    {
        float lo = std::min (std::max (params.xLowHz, 30.0f), 2000.0f);
        float hi = std::min (std::max (params.xHighHz, 500.0f), 16000.0f);
        if (hi < lo * 2.0f) hi = std::min (16000.0f, lo * 2.0f);
        curLow  = force ? lo : curLow  * std::pow (lo / curLow, 0.35f);
        curHigh = force ? hi : curHigh * std::pow (hi / curHigh, 0.35f);
        Biquad lp, hp, hlp, hhp;
        lp.set (Biquad::Type::LowPass, sr, curLow, 0.7071);   hp.set (Biquad::Type::HighPass, sr, curLow, 0.7071);
        hlp.set (Biquad::Type::LowPass, sr, curHigh, 0.7071); hhp.set (Biquad::Type::HighPass, sr, curHigh, 0.7071);
        for (auto& path : split)
            for (auto& s : path)
            {
                s.lowLP.copyCoeffs (lp);   s.lowHP.copyCoeffs (hp);
                s.highLP.copyCoeffs (hlp); s.highHP.copyCoeffs (hhp);
                s.apLP.copyCoeffs (hlp);   s.apHP.copyCoeffs (hhp);
            }
    }

    float coef (float ms) const noexcept { return (float) std::exp (-1.0 / (ms * 0.001 * sr)); }

    double sr = 44100.0;
    MBParams params;
    std::array<std::array<Split, kMaxChannels>, 2> split {};   // [0] wet, [1] dry
    std::array<float, 3> env {}, gr {};
    float curLow = 200.0f, curHigh = 3000.0f;
};

} // namespace compman
