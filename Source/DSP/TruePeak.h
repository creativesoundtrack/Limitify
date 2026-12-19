// Limitify by Creative Audio Tools - true-peak detector (polyphase 8x / 4x / 2x oversampling, JUCE-free).
// Output at time n describes the interpolated signal around input sample n - kDelay (exactly 12 samples, for every factor).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#ifndef LMF_TP_BETA
 #define LMF_TP_BETA 6.0
#endif

namespace lmf
{
class TruePeakDetector
{
public:
    static constexpr int kDelay = 12;          // group delay in input samples (prototype spans +-12 samples)
    static constexpr int kTaps = 2 * kDelay + 1;   // taps per phase

    void prepare (double fs)
    {
        L = fs < 100000.0 ? 8 : (fs < 200000.0 ? 4 : 2);
        const int half = kDelay * L;           // prototype spans -half .. +half (oversampled samples)
        for (auto& ph : h) ph.fill (0.0f);
        const double pi = 3.14159265358979323846, beta = LMF_TP_BETA, i0b = bessel0 (beta);
        for (int p = 0; p < L; ++p)
            for (int d = 0; d < kTaps; ++d)
            {
                const int i = L * d + p;
                if (i > 2 * half) continue;
                const double u = (double) (i - half);
                const double x = u / (double) L;
                const double s = std::abs (x) < 1e-12 ? 1.0 : std::sin (pi * x) / (pi * x);
                const double r = u / (double) half;
                const double w = bessel0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0b;
                h[(size_t) p][(size_t) d] = (float) (s * w);
            }
        reset();
    }

    void reset() { hist.fill (0.0f); pos = 0; }

    int factor() const { return L; }

    // full = true: max |interpolated| over the L phases. full = false: plain sample peak of x[n - kDelay].
    inline float process (float x, bool full) noexcept
    {
        pos = (pos + 1) & 31;
        hist[(size_t) pos] = x;
        if (! full)
            return std::abs (hist[(size_t) ((pos - kDelay) & 31)]);
        float m = 0.0f;
        for (int p = 0; p < L; ++p)
        {
            float a = 0.0f;
            const auto& hp = h[(size_t) p];
            for (int d = 0; d < kTaps; ++d)
                a += hp[(size_t) d] * hist[(size_t) ((pos - d) & 31)];
            m = std::max (m, std::abs (a));
        }
        return m;
    }

private:
    static double bessel0 (double x)
    {
        double s = 1.0, t = 1.0;
        for (int k = 1; k < 60; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; if (t < 1e-14 * s) break; }
        return s;
    }

    int L = 4;
    std::array<std::array<float, kTaps>, 8> h {};
    std::array<float, 32> hist {};
    int pos = 0;
};
} // namespace lmf
