// Limitify by Creative Audio Tools - ITU-R BS.1770-4 / EBU R128 loudness meter (JUCE-free).
// K-weighting, momentary (400 ms), short-term (3 s) and gated integrated loudness (absolute -70 LUFS, relative -10 LU).
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lmf
{
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }
};

// Stage 1 (high shelf, pre-filter) + stage 2 (RLB high-pass), valid for any sample rate.
inline void kWeighting (double fs, Biquad& shelf, Biquad& hp)
{
    const double pi = 3.14159265358979323846;
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (pi * f0 / fs);
        const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
        shelf.b1 = 2.0 * (K * K - Vh) / a0;
        shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
        shelf.a1 = 2.0 * (K * K - 1.0) / a0;
        shelf.a2 = (1.0 - K / Q + K * K) / a0;
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (pi * f0 / fs);
        const double a0 = 1.0 + K / Q + K * K;
        hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
        hp.a1 = 2.0 * (K * K - 1.0) / a0;
        hp.a2 = (1.0 - K / Q + K * K) / a0;
    }
}

class LoudnessMeter
{
public:
    static constexpr float kFloor = -100.0f;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        hop = std::max (1, (int) std::lround (0.1 * fs));
        for (int c = 0; c < 2; ++c) { kWeighting (fs, shelf[c], hp[c]); shelf[c].reset(); hp[c].reset(); }
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c) { shelf[c].reset(); hp[c].reset(); }
        acc = 0.0; hopCount = 0; sub.fill (0.0); subPos = 0; subCount = 0;
        histN.assign (kBins, 0); histE.assign (kBins, 0.0);
        momentary.store (kFloor); shortTerm.store (kFloor); integrated.store (kFloor);
    }

    // Call from one thread only (the audio thread). Readers use the atomics.
    void process (const float* l, const float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const double yl = hp[0].process (shelf[0].process ((double) l[i]));
            const double yr = hp[1].process (shelf[1].process ((double) r[i]));
            acc += yl * yl + yr * yr;
            if (++hopCount >= hop)
            {
                pushSub (acc / (double) hopCount);
                acc = 0.0; hopCount = 0;
            }
        }
    }

    std::atomic<float> momentary { kFloor }, shortTerm { kFloor }, integrated { kFloor };

    static float toLufs (double energy) noexcept
    {
        return energy <= 1e-12 ? kFloor : (float) std::max ((double) kFloor, -0.691 + 10.0 * std::log10 (energy));
    }

private:
    static constexpr int kBins = 800;        // -70 .. +10 LUFS in 0.1 LU steps
    static constexpr double kLow = -70.0, kStep = 0.1;

    void pushSub (double e) noexcept
    {
        sub[(size_t) subPos] = e;
        subPos = (subPos + 1) % 30;
        subCount = std::min (subCount + 1, 30);

        auto meanLast = [this] (int k) {
            double s = 0.0;
            for (int i = 1; i <= k; ++i) s += sub[(size_t) ((subPos - i + 60) % 30)];
            return s / (double) k;
        };
        const int k4 = std::min (4, subCount);
        const double e400 = meanLast (k4);
        momentary.store (toLufs (e400));
        shortTerm.store (toLufs (meanLast (subCount)));

        if (subCount >= 4)                       // gating blocks: 400 ms, 75 % overlap
        {
            const float l = toLufs (e400);
            if (l >= kLow)
            {
                const int idx = std::min (kBins - 1, (int) std::floor ((l - kLow) / kStep));
                histN[(size_t) idx] += 1; histE[(size_t) idx] += e400;
            }
            integrated.store (computeIntegrated());
        }
    }

    float computeIntegrated() const noexcept
    {
        double tE = 0.0; int64_t tN = 0;
        for (int i = 0; i < kBins; ++i) { tE += histE[(size_t) i]; tN += histN[(size_t) i]; }
        if (tN == 0) return kFloor;
        const double gate = -0.691 + 10.0 * std::log10 (tE / (double) tN) - 10.0;
        int start = (int) std::ceil ((gate - kLow) / kStep);
        start = std::max (0, start);
        double e = 0.0; int64_t n = 0;
        for (int i = start; i < kBins; ++i) { e += histE[(size_t) i]; n += histN[(size_t) i]; }
        return n == 0 ? kFloor : toLufs (e / (double) n);
    }

    double fs = 48000.0;
    int hop = 4800;
    Biquad shelf[2], hp[2];
    double acc = 0.0;
    int hopCount = 0;
    std::array<double, 30> sub {};
    int subPos = 0, subCount = 0;
    std::vector<int64_t> histN;
    std::vector<double> histE;
};
} // namespace lmf
