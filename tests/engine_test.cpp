// Unit tests for the CompMan engine. Build: g++ -std=c++17 -O2 -I../Source tests/engine_test.cpp
#include "dsp/CompManEngine.h"
#include "dsp/Ducker.h"
#include "dsp/RefMatch.h"
#include "dsp/Loudness.h"
#include "dsp/Coach.h"
#include "dsp/ProStages.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

using namespace compman;

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { std::printf ("FAIL: %s\n", msg); ++failures; } else std::printf ("ok:   %s\n", msg); } while (0)

static float peakDb (const std::vector<float>& v, size_t from)
{
    float m = 0; for (size_t i = from; i < v.size(); ++i) m = std::max (m, std::abs (v[i]));
    return detail::gainToDb (m);
}

static std::vector<float> sine (float db, float hz, int n, double sr)
{
    std::vector<float> v (n); const float a = detail::dbToGain (db);
    for (int i = 0; i < n; ++i) v[i] = a * std::sin (2.0 * 3.14159265358979 * hz * i / sr);
    return v;
}

static void run (Engine& e, std::vector<float>& L, std::vector<float>& R)
{
    const int bs = 256;
    for (size_t pos = 0; pos < L.size(); pos += bs)
    {
        const int n = (int) std::min<size_t> (bs, L.size() - pos);
        float* chans[2] = { L.data() + pos, R.data() + pos };
        e.process (chans, 2, n);
    }
}

int main()
{
    const double sr = 48000.0;
    const int N = (int) sr * 2;

    // 1) Static ratio: -6 dBFS sine, threshold -18, 4:1, hard knee, VCA corner -> about -15 dBFS
    {
        Engine e; e.prepare (sr, 256);
        Params p; p.kneeDb = 0; p.autoGain = false; p.phrase = 0; p.drive = 0; p.attackMs = 5; p.releaseMs = 50;
        e.setParams (p);
        auto L = sine (-6, 1000, N, sr), R = L;
        run (e, L, R);
        const float out = peakDb (L, N / 2);
        std::printf ("      static ratio output: %.2f dBFS (expected about -15)\n", out);
        CHECK (std::abs (out - (-15.0f)) < 1.5f, "4:1 ratio lands near -15 dBFS");
    }

    // 2) Below threshold is untouched (no upward)
    {
        Engine e; e.prepare (sr, 256);
        Params p; p.kneeDb = 0; p.autoGain = false; p.drive = 0; e.setParams (p);
        auto L = sine (-30, 1000, N, sr), R = L;
        run (e, L, R);
        CHECK (std::abs (peakDb (L, N / 2) - (-30.0f)) < 0.2f, "signal below threshold passes unchanged");
    }

    // 3) Upward compression lifts quiet signal
    {
        Engine e; e.prepare (sr, 256);
        Params p; p.autoGain = false; p.drive = 0; p.upward = 1.0f; e.setParams (p);
        auto L = sine (-36, 1000, N, sr), R = L;
        run (e, L, R);
        const float out = peakDb (L, N / 2);
        std::printf ("      upward: -36 dBFS in -> %.2f dBFS out\n", out);
        CHECK (out > -33.0f, "upward compression raises quiet signal");
    }

    // 4) Transient/Body split: transient=0 lets drum hits through more than transient=1
    {
        auto hits = [&] (float transientAmt)
        {
            Engine e; e.prepare (sr, 256);
            Params p; p.autoGain = false; p.drive = 0; p.transient = transientAmt; p.body = 1.0f;
            p.attackMs = 0.5f; p.releaseMs = 80; p.thresholdDb = -24; p.ratio = 8; p.phrase = 0;
            e.setParams (p);
            std::vector<float> L (N, 0.0f);
            for (int h = 0; h < 8; ++h)
                for (int i = 0; i < 2000; ++i)
                    L[h * 12000 + i] = 0.9f * std::exp (-i / 600.0f) * std::sin (2.0 * 3.14159 * 120 * i / sr);
            auto R = L;
            run (e, L, R);
            return peakDb (L, N / 2);
        };
        const float keep = hits (0.0f), squash = hits (1.0f);
        std::printf ("      hit peaks: transient=0 -> %.2f dB, transient=1 -> %.2f dB\n", keep, squash);
        CHECK (keep > squash + 2.0f, "Transient control preserves hits");
    }

    // 5) Phrase-Aware Release: recovers faster in gaps than with phrase off
    {
        auto recovery = [&] (float phrase)
        {
            Engine e; e.prepare (sr, 256);
            Params p; p.autoGain = false; p.drive = 0; p.phrase = phrase; p.releaseMs = 400; p.kneeDb = 0;
            e.setParams (p);
            auto L = sine (-6, 300, N, sr);
            for (int i = N / 2; i < N; ++i) L[i] *= 0.05f;   // phrase ends, quiet tail (-32 dBFS)
            auto R = L;
            run (e, L, R);
            return e.meterGrDb.load();                        // GR left at end
        };
        const float off = recovery (0.0f), on = recovery (1.0f);
        std::printf ("      GR after gap: phrase off %.3f dB, phrase on %.3f dB\n", off, on);
        CHECK (on < off * 0.5f, "Phrase-Aware Release recovers faster in gaps between phrases");
    }

    // 6) Stability at every morph corner, every sat mode, with noise + extreme settings
    {
        bool finite = true;
        std::mt19937 rng (1); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        for (float mx : { 0.0f, 1.0f, 0.5f })
            for (float my : { 0.0f, 1.0f, 0.5f })
                for (int sm = 0; sm < 3; ++sm)
                {
                    Engine e; e.prepare (44100, 512);
                    Params p; p.morphX = mx; p.morphY = my; p.satMode = (SatMode) sm; p.drive = 1.0f;
                    p.ratio = 20; p.thresholdDb = -60; p.attackMs = 0.05f; p.upward = 1; p.inputDb = 24;
                    p.transient = 2; p.body = 2; p.scHpfHz = 500; p.link = 0.3f; p.mix = 0.5f;
                    e.setParams (p);
                    std::vector<float> L (44100), R (44100);
                    for (auto& v : L) v = u (rng);
                    for (auto& v : R) v = u (rng) * 0.1f;
                    run (e, L, R);
                    for (float v : L) finite &= std::isfinite (v) && std::abs (v) < 100.0f;
                    for (float v : R) finite &= std::isfinite (v) && std::abs (v) < 100.0f;
                }
        CHECK (finite, "all morph corners and sat modes stay finite and bounded");
    }

    // 7) Mix = 0 is a clean bypass
    {
        Engine e; e.prepare (sr, 256);
        Params p; p.mix = 0; p.drive = 1; p.ratio = 20; p.thresholdDb = -40; e.setParams (p);
        auto L = sine (-6, 440, N, sr), R = L, ref = L;
        run (e, L, R);
        float err = 0; for (int i = 0; i < N; ++i) err = std::max (err, std::abs (L[i] - ref[i]));
        CHECK (err < 1e-5f, "mix 0% returns the dry signal");
    }


    // 8) Lookahead: the output is delayed by exactly the reported latency, wet and dry alike
    {
        Engine e; e.prepare (sr, 256);
        Params p; p.lookaheadMs = 5.0f; p.mix = 0.5f; p.drive = 0; p.thresholdDb = 0; p.autoGain = false;
        e.setParams (p);
        const int lat = e.getLatencySamples();
        std::vector<float> L (4096, 0.0f), R (4096, 0.0f);
        L[100] = 0.5f; R[100] = 0.5f;
        run (e, L, R);
        int at = -1; for (int i = 0; i < 4096; ++i) if (std::abs (L[i]) > 0.25f) { at = i; break; }
        std::printf ("      lookahead latency %d samples, impulse arrived at %d\n", lat, at);
        CHECK (lat == 240 && at == 100 + lat, "lookahead delays audio by exactly the reported latency");
    }

    // 9) Lookahead catches a sudden hit before it gets through
    {
        auto overshoot = [&] (float laMs)
        {
            Engine e; e.prepare (sr, 256);
            Params p; p.lookaheadMs = laMs; p.attackMs = 1.0f; p.ratio = 20; p.thresholdDb = -20;
            p.kneeDb = 0; p.autoGain = false; p.drive = 0; p.morphX = 0; p.morphY = 0; p.phrase = 0;
            e.setParams (p);
            std::vector<float> L (N, 0.0f);
            for (int i = N / 2; i < N; ++i) L[i] = 0.9f * std::sin (2.0 * 3.14159 * 200 * i / sr);
            auto R = L; run (e, L, R);
            return peakDb (L, 0);
        };
        const float noLa = overshoot (0.0f), withLa = overshoot (5.0f);
        std::printf ("      first-hit peak: no lookahead %.2f dB, 5 ms lookahead %.2f dB\n", noLa, withLa);
        CHECK (withLa < noLa - 3.0f, "lookahead clamps the first hit");
    }

    // 10) Hold keeps gain reduction after the signal drops
    {
        auto grAfter = [&] (float holdMs)
        {
            Engine e; e.prepare (sr, 256);
            Params p; p.holdMs = holdMs; p.releaseMs = 20; p.phrase = 0; p.autoGain = false; p.drive = 0;
            p.kneeDb = 0; p.morphX = 0; p.morphY = 0;
            e.setParams (p);
            const int n = (int) sr;
            std::vector<float> L (n, 0.0f);
            for (int i = 0; i < n / 2; ++i) L[i] = 0.5f * std::sin (2.0 * 3.14159 * 300 * i / sr);
            auto R = L;
            const int stop = n / 2 + (int) (0.1 * sr);    // 100 ms after the signal stops
            float* c[2] = { L.data(), R.data() };
            e.process (c, 2, stop);
            return e.meterGrDb.load();
        };
        const float noHold = grAfter (0.0f), hold = grAfter (300.0f);
        std::printf ("      GR 100 ms after stop: hold 0 -> %.2f dB, hold 300 ms -> %.2f dB\n", noHold, hold);
        CHECK (hold > noHold + 3.0f, "hold keeps gain reduction");
    }

    // 11) Mid-only mode leaves the side signal untouched
    {
        Engine e; e.prepare (sr, 256);
        Params p; p.stereoMode = StereoMode::MidOnly; p.thresholdDb = -40; p.ratio = 10;
        p.autoGain = false; p.drive = 0; p.morphX = 0; p.morphY = 0; e.setParams (p);
        auto mid = sine (-6, 200, N, sr), side = sine (-20, 3000, N, sr);
        std::vector<float> L (N), R (N), S0 (N);
        for (int i = 0; i < N; ++i) { L[i] = mid[i] + side[i]; R[i] = mid[i] - side[i]; S0[i] = side[i]; }
        run (e, L, R);
        float sideErr = 0, midPeak = 0;
        for (int i = N / 2; i < N; ++i)
        {
            sideErr = std::max (sideErr, std::abs (0.5f * (L[i] - R[i]) - S0[i]));
            midPeak = std::max (midPeak, std::abs (0.5f * (L[i] + R[i])));
        }
        std::printf ("      mid peak %.2f dB (was -6), side error %.6f\n", detail::gainToDb (midPeak), sideErr);
        CHECK (sideErr < 1e-4f && detail::gainToDb (midPeak) < -12.0f, "Mid-only compresses mid, keeps side identical");
    }

    // 12) Clipper never exceeds the ceiling
    {
        Engine e; e.prepare (sr, 256);
        Params p; p.clipOn = true; p.clipCeilingDb = -3.0f; p.thresholdDb = 0; p.outputDb = 12; p.autoGain = false;
        e.setParams (p);
        auto L = sine (0, 100, N, sr), R = L;
        run (e, L, R);
        const float pk = peakDb (L, N / 4);
        std::printf ("      clipper output peak %.3f dBFS (ceiling -3)\n", pk);
        CHECK (pk <= -3.0f + 0.01f && pk > -3.5f, "clipper holds the ceiling");
    }

    // 13) Sidechain listen outputs only what the filtered detector hears
    {
        Engine e; e.prepare (sr, 256);
        Params p; p.scListen = true; p.scHpfHz = 500; e.setParams (p);
        auto low = sine (-6, 40, N, sr), L = low, R = low;
        run (e, L, R);
        const float pk = peakDb (L, N / 2);
        std::printf ("      40 Hz through 500 Hz listen filter: %.2f dB\n", pk);
        CHECK (pk < -30.0f, "SC listen plays the high-passed detector signal");
    }

    // ======================= Ghost Duck / Groove Lock =======================
    auto duckRun = [&] (Ducker& d, std::vector<float>& L, std::vector<float>& R, const std::vector<float>* sc,
                        double bpm, bool playing)
    {
        const int bs = 512;
        std::vector<float> dl (bs), dr (bs);
        for (size_t pos = 0; pos < L.size(); pos += bs)
        {
            const int n = (int) std::min<size_t> (bs, L.size() - pos);
            Transport t; t.valid = true; t.playing = playing; t.bpm = bpm; t.ppq = (double) pos * bpm / 60.0 / sr;
            d.beginBlock (t, n);
            std::copy (L.begin() + (long) pos, L.begin() + (long) pos + n, dl.begin());
            std::copy (R.begin() + (long) pos, R.begin() + (long) pos + n, dr.begin());
            float* wet[2] = { L.data() + pos, R.data() + pos };
            float* dry[2] = { dl.data(), dr.data() };
            const float* scp[2] = { sc ? sc->data() + pos : nullptr, sc ? sc->data() + pos : nullptr };
            d.process (wet, dry, 2, n, 0, sc ? scp : nullptr, sc ? 2 : 0);
        }
    };
    auto rmsDb = [] (const std::vector<float>& v, size_t a, size_t b)
    {
        double e = 0; for (size_t i = a; i < b; ++i) e += (double) v[i] * v[i];
        return 10.0f * std::log10 ((float) (e / (double) (b - a)) + 1e-20f);
    };

    // 14) Band split is transparent: duck on, 0 dB depth -> flat at every frequency
    {
        float worst = 0;
        for (float hz : { 40.0f, 100.0f, 300.0f, 1000.0f, 3000.0f, 10000.0f })
        {
            Ducker d; DuckParams dp; dp.on = true; dp.depthDb = 0; dp.lowHz = 60; dp.highHz = 2000;
            d.setParams (dp); d.prepare (sr);
            auto L = sine (-12, hz, N, sr), R = L, ref = L;
            duckRun (d, L, R, nullptr, 120, true);
            worst = std::max (worst, std::abs (rmsDb (L, N / 2, N) - rmsDb (ref, N / 2, N)));
        }
        std::printf ("      3-band split, 0 dB duck: worst level change %.4f dB\n", worst);
        CHECK (worst < 0.05f, "Ghost Duck crossover sums back flat");
    }

    // 15) Ghost Duck only ducks the chosen band
    {
        std::vector<float> sc (N, 0.0f);   // kick: 60 Hz bursts every 0.5 s
        for (int k = 0; k < 4; ++k)
            for (int i = 0; i < 6000; ++i)
                sc[(size_t) (k * 24000 + i)] = 0.8f * std::exp (-i / 2500.0f) * std::sin (2.0 * 3.14159 * 60 * i / sr);
        auto drop = [&] (float hz)
        {
            Ducker d; DuckParams dp; dp.on = true; dp.source = DuckSource::Sidechain; dp.depthDb = 12;
            dp.lowHz = 30; dp.highHz = 150; dp.thresholdDb = -30; dp.attackMs = 1; dp.releaseMs = 120;
            d.setParams (dp); d.prepare (sr);
            auto L = sine (-12, hz, N, sr), R = L, ref = L;
            duckRun (d, L, R, &sc, 120, true);
            const size_t a = 24000 + 300, b = 24000 + 1500;    // just after the 2nd kick
            return rmsDb (ref, a, b) - rmsDb (L, a, b);
        };
        const float low = drop (60.0f), high = drop (3000.0f);
        std::printf ("      during kick: 60 Hz ducked %.2f dB, 3 kHz ducked %.2f dB\n", low, high);
        CHECK (low > 8.0f && high < 0.3f, "Ghost Duck ducks the bass band and leaves the highs alone");
    }

    // 16) Groove Lock: starts ducking BEFORE the beat, fully down on the beat
    {
        Ducker d; DuckParams dp; dp.on = true; dp.source = DuckSource::Tempo; dp.depthDb = 12;
        dp.attackMs = 10; dp.releaseMs = 200; dp.divisionBeats = 1.0;
        d.setParams (dp); d.prepare (sr);
        std::vector<float> L (N, 0.5f), R = L;     // constant signal, full band -> output = gain
        duckRun (d, L, R, nullptr, 120, true);
        auto g = [&] (int i) { return detail::gainToDb (L[(size_t) i] / 0.5f); };
        const int beat = 24000;                    // 2nd beat at 120 bpm, 48 kHz
        std::printf ("      gain 20 ms before beat %.2f dB, 5 ms before %.2f dB, on beat %.2f dB, 100 ms after %.2f dB\n",
                     g (beat - 960), g (beat - 240), g (beat), g (beat + 4800));
        CHECK (g (beat - 960) > -0.1f && g (beat - 240) < -4.0f && g (beat) < -11.0f && g (beat + 4800) > -9.0f,
               "Groove Lock anticipates the beat with zero latency");
    }

    // 17) MIDI trigger ducks right after the note
    {
        Ducker d; DuckParams dp; dp.on = true; dp.source = DuckSource::Midi; dp.depthDb = 12; dp.attackMs = 1; dp.releaseMs = 100;
        d.setParams (dp); d.prepare (sr);
        std::vector<float> L (4096, 0.5f), R = L, dl = L, dr = L;
        Transport t; d.beginBlock (t, 4096); d.addTrigger (1000, 1.0f);
        float* wet[2] = { L.data(), R.data() }; float* dry[2] = { dl.data(), dr.data() };
        d.process (wet, dry, 2, 4096, 0, nullptr, 0);
        const float before = detail::gainToDb (L[990] / 0.5f), after = detail::gainToDb (L[1000 + 144] / 0.5f);
        std::printf ("      MIDI: before note %.2f dB, 3 ms after note %.2f dB\n", before, after);
        CHECK (before > -0.01f && after < -10.0f, "MIDI note triggers the duck");
    }

    // 18) Learn finds the band where the sidechain lives
    {
        Ducker d; DuckParams dp; d.setParams (dp); d.prepare (sr);
        d.startLearn (0.5);
        auto sc = sine (-12, 125, N, sr), L = sine (-12, 2000, N, sr), R = L;
        duckRun (d, L, R, &sc, 120, true);
        const float lo = d.learnedLowHz.load(), hi = d.learnedHighHz.load();
        std::printf ("      Learn on a 125 Hz sidechain -> band %.0f - %.0f Hz\n", lo, hi);
        CHECK (d.learnReady.load() && lo < 125 && hi > 125 && hi < 400, "Learn picks the sidechain's band");
    }

    // 19) Duck off = untouched
    {
        Ducker d; DuckParams dp; dp.on = false; d.setParams (dp); d.prepare (sr);
        auto L = sine (-6, 440, 8192, sr), R = L, ref = L;
        std::vector<float> dl = L, dr = L;
        Transport t; d.beginBlock (t, 8192);
        float* wet[2] = { L.data(), R.data() }; float* dry[2] = { dl.data(), dr.data() };
        d.process (wet, dry, 2, 8192, 0, nullptr, 0);
        CHECK (L == ref, "Duck off is bit-identical bypass");
    }

    // ======================= Reference Match =======================
    auto drumLoop = [&] (int samples, unsigned seed)
    {
        std::mt19937 rng (seed); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        std::vector<float> v ((size_t) samples, 0.0f);
        const int beat = (int) (sr * 0.5);
        for (int i = 0; i < samples; ++i)
        {
            const int k = i % beat, bar = i % (beat * 4);
            const float sec = (float) i / (float) sr;
            float s = 0.9f * std::exp (-k / 3000.0f) * std::sin (2.0f * 3.14159f * 55.0f * k / (float) sr);        // kick
            if ((bar >= beat && bar < beat + 8000) || (bar >= beat * 3 && bar < beat * 3 + 8000))
                s += 0.6f * std::exp (-(bar % beat) / 1800.0f) * u (rng);                                          // snare
            s += 0.05f * std::exp (-(i % (beat / 2)) / 400.0f) * u (rng);                                          // hats
            s += 0.15f * (0.6f + 0.4f * std::sin (2.0f * 3.14159f * 0.2f * sec)) * std::sin (2.0f * 3.14159f * 110.0f * sec); // bass
            v[(size_t) i] = s * (0.5f + 0.5f * std::abs (std::sin (2.0f * 3.14159f * 0.1f * sec)));               // loudness swells
        }
        return v;
    };

    // 20) Fingerprint sees compression: crest and punch drop after heavy compression
    {
        auto raw = drumLoop ((int) sr * 8, 7);
        auto comp = raw;
        Engine e; e.prepare (sr, 4096);
        Params p; p.thresholdDb = -26; p.ratio = 8; p.attackMs = 0.5f; p.releaseMs = 60; p.morphX = 0; p.morphY = 0; p.drive = 0;
        e.setParams (p); float* c[1] = { comp.data() }; e.process (c, 1, (int) comp.size());
        const auto a = analyse (raw.data(), (int) raw.size(), sr), b = analyse (comp.data(), (int) comp.size(), sr);
        std::printf ("      raw: crest %.1f punch %.1f range %.1f | squashed: crest %.1f punch %.1f range %.1f\n",
                     a.crestDb, a.punchDb, a.rangeDb, b.crestDb, b.punchDb, b.rangeDb);
        CHECK (a.valid && b.valid && b.crestDb < a.crestDb - 1.0f && b.punchDb < a.punchDb - 1.0f && b.rangeDb < a.rangeDb, "fingerprint measures compression (crest, punch and range all drop)");
    }

    // 21) Match moves an uncompressed track toward a compressed reference
    {
        auto refAudio = drumLoop ((int) sr * 8, 11);        // different take of the groove
        Engine e; e.prepare (sr, 4096);
        Params rp; rp.thresholdDb = -24; rp.ratio = 6; rp.attackMs = 3; rp.releaseMs = 90; rp.morphX = 0; rp.morphY = 0; rp.drive = 0;
        e.setParams (rp); float* c[1] = { refAudio.data() }; e.process (c, 1, (int) refAudio.size());
        const auto target = analyse (refAudio.data(), (int) refAudio.size(), sr);

        auto mine = drumLoop ((int) sr * 8, 3);
        Params base; base.morphX = 0; base.morphY = 0; base.drive = 0;
        const auto t0 = std::chrono::steady_clock::now();
        const auto r = match (mine, sr, target, base);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("      target crest %.1f punch %.1f range %.1f\n", target.crestDb, target.punchDb, target.rangeDb);
        std::printf ("      before crest %.1f punch %.1f range %.1f (error %.1f)\n", r.before.crestDb, r.before.punchDb, r.before.rangeDb, r.errorBefore);
        std::printf ("      after  crest %.1f punch %.1f range %.1f (error %.2f) -> thr %.1f ratio %.1f atk %.1f rel %.0f tr %.1f body %.1f  [%.1f s]\n",
                     r.after.crestDb, r.after.punchDb, r.after.rangeDb, r.errorAfter, r.params.thresholdDb, r.params.ratio,
                     r.params.attackMs, r.params.releaseMs, r.params.transient, r.params.body, secs);
        CHECK (r.ok && r.errorAfter < r.errorBefore * 0.15f && std::abs (r.after.crestDb - target.crestDb) < 1.0f,
               "Reference Match lands within 1 dB crest of the reference");
    }

    // 22) Already matching -> leaves it alone (no needless compression)
    {
        auto mine = drumLoop ((int) sr * 6, 5);
        const auto target = analyse (mine.data(), (int) mine.size(), sr);
        const auto r = match (mine, sr, target, Params {});
        std::printf ("      self-match: ratio %.2f, error %.3f\n", r.params.ratio, r.errorAfter);
        CHECK (r.ok && r.errorAfter <= r.errorBefore + 1e-6f, "Reference Match never makes it worse");
    }

    // ======================= Loudness (EBU Tech 3341 / 3342 style cases) =======================
    auto feedLoudness = [&] (LoudnessMeter& m, float dbfs, double seconds, double rate, float phase = 0.0f)
    {
        const int n = (int) (seconds * rate);
        std::vector<float> L ((size_t) n), R ((size_t) n);
        const float a = detail::dbToGain (dbfs);
        for (int i = 0; i < n; ++i) L[(size_t) i] = R[(size_t) i] = a * (float) std::sin (2.0 * 3.14159265358979 * 1000.0 * i / rate + phase);
        for (int pos = 0; pos < n; pos += 512)
        {
            const float* ch[2] = { L.data() + pos, R.data() + pos };
            m.process (ch, 2, std::min (512, n - pos));
        }
    };

    // 23) 1 kHz stereo sine at -23 dBFS reads -23.0 LUFS (M, S, I) at 48 k and 44.1 k
    for (double rate : { 48000.0, 44100.0 })
    {
        LoudnessMeter m; m.prepare (rate);
        feedLoudness (m, -23.0f, 20.0, rate);
        std::printf ("      %.1f kHz: M %.2f  S %.2f  I %.2f LUFS\n", rate / 1000.0, m.momentary.load(), m.shortTerm.load(), m.integrated.load());
        CHECK (std::abs (m.momentary.load() + 23.0f) < 0.1f && std::abs (m.shortTerm.load() + 23.0f) < 0.1f
               && std::abs (m.integrated.load() + 23.0f) < 0.1f, "EBU case: -23 dBFS 1 kHz stereo = -23.0 LUFS");
    }

    // 24) Gating: -36 dB 10 s, -23 dB 60 s, -36 dB 10 s -> integrated -23.0 (quiet parts gated out)
    {
        LoudnessMeter m; m.prepare (48000);
        feedLoudness (m, -36.0f, 10, 48000); feedLoudness (m, -23.0f, 60, 48000); feedLoudness (m, -36.0f, 10, 48000);
        std::printf ("      gated integrated: %.2f LUFS\n", m.integrated.load());
        CHECK (std::abs (m.integrated.load() + 23.0f) < 0.1f, "EBU case: relative gate ignores the quiet sections");
    }

    // 25) Loudness range: 20 s at -20 then 20 s at -30 -> LRA 10 LU
    {
        LoudnessMeter m; m.prepare (48000);
        feedLoudness (m, -20.0f, 20, 48000); feedLoudness (m, -30.0f, 20, 48000);
        std::printf ("      LRA: %.2f LU\n", m.loudnessRange.load());
        CHECK (std::abs (m.loudnessRange.load() - 10.0f) < 1.0f, "EBU 3342 case: LRA = 10 LU");
    }

    // 26) True peak finds inter-sample peaks: fs/4 sine at 45 deg has samples at 0.707 of the real peak
    {
        LoudnessMeter m; m.prepare (48000);
        const int n = 48000; std::vector<float> L ((size_t) n);
        for (int i = 0; i < n; ++i) L[(size_t) i] = 0.5f * (float) std::sin (2.0 * 3.14159265358979 * 12000.0 * i / 48000.0 + 3.14159265358979 / 4.0);
        float samplePeak = 0; for (float v : L) samplePeak = std::max (samplePeak, std::abs (v));
        const float* ch[2] = { L.data(), L.data() };
        m.process (ch, 2, n);
        std::printf ("      sample peak %.2f dBFS, true peak %.2f dBTP (real peak -6.02)\n", detail::gainToDb (samplePeak), m.truePeakDb.load());
        CHECK (std::abs (m.truePeakDb.load() + 6.02f) < 0.6f && m.truePeakDb.load() > detail::gainToDb (samplePeak) + 2.0f,
               "true peak catches the inter-sample peak");
    }

    // ======================= Comp Coach =======================
    auto has = [] (const std::vector<CoachTip>& t, const std::string& title) {
        return std::any_of (t.begin(), t.end(), [&] (const CoachTip& x) { return x.title == title; }); };
    {
        CoachInput ci; ci.signalPresent = true; ci.params.ratio = 4; ci.params.thresholdDb = -6;
        ci.inputPeakDb = -14; ci.grMax = 0.0f;
        auto t = coach (ci);
        CHECK (has (t, "Not compressing") && t[0].fix.size() == 1 && std::abs (t[0].fix[0].second + 22.0f) < 0.5f,
               "Coach: threshold above signal -> suggests a threshold 8 dB under the peaks");
    }
    {
        CoachInput ci; ci.signalPresent = true; ci.truePeakDb = 0.8f; ci.grAvg = 3; ci.grMax = 6;
        auto t = coach (ci);
        CHECK (! t.empty() && t[0].title == "Output is clipping" && t[0].level == CoachTip::Level::Warn, "Coach: clipping is the top warning");
    }
    {
        CoachInput ci; ci.signalPresent = true; ci.grAvg = 8; ci.grMax = 14; ci.params.attackMs = 0.5f;
        ci.in.valid = ci.out.valid = true; ci.in.punchDb = 12; ci.out.punchDb = 4;
        ci.tempoKnown = true; ci.bpm = 140; ci.params.releaseMs = 600;
        auto t = coach (ci);
        CHECK (has (t, "Punch is getting flattened") && has (t, "Release is longer than a beat"), "Coach: catches smashed transients and slow release vs tempo");
    }
    {
        CoachInput ci; ci.signalPresent = true; ci.grAvg = 4; ci.grMax = 7; ci.in.valid = ci.out.valid = true; ci.in.punchDb = 10; ci.out.punchDb = 8;
        ci.lufsShort = -14.3f; ci.targetLufs = -14.0f;
        auto t = coach (ci);
        CHECK (t.size() == 1 && t[0].level == CoachTip::Level::Good, "Coach: healthy settings get a thumbs-up and nothing else");
    }
    {
        CoachInput ci; ci.signalPresent = true; ci.grAvg = 4; ci.grMax = 7;
        ci.duck.on = true; ci.duck.source = DuckSource::Sidechain; ci.sidechainConnected = false;
        auto t = coach (ci);
        CHECK (has (t, "Ghost Duck has no sidechain"), "Coach: warns when Ghost Duck has nothing routed");
    }

    // ======================= Phase 6: modes + sidechain EQ =======================
    auto modeRun = [&] (Params p, std::vector<float> L)
    {
        Engine e; e.prepare (sr, 512); e.setParams (p);
        auto R = L; run (e, L, R); return L;
    };
    Params base6; base6.morphX = 0; base6.morphY = 0; base6.drive = 0; base6.autoGain = false; base6.kneeDb = 0;

    // 27) Expander: 2:1 below threshold pushes a -40 dBFS signal down to -50
    {
        Params p = base6; p.mode = DynMode::Expander; p.thresholdDb = -30; p.ratio = 2; p.rangeDb = 40; p.attackMs = 1; p.releaseMs = 50;
        auto out = modeRun (p, sine (-40, 500, N, sr));
        const float pk = peakDb (out, N / 2);
        std::printf ("      expander: -40 dBFS in -> %.2f dBFS (expected about -50)\n", pk);
        CHECK (std::abs (pk + 50.0f) < 1.5f, "Expander: 2:1 downward expansion below threshold");
    }

    // 28) Gate: closes by the range below threshold, opens fully above it, hysteresis holds it open just under
    {
        Params p = base6; p.mode = DynMode::Gate; p.thresholdDb = -30; p.rangeDb = 40; p.attackMs = 0.5f; p.releaseMs = 30;
        const float closed = peakDb (modeRun (p, sine (-45, 500, N, sr)), N / 2);
        const float open   = peakDb (modeRun (p, sine (-20, 500, N, sr)), N / 2);
        std::vector<float> step = sine (-20, 500, N, sr);
        for (int i = N / 2; i < N; ++i) step[(size_t) i] *= detail::dbToGain (-12.0f);   // drop to -32: inside the 4 dB hysteresis
        const float hyst = peakDb (modeRun (p, step), N * 3 / 4);
        std::printf ("      gate: -45 in -> %.1f (closed), -20 in -> %.1f (open), drop to -32 -> %.1f (stays open)\n", closed, open, hyst);
        CHECK (closed < -80.0f && std::abs (open + 20.0f) < 0.3f && std::abs (hyst + 32.0f) < 0.5f, "Gate: range, full open, no chatter");
    }

    // 29) De-esser (split band): tames a 7 kHz "S" and leaves the 300 Hz voice untouched
    {
        Params p = base6; p.mode = DynMode::DeEsser; p.thresholdDb = -30; p.ratio = 8; p.deessHz = 5000; p.deessSplit = true;
        p.attackMs = 1; p.releaseMs = 60; p.rangeDb = 24;
        auto voice = sine (-12, 300, N, sr), ess = sine (-10, 7000, N, sr);
        auto both = voice; for (int i = 0; i < N; ++i) both[(size_t) i] += ess[(size_t) i];
        auto out = modeRun (p, both);
        // measure each component of the output by subtracting what an all-pass split would give for the other
        auto outVoice = modeRun (p, voice);          // voice alone: below the S threshold -> untouched
        const float voiceChange = peakDb (outVoice, N / 2) - peakDb (voice, N / 2);
        std::vector<float> essOut ((size_t) N);
        for (int i = 0; i < N; ++i) essOut[(size_t) i] = out[(size_t) i] - outVoice[(size_t) i];
        const float essChange = peakDb (essOut, N / 2) - peakDb (ess, N / 2);
        std::printf ("      de-esser: voice change %.2f dB, 7 kHz change %.2f dB\n", voiceChange, essChange);
        CHECK (std::abs (voiceChange) < 0.3f && essChange < -6.0f, "De-esser: S tamed, voice untouched");
    }

    // 30) Sidechain bell: +12 dB at 3 kHz makes the compressor react to 3 kHz much more
    {
        Params p = base6; p.thresholdDb = -24; p.ratio = 4; p.attackMs = 1; p.releaseMs = 50;
        const float plain = peakDb (modeRun (p, sine (-20, 3000, N, sr)), N / 2);
        p.scEqFreqHz = 3000; p.scEqGainDb = 12;
        const float boosted = peakDb (modeRun (p, sine (-20, 3000, N, sr)), N / 2);
        std::printf ("      SC bell +12 dB @ 3 kHz: output %.2f -> %.2f dBFS\n", plain, boosted);
        CHECK (boosted < plain - 5.0f, "Sidechain EQ bell steers what the compressor hears");
    }

    // 31) Sidechain LPF: a 10 kHz tone above the LPF barely triggers compression
    {
        Params p = base6; p.thresholdDb = -24; p.ratio = 8; p.attackMs = 1; p.releaseMs = 50;
        const float plain = peakDb (modeRun (p, sine (-12, 10000, N, sr)), N / 2);
        p.scLpfHz = 1000;
        const float filtered = peakDb (modeRun (p, sine (-12, 10000, N, sr)), N / 2);
        std::printf ("      SC LPF 1 kHz on a 10 kHz tone: output %.2f -> %.2f dBFS\n", plain, filtered);
        CHECK (filtered > plain + 6.0f, "Sidechain low-pass ignores the highs");
    }

    // ======================= Phase 7: pro compression features =======================
    Params b7; b7.morphX = 0; b7.morphY = 0; b7.drive = 0; b7.autoGain = false; b7.kneeDb = 0; b7.phrase = 0;
    auto run7 = [&] (Params p, std::vector<float> L) { Engine e; e.prepare (sr, 512); e.setParams (p); auto R = L; run (e, L, R); return L; };

    // 32) Dual release: sustained compression recovers slowly, a short peak recovers fast
    {
        auto grAfter = [&] (bool dual, int burstMs)
        {
            Engine e; e.prepare (sr, 512);
            Params p = b7; p.thresholdDb = -24; p.ratio = 6; p.attackMs = 1; p.releaseMs = 40;
            p.dualRelease = dual; p.releaseSlowMs = 1500; p.averageMs = 300;
            e.setParams (p);
            const int burst = (int) (sr * burstMs / 1000), total = burst + (int) (0.15 * sr);
            std::vector<float> L ((size_t) total, 0.0f);
            for (int i = 0; i < burst; ++i) L[(size_t) i] = 0.5f * std::sin (2.0 * 3.14159 * 300 * i / sr);
            auto R = L; float* c[2] = { L.data(), R.data() };
            e.process (c, 2, total);
            return e.meterGrDb.load();
        };
        const float longDual = grAfter (true, 2000), shortDual = grAfter (true, 30), longSingle = grAfter (false, 2000);
        std::printf ("      GR 150 ms after: 2 s burst dual %.2f dB, 30 ms burst dual %.2f dB, 2 s burst single %.2f dB\n", longDual, shortDual, longSingle);
        CHECK (longDual > shortDual + 2.0f && longDual > longSingle + 2.0f, "Dual release: slow after sustained compression, fast after short peaks");
    }

    // 33) Optical pre-stage: 2:1 above its threshold
    {
        Params p = b7; p.ratio = 1.0f; p.optoOn = true; p.optoThreshDb = -20;
        const float out = peakDb (run7 (p, sine (-6, 500, N, sr)), N / 2);
        std::printf ("      opto stage: -6 dBFS in -> %.2f dBFS (2:1 above -20 -> about -13)\n", out);
        CHECK (std::abs (out + 13.0f) < 1.5f, "Opto pre-stage compresses 2:1 above its threshold");
    }

    // 34) Auto threshold keeps the amount of compression steady across input levels
    {
        auto grAt = [&] (bool autoT, float inDb)
        {
            Params p = b7; p.thresholdDb = -24; p.ratio = 4; p.autoThresh = autoT; p.attackMs = 5; p.releaseMs = 100;
            const float out = peakDb (run7 (p, sine (inDb, 500, N * 3, sr)), N * 5 / 2);
            return inDb - out;
        };
        const float q = grAt (true, -30), l = grAt (true, -8), q0 = grAt (false, -30), l0 = grAt (false, -8);
        std::printf ("      GR at -30 / -8 dBFS: auto %.1f / %.1f dB, fixed %.1f / %.1f dB\n", q, l, q0, l0);
        CHECK (std::abs (q - l) < 2.0f && std::abs (q0 - l0) > 8.0f, "Auto threshold: same compression at quiet and loud levels");
    }

    // 35) Detector tilt: bass triggers less compression
    {
        Params p = b7; p.thresholdDb = -24; p.ratio = 6; p.attackMs = 5; p.releaseMs = 100;
        const float plain = peakDb (run7 (p, sine (-10, 60, N, sr)), N / 2);
        p.detTilt = 2;
        const float tilted = peakDb (run7 (p, sine (-10, 60, N, sr)), N / 2);
        std::printf ("      60 Hz through: no tilt %.2f dBFS, strong tilt %.2f dBFS\n", plain, tilted);
        CHECK (tilted > plain + 4.0f, "Detector tilt keeps the low end from driving the compressor");
    }

    // 36) Topology switch changes the behaviour (feedback compresses more gently)
    {
        Params p = b7; p.thresholdDb = -24; p.ratio = 8; p.attackMs = 2; p.releaseMs = 80;
        p.topology = 1; const float ff = peakDb (run7 (p, sine (-6, 500, N, sr)), N / 2);
        p.topology = 2; const float fb = peakDb (run7 (p, sine (-6, 500, N, sr)), N / 2);
        std::printf ("      feed-forward %.2f dBFS, feedback %.2f dBFS\n", ff, fb);
        CHECK (fb > ff + 1.0f, "Feed-forward vs feedback topology");
    }

    // 37) Delta listen: delta + compressed = original
    {
        Params p = b7; p.thresholdDb = -30; p.ratio = 6; p.attackMs = 1; p.releaseMs = 60;
        auto in = sine (-6, 440, N, sr);
        auto comp = run7 (p, in);
        p.delta = true; auto del = run7 (p, in);
        float err = 0; for (int i = 0; i < N; ++i) err = std::max (err, std::abs (comp[(size_t) i] + del[(size_t) i] - in[(size_t) i]));
        std::printf ("      delta + compressed vs original: max error %.6f\n", err);
        CHECK (err < 1e-4f, "Delta plays exactly what compression removes");
    }

    // 38) Iron transformer: about +1.2 dB around 110 Hz, ~0 dB at 1 kHz
    {
        Params p = b7; p.ratio = 1; p.transformer = 2;
        const float lo = peakDb (run7 (p, sine (-30, 110, N, sr)), N / 2) + 30.0f;
        const float mid = peakDb (run7 (p, sine (-30, 1000, N, sr)), N / 2) + 30.0f;
        std::printf ("      Iron: 110 Hz %+.2f dB, 1 kHz %+.2f dB\n", lo, mid);
        CHECK (std::abs (lo - 1.2f) < 0.4f && std::abs (mid) < 0.3f, "Iron transformer colour");
    }

    // RMS gain (out vs in) over the second half: immune to sample-peak error at high frequencies
    auto rmsGain = [] (const std::vector<float>& in, const std::vector<float>& out)
    {
        double a = 0, b = 0; for (size_t i = in.size() / 2; i < in.size(); ++i) { a += (double) in[i] * in[i]; b += (double) out[i] * out[i]; }
        return 10.0f * (float) std::log10 (b / a);
    };

    // 39) 4-band EQ accuracy
    {
        auto eqGain = [&] (EQParams ep, float hz)
        {
            FourBandEQ eq; eq.prepare (sr); eq.setParams (ep);
            auto in = sine (-20, hz, N, sr), L = in; float* c[1] = { L.data() }; eq.process (c, 1, N);
            return rmsGain (in, L);
        };
        EQParams ep; ep.on = true; ep.lmHz = 1000; ep.lmDb = 6; ep.lmQ = 1.0f;
        const float bell = eqGain (ep, 1000), away = eqGain (ep, 8000);
        EQParams sh; sh.on = true; sh.lowHz = 100; sh.lowDb = 4;
        const float shelf = eqGain (sh, 30);
        EQParams flat; flat.on = true;
        const float none = eqGain (flat, 500);
        std::printf ("      EQ: bell +6 @1k -> %.2f dB (8k %.2f), low shelf +4 -> %.2f dB @30 Hz, flat %.3f dB\n", bell, away, shelf, none);
        CHECK (std::abs (bell - 6.0f) < 0.2f && std::abs (away) < 0.5f && std::abs (shelf - 4.0f) < 0.4f && std::abs (none) < 0.01f,
               "4-band EQ: bell and shelf land on target, flat when zeroed");
    }

    // 40) Multiband: transparent at 1:1, compresses only the busy band
    {
        auto mbRun = [&] (MBParams mp, float hz)
        {
            MultibandComp mb; mb.prepare (sr); mb.setParams (mp);
            auto in = sine (-10, hz, N, sr), L = in, D = in;
            float* w[1] = { L.data() }; float* d[1] = { D.data() };
            mb.process (w, d, 1, N);
            return rmsGain (in, L);
        };
        MBParams flat; flat.on = true; flat.ratio = { 1.0f, 1.0f, 1.0f };
        float worst = 0; for (float hz : { 60.0f, 1000.0f, 8000.0f }) worst = std::max (worst, std::abs (mbRun (flat, hz)));
        MBParams lowOnly = flat; lowOnly.thresholdDb = { -40.0f, -20.0f, -20.0f }; lowOnly.ratio = { 8.0f, 1.0f, 1.0f };
        const float lowGain = mbRun (lowOnly, 60), midGain = mbRun (lowOnly, 1000), hiGain = mbRun (lowOnly, 8000);
        std::printf ("      multiband 1:1 worst change %.3f dB; low band 8:1 -> 60 Hz %.2f dB, 1 kHz %.2f, 8 kHz %.2f\n", worst, lowGain, midGain, hiGain);
        CHECK (worst < 0.1f && lowGain < -20.0f && std::abs (midGain) < 0.5f && std::abs (hiGain) < 0.5f,
               "Multiband: flat at 1:1, compresses only its own band");
    }

    std::printf (failures ? "\n%d test(s) FAILED\n" : "\nAll engine tests passed\n", failures);
    return failures ? 1 : 0;
}
