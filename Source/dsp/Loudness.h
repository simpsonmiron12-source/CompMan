// Loudness.h - ITU-R BS.1770-4 / EBU R128 loudness meter for CompMan. Plain C++17, no JUCE.
//
//   Momentary  (400 ms window)          LUFS
//   Short-term (3 s window)             LUFS
//   Integrated (gated: -70 LUFS absolute, -10 LU relative)
//   Loudness Range LRA (EBU Tech 3342: short-term values, -20 LU relative gate, 10th-95th percentile)
//   True peak  (4x oversampled, dBTP)
//
// Allocation-free after prepare(); safe to run on the audio thread. Results are atomics for the GUI.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace compman
{

class LoudnessMeter
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kHistory = 600;          // short-term history for the graph: 60 s at 10 Hz

    void prepare (double sampleRate)
    {
        sr = sampleRate > 0 ? sampleRate : 48000.0;
        designKWeighting();
        designTruePeakFilter();
        stepLen = std::max (1, (int) std::lround (sr * 0.1));
        resetNow();
    }

    void requestReset() noexcept { resetRequested.store (true); }

    void process (const float* const* ch, int numChannels, int numSamples) noexcept
    {
        if (resetRequested.exchange (false)) resetNow();
        numChannels = std::min (numChannels, kMaxChannels);
        if (numChannels <= 0) return;

        for (int n = 0; n < numSamples; ++n)
        {
            double sum = 0.0;
            for (int c = 0; c < numChannels; ++c)
            {
                const double x = ch[c][n];
                auto& f = filt[(size_t) c];
                // stage 1: high-shelf pre-filter, stage 2: RLB high-pass (direct form II transposed)
                const double y1 = pb0 * x + f.s1a;
                f.s1a = pb1 * x - pa1 * y1 + f.s1b;
                f.s1b = pb2 * x - pa2 * y1;
                const double y2 = y1 + f.s2a;              // rb0 = 1
                f.s2a = -2.0 * y1 - ra1 * y2 + f.s2b;      // rb1 = -2
                f.s2b = y1 - ra2 * y2;                     // rb2 = 1
                sum += y2 * y2;                            // L and R weights are 1.0
                truePeakInput (c, (float) x);
            }
            if (numChannels == 1) sum *= 2.0;              // mono is treated as dual-mono (same as a centred stereo signal)
            acc += sum;
            if (++stepCount >= stepLen) finishStep();
        }
        truePeakDb.store (gainToDb (tpMax));
    }

    // Results (LUFS / LU / dBTP). -100 means "not enough signal yet".
    std::atomic<float> momentary { -100.0f }, shortTerm { -100.0f }, integrated { -100.0f };
    std::atomic<float> loudnessRange { 0.0f }, truePeakDb { -100.0f };
    std::atomic<float> integratedSeconds { 0.0f };

    // Short-term history (for the graph). Read with historyWrite as the next write position.
    std::array<float, kHistory> history {};
    std::atomic<int> historyWrite { 0 };

private:
    struct KState { double s1a = 0, s1b = 0, s2a = 0, s2b = 0; };

    static float gainToDb (double g) { return g > 1.0e-10 ? (float) (20.0 * std::log10 (g)) : -100.0f; }
    static float powerToLufs (double p) { return p > 1.0e-15 ? (float) (-0.691 + 10.0 * std::log10 (p)) : -100.0f; }
    static double lufsToPower (double l) { return std::pow (10.0, (l + 0.691) / 10.0); }

    void designKWeighting()
    {
        // Pre-filter (high shelf), coefficients derived for any sample rate (as in libebur128)
        double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        double K = std::tan (3.14159265358979323846 * f0 / sr);
        const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        double a0 = 1.0 + K / Q + K * K;
        pb0 = (Vh + Vb * K / Q + K * K) / a0;
        pb1 = 2.0 * (K * K - Vh) / a0;
        pb2 = (Vh - Vb * K / Q + K * K) / a0;
        pa1 = 2.0 * (K * K - 1.0) / a0;
        pa2 = (1.0 - K / Q + K * K) / a0;
        // RLB high-pass
        f0 = 38.13547087602444; Q = 0.5003270373238773;
        K = std::tan (3.14159265358979323846 * f0 / sr);
        a0 = 1.0 + K / Q + K * K;
        ra1 = 2.0 * (K * K - 1.0) / a0;
        ra2 = (1.0 - K / Q + K * K) / a0;
    }

    void designTruePeakFilter()
    {
        // 4x interpolation, 48-tap windowed-sinc split into 4 phases of 12 taps
        constexpr int N = kTpTaps * 4;
        for (int i = 0; i < N; ++i)
        {
            const double t = ((double) i - (N - 1) * 0.5) / 4.0;
            const double sinc = std::abs (t) < 1.0e-9 ? 1.0 : std::sin (3.14159265358979 * t) / (3.14159265358979 * t);
            const double w = 0.42 - 0.5 * std::cos (2.0 * 3.14159265358979 * i / (N - 1)) + 0.08 * std::cos (4.0 * 3.14159265358979 * i / (N - 1));
            tpCoeffs[(size_t) (i % 4)][(size_t) (i / 4)] = (float) (sinc * w);
        }
        for (auto& phase : tpCoeffs)
        {
            double s = 0; for (float c : phase) s += c;
            for (float& c : phase) c = (float) (c / s);
        }
    }

    void truePeakInput (int c, float x) noexcept
    {
        auto& h = tpHist[(size_t) c];
        std::move (h.begin() + 1, h.end(), h.begin());
        h[kTpTaps - 1] = x;
        for (int p = 0; p < 4; ++p)
        {
            float y = 0.0f;
            for (int k = 0; k < kTpTaps; ++k) y += tpCoeffs[(size_t) p][(size_t) k] * h[(size_t) (kTpTaps - 1 - k)];
            tpMax = std::max (tpMax, (double) std::abs (y));
        }
        tpMax = std::max (tpMax, (double) std::abs (x));
    }

    void finishStep() noexcept
    {
        steps[(size_t) stepIndex] = acc / (double) stepLen;
        stepIndex = (stepIndex + 1) % 30;
        stepsFilled = std::min (stepsFilled + 1, 30);
        acc = 0.0; stepCount = 0;

        // Momentary = last 4 steps (400 ms), Short-term = last 30 steps (3 s)
        double m = 0, s = 0;
        for (int i = 0; i < std::min (4, stepsFilled); ++i)  m += steps[(size_t) ((stepIndex - 1 - i + 30) % 30)];
        for (int i = 0; i < stepsFilled; ++i)                 s += steps[(size_t) ((stepIndex - 1 - i + 30) % 30)];
        const float mL = stepsFilled >= 4 ? powerToLufs (m / 4.0) : -100.0f;
        const float sL = stepsFilled >= 30 ? powerToLufs (s / 30.0) : -100.0f;
        momentary.store (mL);
        shortTerm.store (sL);

        // Integrated: each 400 ms block (75 % overlap) above the absolute gate goes into a histogram
        if (mL > -70.0f) addToHistogram (intBins, mL, m / 4.0);
        if (sL > -70.0f) addToHistogram (lraBins, sL, s / 30.0);
        integrated.store (computeIntegrated());
        loudnessRange.store (computeLra());

        const int w = historyWrite.load (std::memory_order_relaxed);
        history[(size_t) w] = sL;
        historyWrite.store ((w + 1) % kHistory, std::memory_order_release);
    }

    static constexpr int kBins = 900;             // 0.1 LU bins from -70 to +20 LUFS
    struct Bins { std::array<double, kBins> power {}; std::array<long, kBins> count {}; };

    static int binOf (float l) { return std::min (kBins - 1, std::max (0, (int) ((l + 70.0f) * 10.0f))); }
    static float binLufs (int b) { return -70.0f + ((float) b + 0.5f) * 0.1f; }

    void addToHistogram (Bins& b, float l, double power) noexcept
    {
        const int i = binOf (l);
        b.power[(size_t) i] += power; ++b.count[(size_t) i];
    }

    float computeIntegrated() noexcept
    {
        double p = 0; long n = 0;
        for (int i = 0; i < kBins; ++i) { p += intBins.power[(size_t) i]; n += intBins.count[(size_t) i]; }
        if (n == 0) { integratedSeconds.store (0.0f); return -100.0f; }
        const float relGate = powerToLufs (p / (double) n) - 10.0f;
        double p2 = 0; long n2 = 0;
        for (int i = binOf (relGate); i < kBins; ++i)
        {
            if (binLufs (i) < relGate - 0.05f) continue;
            p2 += intBins.power[(size_t) i]; n2 += intBins.count[(size_t) i];
        }
        integratedSeconds.store ((float) n * 0.1f);
        return n2 > 0 ? powerToLufs (p2 / (double) n2) : -100.0f;
    }

    float computeLra() noexcept
    {
        double p = 0; long n = 0;
        for (int i = 0; i < kBins; ++i) { p += lraBins.power[(size_t) i]; n += lraBins.count[(size_t) i]; }
        if (n < 10) return 0.0f;
        const float relGate = powerToLufs (p / (double) n) - 20.0f;
        long total = 0;
        const int first = binOf (relGate);
        for (int i = first; i < kBins; ++i) total += lraBins.count[(size_t) i];
        if (total < 10) return 0.0f;
        auto percentile = [&] (double q)
        {
            const long target = (long) std::ceil (q * (double) total);
            long run = 0;
            for (int i = first; i < kBins; ++i)
            {
                run += lraBins.count[(size_t) i];
                if (run >= target) return binLufs (i);
            }
            return binLufs (kBins - 1);
        };
        return std::max (0.0f, percentile (0.95) - percentile (0.10));
    }

    void resetNow() noexcept
    {
        for (auto& f : filt) f = KState {};
        for (auto& h : tpHist) h.fill (0.0f);
        steps.fill (0.0);
        stepIndex = 0; stepsFilled = 0; stepCount = 0; acc = 0.0; tpMax = 0.0;
        intBins = Bins {}; lraBins = Bins {};
        history.fill (-100.0f);
        momentary.store (-100.0f); shortTerm.store (-100.0f); integrated.store (-100.0f);
        loudnessRange.store (0.0f); truePeakDb.store (-100.0f); integratedSeconds.store (0.0f);
    }

    static constexpr int kTpTaps = 12;

    double sr = 48000.0;
    double pb0 = 1, pb1 = 0, pb2 = 0, pa1 = 0, pa2 = 0, ra1 = 0, ra2 = 0;
    std::array<KState, kMaxChannels> filt {};
    std::array<std::array<float, kTpTaps>, 4> tpCoeffs {};
    std::array<std::array<float, kTpTaps>, kMaxChannels> tpHist {};
    double tpMax = 0.0;

    std::array<double, 30> steps {};
    int stepLen = 4800, stepCount = 0, stepIndex = 0, stepsFilled = 0;
    double acc = 0.0;
    Bins intBins, lraBins;
    std::atomic<bool> resetRequested { false };
};

} // namespace compman
