// Ducker.h - CompMan's Ghost Duck + Groove Lock module. Plain C++17, no JUCE dependency.
//
// Ghost Duck:  ducks only a chosen frequency band (Linkwitz-Riley 4th-order 3-band split, which
//              sums back to a flat response), so a kick can carve space in an 808 without
//              touching the rest of the sound.
// Groove Lock: the duck envelope can come from the host tempo instead of a sidechain. Because the
//              beat position is known in advance, the duck starts ramping BEFORE the beat and is
//              fully down exactly on it - with zero added latency.
// Sources:     external sidechain audio, host tempo, or MIDI notes.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace compman
{

enum class DuckSource : int { Sidechain = 0, Tempo = 1, Midi = 2 };

struct DuckParams
{
    bool  on          = false;
    DuckSource source = DuckSource::Sidechain;
    float depthDb     = 12.0f;     // 0 .. 48
    float thresholdDb = -30.0f;    // sidechain trigger level
    float attackMs    = 2.0f;      // Tempo mode: how long BEFORE the beat the duck starts
    float releaseMs   = 150.0f;    // recovery time
    float lowHz       = 20.0f;     // band low edge  (<= 20 Hz: no low split)
    float highHz      = 20000.0f;  // band high edge (>= 20 kHz: no high split)
    float curve       = 0.5f;      // 0 = linear recovery, 1 = snappy
    double divisionBeats = 1.0;    // Groove Lock rate in quarter-note beats (1 = 1/4)
};

struct Transport
{
    bool   valid   = false;   // host provided tempo info
    bool   playing = false;
    double bpm     = 120.0;
    double ppq     = 0.0;     // position in quarter notes at block start
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }

    enum class Type { LowPass, HighPass, BandPass };
    void set (Type t, double sr, double hz, double q) noexcept
    {
        hz = std::min (std::max (hz, 5.0), sr * 0.49);
        const double w0 = 2.0 * 3.14159265358979 * hz / sr, c = std::cos (w0), s = std::sin (w0);
        const double alpha = s / (2.0 * q), a0 = 1.0 + alpha;
        double B0, B1, B2;
        switch (t)
        {
            case Type::LowPass:  B0 = (1 - c) * 0.5; B1 = 1 - c;    B2 = B0; break;
            case Type::HighPass: B0 = (1 + c) * 0.5; B1 = -(1 + c); B2 = B0; break;
            case Type::BandPass: B0 = alpha;         B1 = 0;        B2 = -alpha; break;
            default:             B0 = 1; B1 = 0; B2 = 0; break;
        }
        b0 = (float) (B0 / a0); b1 = (float) (B1 / a0); b2 = (float) (B2 / a0);
        a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - alpha) / a0);
    }
    void copyCoeffs (const Biquad& o) noexcept { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }

    // RBJ peaking (bell) EQ
    void setPeak (double sr, double hz, double q, double gainDb) noexcept
    {
        hz = std::min (std::max (hz, 5.0), sr * 0.49);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * 3.14159265358979 * hz / sr, c = std::cos (w0), s = std::sin (w0);
        const double alpha = s / (2.0 * q), a0 = 1.0 + alpha / A;
        b0 = (float) ((1.0 + alpha * A) / a0); b1 = (float) (-2.0 * c / a0); b2 = (float) ((1.0 - alpha * A) / a0);
        a1 = (float) (-2.0 * c / a0);          a2 = (float) ((1.0 - alpha / A) / a0);
    }

    // RBJ shelving EQs (shelf slope ~ Q 0.707)
    void setLowShelf (double sr, double hz, double q, double gainDb) noexcept  { setShelf (sr, hz, q, gainDb, false); }
    void setHighShelf (double sr, double hz, double q, double gainDb) noexcept { setShelf (sr, hz, q, gainDb, true); }
    void setShelf (double sr, double hz, double q, double gainDb, bool high) noexcept
    {
        hz = std::min (std::max (hz, 5.0), sr * 0.49);
        const double A = std::pow (10.0, gainDb / 40.0), sq = std::sqrt (A);
        const double w0 = 2.0 * 3.14159265358979 * hz / sr, c = std::cos (w0), s = std::sin (w0), alpha = s / (2.0 * q);
        double B0, B1, B2, A0, A1, A2;
        if (! high)
        {
            B0 = A * ((A + 1) - (A - 1) * c + 2 * sq * alpha); B1 = 2 * A * ((A - 1) - (A + 1) * c); B2 = A * ((A + 1) - (A - 1) * c - 2 * sq * alpha);
            A0 = (A + 1) + (A - 1) * c + 2 * sq * alpha;       A1 = -2 * ((A - 1) + (A + 1) * c);    A2 = (A + 1) + (A - 1) * c - 2 * sq * alpha;
        }
        else
        {
            B0 = A * ((A + 1) + (A - 1) * c + 2 * sq * alpha); B1 = -2 * A * ((A - 1) + (A + 1) * c); B2 = A * ((A + 1) + (A - 1) * c - 2 * sq * alpha);
            A0 = (A + 1) - (A - 1) * c + 2 * sq * alpha;       A1 = 2 * ((A - 1) - (A + 1) * c);     A2 = (A + 1) - (A - 1) * c - 2 * sq * alpha;
        }
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0); a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }

    // magnitude response in dB at a frequency (for drawing)
    float magnitudeDb (double sr, double hz) const noexcept
    {
        const double w = 2.0 * 3.14159265358979 * hz / sr;
        const double cr = std::cos (w), ci = -std::sin (w), c2r = std::cos (2 * w), c2i = -std::sin (2 * w);
        const double nr = b0 + b1 * cr + b2 * c2r, ni = b1 * ci + b2 * c2i;
        const double dr = 1.0 + a1 * cr + a2 * c2r, di = a1 * ci + a2 * c2i;
        return (float) (10.0 * std::log10 ((nr * nr + ni * ni) / std::max (1.0e-20, dr * dr + di * di)));
    }
};

// Linkwitz-Riley 4th order = two identical 2nd-order Butterworth sections.
struct LR4
{
    Biquad s[2];
    float process (float x) noexcept { return s[1].process (s[0].process (x)); }
    void reset() noexcept { s[0].reset(); s[1].reset(); }
    void copyCoeffs (const Biquad& c) noexcept { s[0].copyCoeffs (c); s[1].copyCoeffs (c); }
};

class Ducker
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kMaxTriggers = 128;
    static constexpr int kLearnBands = 10;

    void prepare (double sampleRate)
    {
        sr = sampleRate > 0 ? sampleRate : 44100.0;
        reset();
        curLow = params.lowHz; curHigh = params.highHz;
        updateCoeffs (true);
        for (int b = 0; b < kLearnBands; ++b)
            learnFilters[(size_t) b].set (Biquad::Type::BandPass, sr, learnCentre (b), 1.4);
    }

    void reset()
    {
        for (auto& path : split) for (auto& c : path) c = Split {};
        for (auto& f : scBand) f.reset();
        duckDb = 0.0f; scEnvDb = -120.0f; midiTime = 1.0e9; midiVel = 1.0f;
    }

    void setParams (const DuckParams& p) noexcept { params = p; }
    const DuckParams& getParams() const noexcept { return params; }

    // Call once per host block, before process().
    void beginBlock (const Transport& t, int numSamples) noexcept
    {
        const double bpm = (t.valid && t.bpm > 1.0) ? t.bpm : 120.0;
        beatsPerSample = bpm / 60.0 / sr;
        ppqStart = (t.valid && t.playing) ? t.ppq : freePpq;
        freePpq = ppqStart + numSamples * beatsPerSample;
        numTriggers = 0; nextTrigger = 0;
        tempoValid = t.valid;
        updateCoeffs (false);
    }

    // MIDI note-on at a sample offset within the current host block (call in time order).
    void addTrigger (int sampleOffset, float velocity) noexcept
    {
        if (numTriggers < kMaxTriggers) triggers[(size_t) numTriggers++] = { sampleOffset, velocity };
    }

    // Start analysing which band to duck (uses the sidechain if present, else the dry signal).
    void startLearn (double seconds) noexcept
    {
        for (auto& e : learnEnergy) e = 0.0;
        for (auto& f : learnFilters) f.reset();
        learnRemaining = (long) (seconds * sr);
        learnTotal = 0.0;
        learnReady.store (false);
        learning.store (true);
    }

    // wet/dry are modified in place. offset = position of this chunk inside the host block.
    void process (float* const* wet, float* const* dry, int numChannels, int numSamples, int offset,
                  const float* const* sidechain, int numSidechainChannels) noexcept
    {
        using std::abs;
        numChannels = std::min (numChannels, kMaxChannels);
        const bool haveSc = sidechain != nullptr && numSidechainChannels > 0;

        if (learning.load (std::memory_order_relaxed))
            runLearn (haveSc ? sidechain : dry, haveSc ? numSidechainChannels : numChannels, numSamples);

        if (! params.on) { meterDuckDb.store (0.0f); return; }

        const DuckParams p = params;
        const float depth = std::max (0.0f, p.depthDb);
        const double divBeats = std::max (1.0 / 64.0, p.divisionBeats);
        const double periodSec = divBeats / (beatsPerSample * sr);
        const float atkSec = (float) std::min ((double) std::max (0.05f, p.attackMs) * 0.001, periodSec * 0.45);
        const float relSec = (float) std::min ((double) std::max (1.0f, p.releaseMs) * 0.001, periodSec * 0.95);
        const float expo = 1.0f + 3.0f * std::min (1.0f, std::max (0.0f, p.curve));
        const float scAtk = coef (0.3f), scRel = coef (25.0f);
        const float duckAtk = coef (std::max (0.05f, p.attackMs)), duckRel = coef (std::max (1.0f, p.releaseMs));
        const float smooth = coef (0.4f);
        float blockMax = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float target = 0.0f;
            const int absIndex = offset + i;

            switch (p.source)
            {
                case DuckSource::Sidechain:
                {
                    if (haveSc)
                    {
                        float s = 0.0f;
                        for (int c = 0; c < numSidechainChannels && c < 2; ++c) s += sidechain[c][i];
                        s /= (float) std::min (numSidechainChannels, 2);
                        if (useLow)  s = scBand[0].process (s);   // listen only inside the duck band
                        if (useHigh) s = scBand[1].process (s);
                        const float lvl = 20.0f * std::log10 (abs (s) + 1.0e-9f);
                        scEnvDb = lvl > scEnvDb ? lvl + (scEnvDb - lvl) * scAtk : lvl + (scEnvDb - lvl) * scRel;
                        target = depth * std::min (1.0f, std::max (0.0f, (scEnvDb - p.thresholdDb) / 6.0f));
                    }
                    duckDb = target > duckDb ? target + (duckDb - target) * duckAtk
                                             : target + (duckDb - target) * duckRel;
                    break;
                }
                case DuckSource::Tempo:
                {
                    // Groove Lock: predictive envelope from the beat grid.
                    const double pos = ppqStart + absIndex * beatsPerSample;
                    double phase = std::fmod (pos, divBeats) / divBeats;
                    if (phase < 0) phase += 1.0;
                    const float since = (float) (phase * periodSec);
                    const float toNext = (float) ((1.0 - phase) * periodSec);
                    float pre = toNext < atkSec ? depth * (1.0f - toNext / atkSec) : 0.0f;             // ramp in before the beat
                    float post = since < relSec ? depth * std::pow (1.0f - since / relSec, expo) : 0.0f; // recover after it
                    target = std::max (pre, post);
                    duckDb = target + (duckDb - target) * smooth;
                    lastPhase = (float) phase;
                    break;
                }
                case DuckSource::Midi:
                {
                    while (nextTrigger < numTriggers && triggers[(size_t) nextTrigger].offset <= absIndex)
                    {
                        midiTime = 0.0;
                        midiVel = std::min (1.0f, std::max (0.0f, triggers[(size_t) nextTrigger].velocity));
                        ++nextTrigger;
                    }
                    const float t = (float) midiTime;
                    if (t < atkSec)               target = depth * midiVel * (t / atkSec);
                    else if (t < atkSec + relSec) target = depth * midiVel * std::pow (1.0f - (t - atkSec) / relSec, expo);
                    midiTime += 1.0 / sr;
                    duckDb = target + (duckDb - target) * smooth;
                    break;
                }
            }

            const float g = std::pow (10.0f, -duckDb * 0.05f);
            blockMax = std::max (blockMax, duckDb);

            for (int c = 0; c < numChannels; ++c)
            {
                wet[c][i] = applyBand (split[0][(size_t) c], wet[c][i], g);
                dry[c][i] = applyBand (split[1][(size_t) c], dry[c][i], g);
            }
        }

        meterDuckDb.store (blockMax);
        meterPhase.store (lastPhase);
    }

    // GUI read-outs
    std::atomic<float> meterDuckDb { 0.0f }, meterPhase { 0.0f };
    std::atomic<bool>  learning { false }, learnReady { false };
    std::atomic<float> learnedLowHz { 30.0f }, learnedHighHz { 150.0f };

    bool isFullBand() const noexcept { return ! useLow && ! useHigh; }

private:
    struct Split
    {
        LR4 lowLP, lowHP, highLP, highHP, apLP, apHP;
    };
    struct Trigger { int offset; float velocity; };

    float applyBand (Split& s, float x, float g) noexcept
    {
        if (! useLow && ! useHigh) return x * g;
        if (! useLow)
        {
            const float mid = s.highLP.process (x), hi = s.highHP.process (x);
            return g * mid + hi;
        }
        if (! useHigh)
        {
            const float lo = s.lowLP.process (x), mid = s.lowHP.process (x);
            return lo + g * mid;
        }
        const float lo = s.lowLP.process (x), rest = s.lowHP.process (x);
        const float mid = s.highLP.process (rest), hi = s.highHP.process (rest);
        const float loAligned = s.apLP.process (lo) + s.apHP.process (lo);   // all-pass so the low band stays in phase
        return loAligned + g * mid + hi;
    }

    void updateCoeffs (bool force) noexcept
    {
        float lo = std::min (std::max (params.lowHz, 20.0f), 20000.0f);
        float hi = std::min (std::max (params.highHz, 20.0f), 20000.0f);
        if (hi < lo * 1.25f) hi = std::min (20000.0f, lo * 1.25f);

        // glide toward the new edges (per block) to avoid zipper noise
        curLow  = force ? lo : curLow  * std::pow (lo / curLow, 0.35f);
        curHigh = force ? hi : curHigh * std::pow (hi / curHigh, 0.35f);

        useLow  = curLow > 20.5f;
        useHigh = curHigh < 19999.0f && curHigh < (float) sr * 0.45f;

        Biquad lp, hp, hlp, hhp;
        constexpr double q = 0.70710678;
        lp.set  (Biquad::Type::LowPass,  sr, curLow, q);
        hp.set  (Biquad::Type::HighPass, sr, curLow, q);
        hlp.set (Biquad::Type::LowPass,  sr, curHigh, q);
        hhp.set (Biquad::Type::HighPass, sr, curHigh, q);
        for (auto& path : split)
            for (auto& s : path)
            {
                s.lowLP.copyCoeffs (lp);   s.lowHP.copyCoeffs (hp);
                s.highLP.copyCoeffs (hlp); s.highHP.copyCoeffs (hhp);
                s.apLP.copyCoeffs (hlp);   s.apHP.copyCoeffs (hhp);
            }
        scBand[0].copyCoeffs (hp);    // sidechain: high-pass at the low edge
        scBand[1].copyCoeffs (hlp);   //            low-pass at the high edge
    }

    static double learnCentre (int b) { return 31.25 * std::pow (2.0, b); }

    void runLearn (const float* const* src, int nsrc, int n) noexcept
    {
        if (src == nullptr || nsrc <= 0) return;
        for (int i = 0; i < n; ++i)
        {
            float s = 0.0f;
            for (int c = 0; c < std::min (nsrc, 2); ++c) s += src[c][i];
            for (int b = 0; b < kLearnBands; ++b)
            {
                const float y = learnFilters[(size_t) b].process (s);
                learnEnergy[(size_t) b] += (double) y * y;
            }
            learnTotal += (double) s * s;
        }
        learnRemaining -= n;
        if (learnRemaining <= 0)
        {
            int best = 0;
            for (int b = 1; b < kLearnBands; ++b)
                if (learnEnergy[(size_t) b] > learnEnergy[(size_t) best]) best = b;
            const double fc = learnCentre (best);
            learnedLowHz.store ((float) std::max (20.0, fc / 1.7));
            learnedHighHz.store ((float) std::min (20000.0, fc * 1.7));
            learning.store (false);
            learnReady.store (learnTotal > 1.0e-6);   // nothing heard -> no result
        }
    }

    float coef (float ms) const noexcept { return (float) std::exp (-1.0 / (std::max (ms, 0.001f) * 0.001 * sr)); }

    double sr = 44100.0;
    DuckParams params;
    std::array<std::array<Split, kMaxChannels>, 2> split {};   // [0] wet, [1] dry
    std::array<Biquad, 2> scBand {};
    bool useLow = false, useHigh = false;
    float curLow = 20.0f, curHigh = 20000.0f;

    float duckDb = 0.0f, scEnvDb = -120.0f, lastPhase = 0.0f;
    double ppqStart = 0.0, freePpq = 0.0, beatsPerSample = 120.0 / 60.0 / 44100.0;
    bool tempoValid = false;

    std::array<Trigger, kMaxTriggers> triggers {};
    int numTriggers = 0, nextTrigger = 0;
    double midiTime = 1.0e9; float midiVel = 1.0f;

    std::array<Biquad, kLearnBands> learnFilters {};
    std::array<double, kLearnBands> learnEnergy {};
    double learnTotal = 0.0;
    long learnRemaining = 0;
};

} // namespace compman
