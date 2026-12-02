// RefMatch.h - CompMan Reference Match. Plain C++17, no JUCE dependency.
//
// 1. analyse() measures a "dynamics fingerprint" of any audio:
//      crest  - how far peaks stick out above the average level (dB)
//      range  - how much the loudness moves between quiet and loud passages (dB, LRA-style)
//      punch  - how hard transients jump above the body of the sound (dB)
// 2. match() runs the real CompMan engine on a recording of YOUR track with many candidate
//    settings and keeps the ones whose output fingerprint lands closest to the reference.
#pragma once

#include "CompManEngine.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

namespace compman
{

struct Fingerprint
{
    float crestDb = 0.0f, rangeDb = 0.0f, punchDb = 0.0f, rmsDb = -100.0f;
    bool valid = false;
};

namespace refdetail
{
    inline float toDb (double power) { return 10.0f * (float) std::log10 (std::max (power, 1.0e-12)); }

    inline float percentile (std::vector<float> v, float p)
    {
        if (v.empty()) return 0.0f;
        const size_t k = (size_t) std::min<double> ((double) v.size() - 1, std::max (0.0, p * (double) (v.size() - 1)));
        std::nth_element (v.begin(), v.begin() + (long) k, v.end());
        return v[k];
    }
}

inline Fingerprint analyse (const float* x, int n, double sr)
{
    using namespace refdetail;
    Fingerprint fp;
    if (x == nullptr || n < (int) (sr * 1.0)) return fp;

    // --- short-term loudness windows (400 ms, 100 ms hop) for gating + RMS
    const int win = (int) (0.4 * sr), hop = (int) (0.1 * sr);
    std::vector<float> stDb; std::vector<int> stStart;
    for (int s = 0; s + win <= n; s += hop)
    {
        double e = 0; for (int i = s; i < s + win; ++i) e += (double) x[i] * x[i];
        stDb.push_back (toDb (e / win)); stStart.push_back (s);
    }
    if (stDb.empty()) return fp;
    const float loudest = *std::max_element (stDb.begin(), stDb.end());
    const float gate = std::max (-50.0f, loudest - 30.0f);

    std::vector<char> active ((size_t) n, 0);
    double energy = 0; long count = 0;
    for (size_t w = 0; w < stDb.size(); ++w)
        if (stDb[w] > gate)
            for (int i = stStart[w]; i < stStart[w] + hop && i < n; ++i) active[(size_t) i] = 1;
    for (int i = 0; i < n; ++i) if (active[(size_t) i]) { energy += (double) x[i] * x[i]; ++count; }
    if (count < (long) (sr * 0.5)) return fp;
    fp.rmsDb = toDb (energy / (double) count);

    // --- crest: 99.5th percentile of 10 ms block peaks vs. RMS
    const int pb = std::max (1, (int) (0.01 * sr));
    std::vector<float> peaks;
    for (int s = 0; s + pb <= n; s += pb)
    {
        if (! active[(size_t) s]) continue;
        float m = 0; for (int i = s; i < s + pb; ++i) m = std::max (m, std::abs (x[i]));
        peaks.push_back (20.0f * std::log10 (std::max (m, 1.0e-9f)));
    }
    fp.crestDb = percentile (peaks, 0.995f) - fp.rmsDb;

    // --- range: spread of 1 s loudness (95th - 10th percentile of gated windows)
    std::vector<float> lt;
    const int lw = (int) sr, lh = (int) (0.25 * sr);
    for (int s = 0; s + lw <= n; s += lh)
    {
        double e = 0; for (int i = s; i < s + lw; ++i) e += (double) x[i] * x[i];
        const float d = toDb (e / lw);
        if (d > gate) lt.push_back (d);
    }
    fp.rangeDb = lt.size() >= 3 ? percentile (lt, 0.95f) - percentile (lt, 0.10f) : 0.0f;

    // --- punch: fast vs. slow envelope difference (98th percentile, sampled every 1 ms)
    const auto co = [sr] (double ms) { return (float) std::exp (-1.0 / (ms * 0.001 * sr)); };
    const float fa = co (0.5), fr = co (20.0), sa = co (30.0), sr2 = co (250.0);
    float fast = 0, slow = 0;
    std::vector<float> diffs;
    const int step = std::max (1, (int) (0.001 * sr));
    for (int i = 0; i < n; ++i)
    {
        const float a = std::abs (x[i]);
        fast = a > fast ? a + (fast - a) * fa : a + (fast - a) * fr;
        slow = a > slow ? a + (slow - a) * sa : a + (slow - a) * sr2;
        if (i % step == 0 && active[(size_t) i])
            diffs.push_back (20.0f * std::log10 ((fast + 1.0e-6f) / (slow + 1.0e-6f)));
    }
    fp.punchDb = percentile (diffs, 0.98f);   // transients are a small slice of time
    fp.valid = true;
    return fp;
}

// How far apart two fingerprints are (lower = closer). Crest and punch matter most.
inline float fingerprintDistance (const Fingerprint& a, const Fingerprint& target)
{
    const float c = a.crestDb - target.crestDb, p = a.punchDb - target.punchDb, r = a.rangeDb - target.rangeDb;
    return c * c + p * p + 0.5f * r * r;
}

struct MatchResult
{
    bool ok = false;
    Params params;                 // suggested settings
    Fingerprint before, after;     // your track unprocessed / with the suggested settings
    float errorBefore = 0, errorAfter = 0;
};

// Search compressor settings that move `mono` toward `target`.
// `progress` gets 0..1 and can return false to cancel.
inline MatchResult match (const std::vector<float>& mono, double sr, const Fingerprint& target, Params base,
                          const std::function<bool (float)>& progress = {})
{
    MatchResult res;
    if (! target.valid || mono.size() < (size_t) (sr * 2)) return res;

    base.mix = 1.0f; base.autoGain = true; base.scListen = false; base.clipOn = false;
    base.stereoMode = StereoMode::Stereo; base.upward = 0.0f; base.mode = DynMode::Compressor; base.outputDb = 0.0f; base.inputDb = 0.0f;

    std::vector<float> work (mono.size());
    Engine engine;
    auto evaluate = [&] (const Params& p, Fingerprint* out = nullptr)
    {
        std::copy (mono.begin(), mono.end(), work.begin());
        engine.prepare (sr, 4096);
        engine.setParams (p);
        float* ch[1] = { work.data() };
        engine.process (ch, 1, (int) work.size());
        const auto fp = analyse (work.data(), (int) work.size(), sr);
        if (out) *out = fp;
        return fp.valid ? fingerprintDistance (fp, target) : 1.0e9f;
    };

    res.before = analyse (mono.data(), (int) mono.size(), sr);
    if (! res.before.valid) return res;
    res.errorBefore = fingerprintDistance (res.before, target);

    Params best = base; best.ratio = 1.0f; best.thresholdDb = 0.0f;      // "do nothing" is a valid answer
    float bestErr = res.errorBefore;
    int done = 0; const int total = 15 * 6 + 25 + 12 + 16 + 13;
    auto tick = [&] { return ! progress || progress ((float) ++done / (float) total); };
    auto tryParams = [&] (const Params& p)
    {
        const float e = evaluate (p);
        if (e < bestErr) { bestErr = e; best = p; }
        return tick();
    };

    // Stage 1: threshold x ratio (with the user's current timing/character)
    for (float thr = -45.0f; thr <= -3.0f; thr += 3.0f)
        for (float ratio : { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f })
        {
            Params p = base; p.thresholdDb = thr; p.ratio = ratio;
            if (! tryParams (p)) return res;
        }

    // Stage 2: attack x release around the best level settings
    {
        const Params anchor = best;
        for (float atk : { 0.5f, 2.0f, 6.0f, 15.0f, 40.0f })
            for (float rel : { 40.0f, 100.0f, 200.0f, 400.0f, 800.0f })
            {
                Params p = anchor; p.attackMs = atk; p.releaseMs = rel;
                if (anchor.ratio <= 1.0f) { p.ratio = 2.0f; p.thresholdDb = -18.0f; }
                if (! tryParams (p)) return res;
            }
    }

    // Stage 3: transient / body split
    {
        const Params anchor = best;
        for (float tr : { 0.2f, 0.5f, 1.0f, 1.5f })
            for (float bd : { 0.6f, 1.0f, 1.4f })
            {
                Params p = anchor; p.transient = tr; p.body = bd;
                if (! tryParams (p)) return res;
            }
    }

    // Stage 4: fine-tune threshold and ratio
    {
        const Params anchor = best;
        for (float dt : { -2.0f, -1.0f, 1.0f, 2.0f })
            for (float rm : { 0.8f, 0.9f, 1.12f, 1.25f })
            {
                Params p = anchor;
                p.thresholdDb = std::min (0.0f, std::max (-60.0f, anchor.thresholdDb + dt));
                p.ratio = std::min (20.0f, std::max (1.0f, anchor.ratio * rm));
                if (! tryParams (p)) return res;
            }
    }

    // Stage 5: density from saturation and the output clipper (dense, mastered references)
    {
        const Params anchor = best;
        for (float drive : { 0.0f, 0.3f, 0.6f })
            for (float ceil : { -1.0f, -3.0f, -6.0f, -9.0f })
            {
                Params p = anchor; p.drive = drive; p.clipOn = true; p.clipCeilingDb = ceil;
                if (! tryParams (p)) return res;
            }
        Params p = anchor; p.drive = 0.4f; p.clipOn = false;
        if (! tryParams (p)) return res;
    }

    res.params = best;
    res.errorAfter = evaluate (best, &res.after);
    if (best.ratio <= 1.0f) { res.after = res.before; res.errorAfter = res.errorBefore; }
    res.ok = true;
    return res;
}

} // namespace compman
