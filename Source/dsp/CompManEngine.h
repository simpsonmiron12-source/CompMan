// CompManEngine.h — the CompMan dynamics engine.
// Plain C++17, no JUCE dependency, so it can be unit-tested on any machine.
//
// Signal flow (per sample, per channel):
//   input gain -> detector (feedforward/feedback blend, sidechain HPF, peak/RMS blend)
//   -> stereo link -> gain computer (knee, ratio, vari-mu curve, range)
//   -> Transient/Body weighting -> ballistics (attack, release, opto memory, Phrase-Aware Release)
//   -> hold -> upward compression -> makeup                         (Engine::processDynamics)
//   -> character saturation -> dry/wet mix -> output gain -> clipper   (Finisher, can run oversampled)
//
// Lookahead delays the audio (and the dry path) while the detector sees the signal early.
// Mid/Side modes encode L/R to M/S before the detector and decode after the gain stage.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include "Ducker.h"     // Biquad / LR4 filters

namespace compman
{

enum class SatMode : int { Tube = 0, Tape = 1, Diode = 2 };
enum class StereoMode : int { Stereo = 0, MidSide = 1, MidOnly = 2, SideOnly = 3 };
enum class DynMode : int { Compressor = 0, Gate = 1, Expander = 2, DeEsser = 3 };

struct Params
{
    float inputDb     = 0.0f;    // -24 .. +24
    float thresholdDb = -18.0f;  // -60 .. 0
    float ratio       = 4.0f;    // 1 .. 20
    float kneeDb      = 6.0f;    // 0 .. 24
    float attackMs    = 10.0f;   // 0.05 .. 250
    float releaseMs   = 120.0f;  // 5 .. 2500
    float rangeDb     = 40.0f;   // 0 .. 60 (max gain reduction)

    float morphX = 0.0f;         // Morph Pad: x 0 = VCA/Opto side, 1 = FET/Vari-Mu side
    float morphY = 0.0f;         //            y 0 = VCA/FET side,  1 = Opto/Vari-Mu side

    float phrase    = 0.5f;      // Phrase-Aware Release amount 0..1
    float transient = 1.0f;      // GR multiplier on transients 0..2 (0 = transients untouched)
    float body      = 1.0f;      // GR multiplier on sustain   0..2
    float upward    = 0.0f;      // upward compression amount 0..1

    float   drive   = 0.0f;      // saturation 0..1
    SatMode satMode = SatMode::Tube;

    float scHpfHz  = 20.0f;      // sidechain high-pass 20 .. 500 Hz
    float link     = 1.0f;       // stereo link 0..1
    float mix      = 1.0f;       // dry/wet 0..1
    float outputDb = 0.0f;       // -24 .. +24
    bool  autoGain = true;

    float lookaheadMs = 0.0f;    // 0 .. 20
    float holdMs      = 0.0f;    // 0 .. 500
    StereoMode stereoMode = StereoMode::Stereo;
    bool  scListen    = false;   // output the filtered detector signal
    bool  clipOn      = false;   // output soft clipper
    float clipCeilingDb = -0.3f; // -12 .. 0

    // Phase 6
    DynMode mode       = DynMode::Compressor;
    float scLpfHz      = 20000.0f;  // sidechain low-pass (20 kHz = off)
    float scEqFreqHz   = 1000.0f;   // sidechain bell frequency
    float scEqGainDb   = 0.0f;      // sidechain bell gain (0 = off)
    float deessHz      = 6000.0f;   // de-esser frequency
    bool  deessSplit   = true;      // de-esser: duck only the highs (true) or the whole signal

    // Phase 7: features from high-end hardware
    bool  dualRelease  = false;     // fast release for peaks + slow release for the average level
    float releaseSlowMs = 800.0f;   // 100 .. 3000
    float averageMs    = 200.0f;    // 10 .. 1000  (RMS window that decides fast vs slow)
    bool  optoOn       = false;     // optical pre-stage (2:1, program-dependent two-stage release)
    float optoThreshDb = -20.0f;    // -40 .. 0
    int   transformer  = 0;         // 0 off, 1 Nickel (clean), 2 Iron (warm, +low-mids), 3 Steel (open, deep lows)
    int   detTilt      = 0;         // 0 off, 1 medium, 2 strong: detector reacts less to lows, more to highs
    int   topology     = 0;         // 0 auto (from Morph), 1 feed-forward, 2 feedback
    bool  autoThresh   = false;     // threshold follows the input level
    bool  delta        = false;     // listen to what the compressor removes
};

// Behaviour of each corner of the Morph Pad. Values are blended bilinearly.
struct Character
{
    float rmsBlend;   // 0 = peak detector, 1 = RMS detector
    float feedback;   // 0 = feedforward, 1 = feedback topology
    float kneeMul;    // multiplies the user knee
    float atkMul;     // multiplies the user attack
    float relMul;     // multiplies the user release
    float progRel;    // program-dependent (opto-style) release strength
    float variMu;     // ratio rises with level (vari-mu curve)
    float colour;     // built-in harmonic colour
};

namespace detail
{
    constexpr Character kVCA    { 0.30f, 0.00f, 1.0f, 1.00f, 1.0f, 0.0f, 0.0f, 0.00f };
    constexpr Character kFET    { 0.00f, 0.20f, 0.5f, 0.25f, 0.6f, 0.2f, 0.0f, 0.35f };
    constexpr Character kOpto   { 0.80f, 0.60f, 2.5f, 2.00f, 1.5f, 1.0f, 0.0f, 0.10f };
    constexpr Character kVariMu { 0.60f, 0.40f, 3.0f, 1.50f, 1.2f, 0.4f, 1.0f, 0.20f };

    inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
    inline float gainToDb (float g)  noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
    inline float clamp01  (float v)  noexcept { return std::min (1.0f, std::max (0.0f, v)); }
    inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }
}

inline Character blendCharacter (float x, float y) noexcept
{
    using namespace detail;
    x = clamp01 (x); y = clamp01 (y);
    const float w[4] = { (1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y };
    const Character* c[4] = { &kVCA, &kFET, &kOpto, &kVariMu };
    Character r {};
    for (int i = 0; i < 4; ++i)
    {
        r.rmsBlend += w[i] * c[i]->rmsBlend;
        r.feedback += w[i] * c[i]->feedback;
        r.kneeMul  += w[i] * c[i]->kneeMul;
        r.atkMul   += w[i] * c[i]->atkMul;
        r.relMul   += w[i] * c[i]->relMul;
        r.progRel  += w[i] * c[i]->progRel;
        r.variMu   += w[i] * c[i]->variMu;
        r.colour   += w[i] * c[i]->colour;
    }
    return r;
}

// Static gain-computer curve: input level (dB) -> gain reduction (dB, >= 0).
// Exposed so the GUI can draw the exact transfer curve the engine uses.
inline float computeGainReductionDb (float levelDb, float thresholdDb, float ratio,
                                     float kneeDb, float variMu, float rangeDb) noexcept
{
    using namespace detail;
    const float over = levelDb - thresholdDb;
    const float K = std::max (kneeDb, 0.0f);

    float R = std::max (ratio, 1.0f);
    if (variMu > 0.0f)
    {
        // Vari-mu: ratio starts gentle and rises as the signal pushes further over.
        const float rise = std::min (1.0f, std::max (0.15f, (over + K * 0.5f) / (K + 12.0f)));
        R = lerp (R, 1.0f + (R - 1.0f) * rise, variMu);
    }
    const float slope = 1.0f - 1.0f / R;

    float gr;
    if (K < 0.01f)                      gr = over > 0.0f ? slope * over : 0.0f;
    else if (2.0f * over < -K)          gr = 0.0f;
    else if (2.0f * std::abs (over) <= K)
    {
        const float t = over + K * 0.5f;
        gr = slope * t * t / (2.0f * K);
    }
    else                                gr = slope * over;

    return std::min (gr, std::max (rangeDb, 0.0f));
}

// Saturation curves (unity gain for small signals).
inline float saturate (float y, float amount, SatMode mode) noexcept
{
    const float g = 1.0f + amount * 6.0f;
    const float v = y * g;
    float s;
    switch (mode)
    {
        case SatMode::Tube:  s = (std::tanh (v + 0.2f) - std::tanh (0.2f)) / 0.961f; break; // asymmetric -> even harmonics
        case SatMode::Tape:  s = std::tanh (v); break;
        case SatMode::Diode: s = v / std::pow (1.0f + std::pow (std::abs (v), 4.0f), 0.25f); break;
        default:             s = v; break;
    }
    return detail::lerp (y, s / g, std::min (1.0f, amount * 2.0f));
}

// Soft clipper: linear up to 90% of the ceiling, then a smooth curve that never exceeds it.
inline float softClip (float x, float ceiling) noexcept
{
    const float knee = 0.9f * ceiling, room = ceiling - knee;
    const float a = std::abs (x);
    if (a <= knee) return x;
    const float y = knee + room * std::tanh ((a - knee) / room);
    return x < 0.0f ? -y : y;
}

struct Smoother
{
    float cur = 0, tgt = 0, coef = 0; bool first = true;
    void reset (double sr, double secs) { coef = (float) std::exp (-1.0 / (secs * sr)); first = true; }
    void setTarget (float t) { tgt = t; if (first) { cur = t; first = false; } }
    float next() { cur = tgt + (cur - tgt) * coef; return cur; }
};

// Second stage: saturation -> mix -> output gain -> clipper.
// Run it at the base rate, or inside an oversampler for cleaner saturation/clipping.
class Finisher
{
public:
    void prepare (double sampleRate)
    {
        fsr = sampleRate > 0 ? sampleRate : 44100.0;
        outGainS.reset (sampleRate, 0.02); mixS.reset (sampleRate, 0.02);
        colourS.reset (sampleRate, 0.02);  ceilS.reset (sampleRate, 0.02);
        transformer = -1;   // force a redesign
        for (auto& f : tf) { f[0].reset(); f[1].reset(); }
        dcX.fill (0.0f); dcY.fill (0.0f);
    }

    void setParams (const Params& p, float colour) noexcept
    {
        outGainS.setTarget (detail::dbToGain (p.outputDb));
        mixS.setTarget (detail::clamp01 (p.mix));
        colourS.setTarget (detail::clamp01 (colour));
        ceilS.setTarget (detail::dbToGain (std::min (0.0f, std::max (-24.0f, p.clipCeilingDb))));
        satMode = p.satMode; clipOn = p.clipOn; listen = p.scListen || p.delta;
        if (p.transformer != transformer) designTransformer (p.transformer);
    }

    // Output transformer colours (after the parallel mix, before output gain and clipper)
    void designTransformer (int type) noexcept
    {
        transformer = type;
        Biquad a, b;
        switch (type)
        {
            case 1: a.setHighShelf (fsr, 16000.0, 0.7071, -0.4); b.setPeak (fsr, 1000.0, 1.0, 0.0); break;    // Nickel: clean, silky top
            case 2: a.setPeak (fsr, 110.0, 0.8, 1.2);            b.setHighShelf (fsr, 12000.0, 0.7071, -0.5); break; // Iron: low-mid warmth
            case 3: a.setLowShelf (fsr, 40.0, 0.7071, 1.5);      b.setHighShelf (fsr, 10000.0, 0.7071, 0.8); break;  // Steel: deep lows, open highs
            default: break;
        }
        for (auto& f : tf) { f[0].copyCoeffs (a); f[1].copyCoeffs (b); }
    }

    float applyTransformer (int ch, float x) noexcept
    {
        auto& f = tf[(size_t) ch];
        x = f[1].process (f[0].process (x));
        switch (transformer)
        {
            case 1: return x + 0.12f * (std::tanh (x) - x);                                   // gentle odd harmonics
            case 2:
            {
                const float s = (std::tanh (x + 0.25f) - 0.2449187f) / 0.9400148f;           // asymmetric -> even harmonics
                float y = x + 0.3f * (s - x);
                const float out = y - dcX[(size_t) ch] + 0.9993f * dcY[(size_t) ch];          // DC blocker
                dcX[(size_t) ch] = y; dcY[(size_t) ch] = out;
                return out;
            }
            case 3: return x + 0.3f * (std::tanh (1.2f * x) / 1.2f - x);                      // firmer odd harmonics
            default: return x;
        }
    }

    // wet: compressed signal, overwritten with the final output. dry: aligned dry signal.
    // Returns the output peak.
    float process (float* const* wet, const float* const* dry, int numChannels, int numSamples) noexcept
    {
        float peak = 0.0f;
        for (int n = 0; n < numSamples; ++n)
        {
            const float outGain = outGainS.next(), mix = mixS.next(), colour = colourS.next(), ceiling = ceilS.next();
            for (int i = 0; i < numChannels; ++i)
            {
                float out;
                if (listen) out = wet[i][n];
                else
                {
                    float y = wet[i][n];
                    if (colour > 0.0001f) y = saturate (y, colour, satMode);
                    out = dry[i][n] * (1.0f - mix) + y * mix;
                    if (transformer > 0 && i < 2) out = applyTransformer (i, out);
                    out *= outGain;
                    if (clipOn) out = softClip (out, ceiling);
                }
                if (! std::isfinite (out)) out = 0.0f;
                wet[i][n] = out;
                peak = std::max (peak, std::abs (out));
            }
        }
        return peak;
    }

private:
    Smoother outGainS, mixS, colourS, ceilS;
    SatMode satMode = SatMode::Tube;
    bool clipOn = false, listen = false;
    double fsr = 44100.0;
    int transformer = 0;
    std::array<std::array<Biquad, 2>, 2> tf {};
    std::array<float, 2> dcX {}, dcY {};
};

// Downward expansion: signal below the threshold is pushed further down (soft knee, limited by range).
inline float computeExpansionDb (float levelDb, float thresholdDb, float ratio, float kneeDb, float rangeDb) noexcept
{
    const float below = thresholdDb - levelDb;
    const float K = std::max (kneeDb, 0.0f), slope = std::max (ratio, 1.0f) - 1.0f;
    float gr;
    if (K < 0.01f)                    gr = below > 0.0f ? slope * below : 0.0f;
    else if (2.0f * below < -K)       gr = 0.0f;
    else if (2.0f * std::abs (below) <= K) { const float t = below + K * 0.5f; gr = slope * t * t / (2.0f * K); }
    else                              gr = slope * below;
    return std::min (gr, std::max (rangeDb, 0.0f));
}

// Static curve for any mode (used by the GUI's transfer-curve display).
inline float computeStaticGrDb (DynMode mode, float levelDb, float thresholdDb, float ratio, float kneeDb,
                                float variMu, float rangeDb) noexcept
{
    switch (mode)
    {
        case DynMode::Expander: return computeExpansionDb (levelDb, thresholdDb, ratio, kneeDb, rangeDb);
        case DynMode::Gate:     return levelDb < thresholdDb ? std::max (rangeDb, 0.0f) : 0.0f;
        case DynMode::Compressor:
        case DynMode::DeEsser:
        default:                return computeGainReductionDb (levelDb, thresholdDb, ratio, kneeDb, variMu, rangeDb);
    }
}

class Engine
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr float kMaxLookaheadMs = 20.0f;

    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate > 0 ? sampleRate : 44100.0;
        maxBlock = std::max (32, maxBlockSize);
        delaySize = (int) std::ceil (kMaxLookaheadMs * 0.001 * sr) + 2;
        for (auto& d : delay) d.assign ((size_t) delaySize, 0.0f);
        for (auto& d : delayDry) d.assign ((size_t) delaySize, 0.0f);
        for (auto& d : dryScratch) d.assign ((size_t) maxBlock, 0.0f);
        reset();
        inGainS.reset (sr, 0.02); makeupS.reset (sr, 0.05);
        finisher.prepare (sr);
        prepared = true;
    }

    void reset()
    {
        for (auto& c : ch) c = ChannelState {};
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        for (auto& d : delayDry) std::fill (d.begin(), d.end(), 0.0f);
        optoEnv = 0.0f; optoFast = 0.0f; optoSlow = 0.0f;
        writePos = 0;
    }

    void setParams (const Params& p) noexcept { params = p; }
    const Params& getParams() const noexcept { return params; }

    int getLatencySamples() const noexcept { return lookaheadSamples (params); }

    int lookaheadSamples (const Params& p) const noexcept
    {
        const float ms = std::min (kMaxLookaheadMs, std::max (0.0f, p.lookaheadMs));
        return std::min (delaySize - 1, (int) std::lround (ms * 0.001 * sr));
    }

    // Saturation amount the finisher should use (morph character colour + drive).
    float colourAmount() const noexcept
    {
        return detail::clamp01 (blendCharacter (params.morphX, params.morphY).colour * 0.5f + params.drive);
    }

    // All-in-one processing at the base rate (no oversampling). Used by tests and as a fallback.
    void process (float* const* channels, int numChannels, int numSamples,
                  const float* const* sidechain = nullptr, int numSidechainChannels = 0) noexcept
    {
        if (! prepared) return;
        numChannels = std::min (numChannels, kMaxChannels);
        finisher.setParams (params, colourAmount());
        for (int pos = 0; pos < numSamples; pos += maxBlock)
        {
            const int n = std::min (maxBlock, numSamples - pos);
            float* io[kMaxChannels] {}; float* dr[kMaxChannels] {}; const float* sc[kMaxChannels] {};
            for (int i = 0; i < numChannels; ++i) { io[i] = channels[i] + pos; dr[i] = dryScratch[(size_t) i].data(); }
            for (int i = 0; i < std::min (numSidechainChannels, kMaxChannels); ++i) sc[i] = sidechain[i] + pos;
            processDynamics (io, dr, numChannels, n, sidechain ? sc : nullptr, numSidechainChannels);
            meterOut.store (finisher.process (io, dr, numChannels, n));
        }
    }

    // Stage 1: dynamics. `io` is replaced with the compressed (wet) signal; `dryOut` receives the
    // dry signal delayed by the same lookahead so the two stay aligned for parallel mixing.
    void processDynamics (float* const* io, float* const* dryOut, int numChannels, int numSamples,
                          const float* const* sidechain = nullptr, int numSidechainChannels = 0) noexcept
    {
        using namespace detail;
        if (! prepared || numSamples <= 0) return;
        numChannels = std::min (numChannels, kMaxChannels);

        const Params p = params;
        Character c = blendCharacter (p.morphX, p.morphY);
        if (p.topology == 1) c.feedback = 0.0f;          // feed-forward ("new" style): tighter, more aggressive
        if (p.topology == 2) c.feedback = 0.85f;         // feedback ("old" style): smoother, self-regulating

        inGainS.setTarget (dbToGain (p.inputDb));
        const bool compMode = p.mode == DynMode::Compressor;
        const float gateEnvRel = msToCoef (20.0f);
        makeupS.setTarget (p.autoGain && compMode ? autoMakeupDb (p) : 0.0f);

        // Sidechain EQ + de-esser detector filters (same coefficients for every channel)
        Biquad lpC, bellC, dsC, spLo, spHi;
        const bool useLp = p.scLpfHz < 19500.0f, useBell = std::abs (p.scEqGainDb) > 0.05f;
        const bool deess = p.mode == DynMode::DeEsser, gate = p.mode == DynMode::Gate, expand = p.mode == DynMode::Expander;
        lpC.set (Biquad::Type::LowPass, sr, p.scLpfHz, 0.7071);
        bellC.setPeak (sr, p.scEqFreqHz, 1.0, p.scEqGainDb);
        dsC.set (Biquad::Type::HighPass, sr, p.deessHz, 0.7071);
        spLo.set (Biquad::Type::LowPass, sr, p.deessHz, 0.7071);
        spHi.set (Biquad::Type::HighPass, sr, p.deessHz, 0.7071);
        // Detector tilt: react less to lows, more to highs (keeps the low end punchy)
        Biquad tiltLoC, tiltHiC;
        const bool useTilt = p.detTilt > 0;
        tiltLoC.setLowShelf (sr, 200.0, 0.7071, p.detTilt == 2 ? -12.0 : -6.0);
        tiltHiC.setHighShelf (sr, 3000.0, 0.7071, p.detTilt == 2 ? 6.0 : 3.0);

        // Optical pre-stage, dual release, auto threshold
        const float optoAtk = msToCoef (10.0f), optoRelFast = msToCoef (60.0f), optoRelSlow = msToCoef (1000.0f);
        const float optoEnvCoef = msToCoef (5.0f);
        const float avgCoef = msToCoef (std::max (5.0f, p.averageMs));
        const float slowRelCoef = msToCoef (std::max (50.0f, p.releaseSlowMs));
        const float autoLvlCoef = msToCoef (1500.0f);
        float blockOptoGr = 0.0f;

        for (auto& st : ch)
        {
            st.tiltLo.copyCoeffs (tiltLoC); st.tiltHi.copyCoeffs (tiltHiC);
            st.scLp.copyCoeffs (lpC); st.scBell.copyCoeffs (bellC);
            st.dsHp[0].copyCoeffs (dsC); st.dsHp[1].copyCoeffs (dsC);
            st.splitLo.copyCoeffs (spLo); st.splitHi.copyCoeffs (spHi);
        }

        const float rmsCoef   = msToCoef (10.0f);
        const float fastAtk   = msToCoef (0.5f),  fastRel = msToCoef (25.0f);
        const float slowAtk   = msToCoef (35.0f), slowRel = msToCoef (250.0f);
        const float phraseAtk = msToCoef (5.0f),  phraseRel = msToCoef (1200.0f);
        const float activeCoef = msToCoef (15.0f);
        const float optoCoef  = msToCoef (1500.0f);
        const float hpfA      = hpfCoef (p.scHpfHz);
        const float knee      = p.kneeDb * c.kneeMul;
        const float atkMs     = std::max (0.02f, p.attackMs * c.atkMul);
        const float baseRelMs = std::max (1.0f, p.releaseMs * c.relMul);
        const float atkCoef   = msToCoef (atkMs);
        const float upRelCoef = msToCoef (baseRelMs);
        const float phrase    = clamp01 (p.phrase);
        const int   la        = lookaheadSamples (p);
        const int   holdSamps = (int) (std::max (0.0f, p.holdMs) * 0.001 * sr);
        const bool  useExtSc  = sidechain != nullptr && numSidechainChannels > 0;
        const bool  ms        = numChannels == 2 && p.stereoMode != StereoMode::Stereo;
        bool active[kMaxChannels] = { true, true };
        if (ms && p.stereoMode == StereoMode::MidOnly)  active[1] = false;
        if (ms && p.stereoMode == StereoMode::SideOnly) active[0] = false;

        float blockInPeak = 0.0f, blockGr = 0.0f;

        for (int n = 0; n < numSamples; ++n)
        {
            const float inGain = inGainS.next(), makeup = dbToGain (makeupS.next());

            // Input (L/R) -> processing domain (L/R or M/S)
            float x[kMaxChannels] {}, sc[kMaxChannels] {};
            for (int i = 0; i < numChannels; ++i)
            {
                x[i] = io[i][n] * inGain;
                blockInPeak = std::max (blockInPeak, std::abs (x[i]));
                if (useExtSc) sc[i] = sidechain[std::min (i, numSidechainChannels - 1)][n] * inGain;
            }
            // Optical pre-stage (stereo-linked, 2:1, two-stage release: 80 % fast, 20 % slow)
            float xDry[kMaxChannels] {};
            for (int i = 0; i < numChannels; ++i) xDry[i] = x[i];
            if (p.optoOn)
            {
                float pk = 0.0f;
                for (int i = 0; i < numChannels; ++i) pk = std::max (pk, std::abs (x[i]));
                optoEnv = pk > optoEnv ? pk + (optoEnv - pk) * optoEnvCoef : pk + (optoEnv - pk) * optoRelFast;
                const float oL = gainToDb (optoEnv + 1.0e-9f);
                const float oT = std::max (0.0f, (oL - p.optoThreshDb) * 0.5f);
                optoFast = oT > optoFast ? oT + (optoFast - oT) * optoAtk : oT + (optoFast - oT) * optoRelFast;
                optoSlow = oT > optoSlow ? oT + (optoSlow - oT) * optoAtk : oT + (optoSlow - oT) * optoRelSlow;
                const float oGr = 0.8f * optoFast + 0.2f * optoSlow;
                blockOptoGr = std::max (blockOptoGr, oGr);
                const float og = dbToGain (-oGr);
                for (int i = 0; i < numChannels; ++i) x[i] *= og;
            }

            if (ms) { encode (x); encode (xDry); if (useExtSc) encode (sc); }

            // Detection
            float levelDb[kMaxChannels] {}, listen[kMaxChannels] {};
            for (int i = 0; i < numChannels; ++i)
            {
                auto& s = ch[(size_t) i];
                const float d = useExtSc ? sc[i] : lerp (x[i], s.prevOut, c.feedback);
                const float h1 = hpfA * (s.hp1y + d - s.hp1x);   s.hp1x = d;  s.hp1y = h1;
                float h2 = hpfA * (s.hp2y + h1 - s.hp2x);  s.hp2x = h1; s.hp2y = h2;
                if (useLp)   h2 = s.scLp.process (h2);
                if (useBell) h2 = s.scBell.process (h2);
                if (useTilt) h2 = s.tiltHi.process (s.tiltLo.process (h2));
                if (deess)   h2 = s.dsHp[1].process (s.dsHp[0].process (h2));   // listen only to the "S" band
                listen[i] = h2;
                s.rmsSq += (1.0f - rmsCoef) * (h2 * h2 - s.rmsSq);
                const float level = lerp (std::abs (h2), std::sqrt (2.0f * s.rmsSq), c.rmsBlend);
                levelDb[i] = gainToDb (level + 1.0e-9f);
            }

            float maxDb = -200.0f;
            for (int i = 0; i < numChannels; ++i) if (active[i]) maxDb = std::max (maxDb, levelDb[i]);

            // Lookahead delay line (processing domain)
            float xd[kMaxChannels] {}, xdDry[kMaxChannels] {};
            const int readPos = (writePos - la + delaySize) % delaySize;
            for (int i = 0; i < numChannels; ++i)
            {
                auto& d = delay[(size_t) i];
                d[(size_t) writePos] = x[i];
                xd[i] = d[(size_t) readPos];
                auto& dd = delayDry[(size_t) i];
                dd[(size_t) writePos] = xDry[i];
                xdDry[i] = dd[(size_t) readPos];
            }
            writePos = (writePos + 1) % delaySize;

            float y[kMaxChannels] {};
            for (int i = 0; i < numChannels; ++i)
            {
                auto& s = ch[(size_t) i];
                if (! active[i]) { y[i] = xd[i]; s.prevOut = x[i]; continue; }

                const float L = lerp (levelDb[i], maxDb, clamp01 (p.link));

                s.fastDb = follow (s.fastDb, L, fastAtk, fastRel);
                s.slowDb = follow (s.slowDb, L, slowAtk, slowRel);
                const float transientness = clamp01 ((s.fastDb - s.slowDb) / 9.0f);

                float target;
                if (gate || expand)
                {
                    // Peak-hold detector: instant rise, 20 ms fall, so waveform zero-crossings don't close it
                    const float lin = dbToGain (L);
                    s.gateEnv = lin > s.gateEnv ? lin : s.gateEnv * gateEnvRel;
                    const float Lg = gainToDb (s.gateEnv + 1.0e-9f);
                    if (gate)
                    {
                        // 4 dB hysteresis: opens above the threshold, closes only 4 dB below it
                        if (Lg > p.thresholdDb) s.gateOpen = true;
                        else if (Lg < p.thresholdDb - 4.0f) s.gateOpen = false;
                        target = s.gateOpen ? 0.0f : std::max (p.rangeDb, 0.0f);
                    }
                    else target = computeExpansionDb (Lg, p.thresholdDb, p.ratio, knee, p.rangeDb);
                }
                else
                {
                    // Auto threshold: follow the input level so the amount of compression stays steady
                    float thr = p.thresholdDb;
                    if (p.autoThresh)
                    {
                        if (L > -60.0f) s.autoLvl += (1.0f - autoLvlCoef) * (L - s.autoLvl);
                        thr = std::min (0.0f, std::max (-60.0f, p.thresholdDb + std::min (24.0f, std::max (-24.0f, s.autoLvl + 18.0f))));
                    }
                    s.effThr = thr;
                    target = computeGainReductionDb (L, thr, p.ratio, knee, compMode ? c.variMu : 0.0f, p.rangeDb);
                    if (compMode) target *= lerp (p.body, p.transient, transientness);
                }
                target = std::min (std::max (target, 0.0f), std::max (p.rangeDb, 0.0f));

                // Phrase-Aware Release: phraseDb remembers how loud the current phrase is
                // (fast attack, slow decay); a drop of more than 12 dB below it is a gap.
                s.phraseDb = follow (s.phraseDb, s.fastDb, phraseAtk, phraseRel);
                const bool inPhrase = s.fastDb > s.phraseDb - 12.0f && s.fastDb > p.thresholdDb - 24.0f;
                s.active += (1.0f - activeCoef) * ((inPhrase ? 1.0f : 0.0f) - s.active);
                const float phraseMul = lerp (1.0f / (1.0f + 3.0f * phrase), 1.0f + 3.0f * phrase, s.active);

                s.optoMem += (1.0f - optoCoef) * (s.gr - s.optoMem);
                const float progMul = 1.0f + c.progRel * std::min (2.0f, s.optoMem / 6.0f);

                if (gate || expand)
                {
                    // Downward modes: ATTACK = how fast it opens, RELEASE = how fast it closes, HOLD = stay open
                    if (target <= s.gr)
                    {
                        s.gr = target + (s.gr - target) * atkCoef;
                        s.hold = holdSamps;
                    }
                    else if (s.hold > 0) --s.hold;
                    else s.gr = target + (s.gr - target) * upRelCoef;
                }
                else if (target >= s.gr)
                {
                    s.gr = target + (s.gr - target) * atkCoef;
                    s.hold = holdSamps;
                }
                else if (s.hold > 0)
                {
                    --s.hold;                                  // Hold: keep the current GR a little longer
                }
                else
                {
                    const float relCoef = msToCoef (baseRelMs * (compMode ? progMul * phraseMul : 1.0f));
                    s.gr = target + (s.gr - target) * relCoef;
                }

                // Dual release: a slow follower of the AVERAGE reduction keeps sustained compression
                // smooth while short peaks still recover with the fast release.
                float grUse = s.gr;
                if (compMode && p.dualRelease)
                {
                    s.tAvg += (1.0f - avgCoef) * (target - s.tAvg);
                    s.grSlow = s.tAvg > s.grSlow ? s.tAvg + (s.grSlow - s.tAvg) * atkCoef
                                                 : s.tAvg + (s.grSlow - s.tAvg) * slowRelCoef;
                    grUse = std::max (s.gr, s.grSlow);
                }

                float upTarget = 0.0f;
                const float upThr = compMode ? s.effThr : p.thresholdDb;
                if (compMode && p.upward > 0.0f && L < upThr)
                {
                    const float floorFade = clamp01 ((L + 70.0f) / 15.0f);
                    upTarget = std::min (12.0f, p.upward * (upThr - L) * 0.5f) * floorFade;
                }
                s.up = upTarget > s.up ? upTarget + (s.up - upTarget) * upRelCoef
                                       : upTarget + (s.up - upTarget) * atkCoef;

                const float g = dbToGain (s.up - grUse);
                s.prevOut = x[i] * g;                          // feedback detector tap (undelayed, pre makeup)
                if (deess && p.deessSplit)
                {
                    // Split-band de-essing: only the highs above the de-ess frequency are turned down
                    const float lo = s.splitLo.process (xd[i]), hi = s.splitHi.process (xd[i]);
                    y[i] = (lo + hi * g) * makeup;
                }
                else y[i] = xd[i] * g * makeup;
                if (p.delta) y[i] = xdDry[i] - y[i] / std::max (makeup, 1.0e-6f);   // what the compressor removes

                if (! std::isfinite (y[i]) || ! std::isfinite (s.gr)) { y[i] = 0.0f; s = ChannelState {}; }
                blockGr = std::max (blockGr, grUse - s.up);
            }

            if (p.delta) for (int i = 0; i < numChannels; ++i) if (! active[i]) y[i] = xdDry[i] - xd[i];
            if (p.scListen) { for (int i = 0; i < numChannels; ++i) { y[i] = listen[i]; xdDry[i] = listen[i]; } }
            if (ms) { decode (y); decode (xdDry); }

            for (int i = 0; i < numChannels; ++i)
            {
                io[i][n] = y[i];
                dryOut[i][n] = xdDry[i];
            }
        }

        meterIn.store (blockInPeak);
        meterGrDb.store (blockGr);
        meterOptoGr.store (blockOptoGr);
    }

    float autoMakeupDb (const Params& p) const noexcept
    {
        const float slope = 1.0f - 1.0f / std::max (p.ratio, 1.0f);
        return std::min (24.0f, std::max (0.0f, -p.thresholdDb * slope * 0.5f));
    }

    // Meters (read from the GUI thread)
    std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f }, meterGrDb { 0.0f }, meterOptoGr { 0.0f };

private:
    struct ChannelState
    {
        float rmsSq = 0, hp1x = 0, hp1y = 0, hp2x = 0, hp2y = 0;
        float fastDb = -120, slowDb = -120, phraseDb = -120, active = 1;
        float gr = 0, up = 0, optoMem = 0, prevOut = 0;
        int hold = 0;
        bool gateOpen = false;
        float autoLvl = -18.0f, effThr = -18.0f, tAvg = 0.0f, grSlow = 0.0f;
        Biquad tiltLo, tiltHi;
        float gateEnv = 0.0f;
        Biquad scLp, scBell, dsHp[2];
        LR4 splitLo, splitHi;
    };

    static void encode (float* v) noexcept { const float m = 0.5f * (v[0] + v[1]), s = 0.5f * (v[0] - v[1]); v[0] = m; v[1] = s; }
    static void decode (float* v) noexcept { const float l = v[0] + v[1], r = v[0] - v[1]; v[0] = l; v[1] = r; }

    float msToCoef (float ms) const noexcept
    {
        return (float) std::exp (-1.0 / (std::max (ms, 0.001f) * 0.001 * sr));
    }

    float hpfCoef (float hz) const noexcept
    {
        const double rc = 1.0 / (2.0 * 3.14159265358979 * std::max (hz, 1.0f));
        const double dt = 1.0 / sr;
        return (float) (rc / (rc + dt));
    }

    static float follow (float env, float in, float atk, float rel) noexcept
    {
        return in > env ? in + (env - in) * atk : in + (env - in) * rel;
    }

    double sr = 44100.0;
    bool prepared = false;
    int maxBlock = 512, delaySize = 1, writePos = 0;
    Params params;
    std::array<ChannelState, kMaxChannels> ch {};
    std::array<std::vector<float>, kMaxChannels> delay, delayDry, dryScratch;
    float optoEnv = 0.0f, optoFast = 0.0f, optoSlow = 0.0f;
    Smoother inGainS, makeupS;
    Finisher finisher;
};

} // namespace compman
