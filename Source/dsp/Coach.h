// Coach.h - CompMan "Comp Coach": plain-English feedback with one-click fixes. Plain C++17, no JUCE.
//
// The GUI collects a CoachInput (what the compressor is doing right now + current settings) about
// once a second; coach() returns up to 4 tips, most important first. A tip can carry a fix:
// a list of (parameter ID, new value) pairs the GUI applies as one undoable step.
#pragma once

#include "CompManEngine.h"
#include "Ducker.h"
#include "RefMatch.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace compman
{

struct CoachInput
{
    Params params;
    DuckParams duck;
    bool  signalPresent = false;
    float inputPeakDb = -100.0f;      // recent average of input peaks (dBFS)
    float inputRmsDb = -100.0f, outputRmsDb = -100.0f;
    float grAvg = 0.0f, grMax = 0.0f, grMin = 0.0f;   // dB of gain reduction over the last few seconds
    Fingerprint in, out;              // live fingerprints of your input / output
    float truePeakDb = -100.0f;
    float lufsShort = -100.0f, lufsIntegrated = -100.0f, integratedSeconds = 0.0f, targetLufs = -14.0f;
    double bpm = 120.0; bool tempoKnown = false;
    bool sidechainConnected = false;
    int oversamplingIndex = 0;
};

struct CoachTip
{
    enum class Level { Good = 0, Info = 1, Warn = 2 };
    Level level = Level::Info;
    int priority = 0;                 // higher = more important within a level
    std::string title, text, fixLabel;
    std::vector<std::pair<std::string, float>> fix;
};

namespace coachdetail
{
    inline std::string fmt (const char* f, double a = 0, double b = 0, double c = 0)
    {
        char buf[256];
        std::snprintf (buf, sizeof buf, f, a, b, c);
        return buf;
    }
}

inline std::vector<CoachTip> coach (const CoachInput& c)
{
    using coachdetail::fmt;
    using L = CoachTip::Level;
    std::vector<CoachTip> tips;
    const Params& p = c.params;
    const bool comp = p.mode == DynMode::Compressor;

    if (! c.signalPresent)
    {
        tips.push_back ({ L::Info, 0, "Waiting for audio", "Play your track and I'll tell you what the compressor is doing.", "", {} });
        return tips;
    }

    // 1. Clipping the output
    if (c.truePeakDb > -0.1f && ! p.clipOn)
        tips.push_back ({ L::Warn, 100, "Output is clipping",
                          fmt ("True peak hit %+.1f dBTP. Turn on the clipper at -1 dB so nothing goes over.", c.truePeakDb),
                          "CLIPPER -1 dB", { { "clip", 1.0f }, { "ceiling", -1.0f } } });

    // 2. Ghost Duck waiting for a sidechain
    if (c.duck.on && c.duck.source == DuckSource::Sidechain && ! c.sidechainConnected)
        tips.push_back ({ L::Warn, 90, "Ghost Duck has no sidechain",
                          "Route your kick to CompMan's sidechain input, or switch the duck to Groove Lock (no routing needed).",
                          "USE GROOVE LOCK", { { "duckSource", 1.0f } } });

    // 3. Not compressing at all
    if (comp && p.ratio > 1.05f && c.grMax < 0.5f && ! (c.duck.on && p.thresholdDb >= -0.5f))
    {
        const float thr = std::min (-1.0f, std::max (-60.0f, std::round (c.inputPeakDb - 8.0f)));
        tips.push_back ({ L::Info, 80, "Not compressing",
                          fmt ("The threshold is above your signal, so nothing is happening. Try about %.0f dB.", thr),
                          fmt ("THRESHOLD %.0f dB", thr), { { "threshold", thr } } });
    }

    // 4. Never lets go
    if (comp && c.grMin > 6.0f)
    {
        const float thr = std::min (0.0f, p.thresholdDb + (c.grMin - 2.0f));
        tips.push_back ({ L::Warn, 75, "It never lets go",
                          fmt ("There's always at least %.0f dB of reduction, which flattens everything. Raise the threshold to %.0f dB.", c.grMin, thr),
                          fmt ("THRESHOLD %.0f dB", thr), { { "threshold", thr } } });
    }

    // 5. Transients being flattened
    const float punchLoss = (c.in.valid && c.out.valid) ? c.in.punchDb - c.out.punchDb : 0.0f;
    if (comp && punchLoss > 5.0f && p.attackMs < 5.0f)
        tips.push_back ({ L::Warn, 70, "Punch is getting flattened",
                          fmt ("Your hits lost %.0f dB of punch. A slower attack lets the crack through before the compressor grabs.", punchLoss),
                          "ATTACK 12 ms", { { "attack", 12.0f } } });

    // 6. Very heavy compression
    if (comp && c.grAvg > 12.0f && p.mix > 0.8f)
        tips.push_back ({ L::Info, 60, "Very heavy",
                          fmt ("Average reduction is %.0f dB. If it sounds squashed, blend in the dry signal for parallel punch.", c.grAvg),
                          "MIX 60%", { { "mix", 0.6f } } });

    // 7. Release fighting the groove
    if (comp && c.tempoKnown && c.bpm > 40.0)
    {
        const float beatMs = (float) (60000.0 / c.bpm);
        if (p.releaseMs > beatMs && c.grAvg > 2.0f)
        {
            const float rel = std::round (beatMs * 0.5f);
            tips.push_back ({ L::Info, 55, "Release is longer than a beat",
                              fmt ("Release %.0f ms is longer than one beat (%.0f ms at %.0f BPM), so it never recovers between hits.",
                                   p.releaseMs, beatMs, c.bpm),
                              fmt ("RELEASE %.0f ms", rel), { { "release", rel } } });
        }
    }

    // 8. Bass distortion from very fast timing
    if (comp && p.attackMs < 1.0f && p.releaseMs < 30.0f && p.scHpfHz < 40.0f && c.grAvg > 2.0f)
        tips.push_back ({ L::Info, 50, "Fast settings can distort bass",
                          "With a very fast attack AND release the compressor follows each bass wave. A sidechain HPF keeps it clean.",
                          "SC HPF 100 Hz", { { "scHpf", 100.0f } } });

    // 9. Loudness bias when comparing
    if (! p.autoGain && std::abs (c.outputRmsDb - c.inputRmsDb) > 3.0f && c.inputRmsDb > -60.0f)
    {
        const float d = c.outputRmsDb - c.inputRmsDb;
        tips.push_back ({ L::Info, 45, d > 0 ? "Louder always sounds better" : "Quieter always sounds worse",
                          d > 0 ? fmt ("The output is %.1f dB louder than the input, which fools your ears in A/B. Turn on AUTO GAIN for a fair comparison.", d)
                                : fmt ("The output is %.1f dB quieter than the input, so bypass will sound 'better'. Turn on AUTO GAIN for a fair comparison.", -d),
                          "AUTO GAIN ON", { { "autoGain", 1.0f } } });
    }

    // 10. Drive without oversampling
    const float colour = blendCharacter (p.morphX, p.morphY).colour * 0.5f + p.drive;
    if (colour > 0.4f && c.oversamplingIndex == 0)
        tips.push_back ({ L::Info, 40, "Lots of drive, no oversampling",
                          "Heavy saturation can add harsh aliasing in the highs. 2x oversampling cleans it up.",
                          "OVERSAMPLING 2x", { { "oversampling", 1.0f } } });

    // 11. Loudness target
    {
        const bool haveI = c.lufsIntegrated > -70.0f && c.integratedSeconds >= 10.0f;
        const float lufs = haveI ? c.lufsIntegrated : c.lufsShort;
        if (lufs > -70.0f && std::abs (lufs - c.targetLufs) > 1.5f)
        {
            const float diff = c.targetLufs - lufs;
            const float newOut = std::min (24.0f, std::max (-24.0f, p.outputDb + diff));
            tips.push_back ({ L::Info, 30, "Off your loudness target",
                              fmt (haveI ? "Integrated loudness is %.1f LUFS, target %.0f. Adjusting the output by %+.1f dB gets you there."
                                         : "Short-term loudness is %.1f LUFS, target %.0f. Adjusting the output by %+.1f dB gets you there.",
                                   lufs, c.targetLufs, diff),
                              fmt ("OUTPUT %+.1f dB", newOut), { { "output", newOut } } });
        }
    }

    // 12. All good
    const bool anyWarn = std::any_of (tips.begin(), tips.end(), [] (const CoachTip& t) { return t.level == L::Warn; });
    if (comp && ! anyWarn && c.grAvg >= 1.0f && c.grAvg <= 10.0f && punchLoss <= 5.0f)
        tips.push_back ({ L::Good, 10, "Sounding controlled",
                          fmt ("Average %.1f dB of reduction and only %.1f dB of punch lost. This is a healthy setting.",
                               c.grAvg, std::max (0.0f, punchLoss)), "", {} });

    // Mode-specific notes
    if (p.mode == DynMode::DeEsser && c.grMax < 0.5f)
        tips.push_back ({ L::Info, 35, "De-esser isn't catching anything",
                          "Lower the threshold until the meter moves on S and T sounds only. SC LISTEN lets you hear exactly what it reacts to.",
                          "THRESHOLD -35 dB", { { "threshold", -35.0f } } });
    if (p.mode == DynMode::Gate && c.grAvg > 20.0f && c.grMax - c.grMin < 3.0f)
        tips.push_back ({ L::Warn, 85, "The gate stays shut",
                          "The threshold is above your hits, so the gate never opens. Lower it a few dB.",
                          "THRESHOLD -40 dB", { { "threshold", -40.0f } } });

    std::stable_sort (tips.begin(), tips.end(), [] (const CoachTip& a, const CoachTip& b)
    {
        if (a.level != b.level) return (int) a.level > (int) b.level;
        return a.priority > b.priority;
    });
    if (tips.size() > 4) tips.resize (4);
    return tips;
}

} // namespace compman
