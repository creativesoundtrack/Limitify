// Limitify by Creative Audio Tools - look-ahead true-peak brickwall limiter (JUCE-free).
//
// Per channel:  input gain -> true-peak detector -> required gain r -> release envelope e (instant attack, exponential release,
// optionally program dependent) -> sliding minimum over A+2 samples -> moving average over A samples -> gain applied to the
// audio delayed by A + 6 samples. The moving average of the sliding minimum guarantees gain <= r at the peak position
// (+-1 sample), with a linear (click-free) attack of A samples.
#pragma once

#include "TruePeak.h"
#include "Loudness.h"
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lmf
{
struct LimiterParams
{
    float gainDb = 0.0f;
    float ceilingDb = -1.0f;
    float releaseMs = 100.0f;
    float link = 1.0f;           // 0..1
    bool autoRelease = true;
    bool truePeak = true;
    bool metering = true;        // false = skip the output true-peak meter (used by the Assist shadow limiters)
};

class SlidingMin
{
public:
    void prepare (int window)
    {
        W = std::max (1, window);
        cap = 1; while (cap < W + 2) cap <<= 1;
        mask = cap - 1;
        v.assign ((size_t) cap, 1.0f); ix.assign ((size_t) cap, 0);
        reset();
    }
    void reset() { head = tail = 0; n = 0; }
    inline float push (float x) noexcept
    {
        while (tail != head && v[(size_t) ((tail - 1) & mask)] >= x) --tail;
        v[(size_t) (tail & mask)] = x; ix[(size_t) (tail & mask)] = n; ++tail;
        while (ix[(size_t) (head & mask)] <= n - W) ++head;
        ++n;
        return v[(size_t) (head & mask)];
    }
private:
    int W = 1; int64_t cap = 1, mask = 0, head = 0, tail = 0, n = 0;
    std::vector<float> v; std::vector<int64_t> ix;
};

class MovingAverage
{
public:
    void prepare (int len) { A = std::max (1, len); ring.assign ((size_t) A, 1.0f); reset(); }
    void reset() { std::fill (ring.begin(), ring.end(), 1.0f); sum = (double) A; pos = 0; cnt = 0; }
    inline float push (float x) noexcept
    {
        sum += (double) x - (double) ring[(size_t) pos];
        ring[(size_t) pos] = x;
        if (++pos >= A) pos = 0;
        if (++cnt >= (1 << 20)) { cnt = 0; double s = 0; for (float f : ring) s += f; sum = s; }   // no long-term drift
        return (float) (sum / (double) A);
    }
private:
    int A = 1, pos = 0, cnt = 0; double sum = 1.0; std::vector<float> ring;
};

class StereoLimiter
{
public:
    static constexpr double kLookaheadSec = 0.002;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        A = std::max (16, (int) std::lround (kLookaheadSec * fs));
        D = A + TruePeakDetector::kDelay;
        int cap = 1; while (cap < D + 2) cap <<= 1;
        dmask = cap - 1;
        for (auto& c : ch)
        {
            c.delay.assign ((size_t) cap, 0.0f);
            c.tp.prepare (fs); c.tpOut.prepare (fs);
            c.sm.prepare (A + 2); c.ma.prepare (A);
        }
        gainCoef = 1.0 - std::exp (-1.0 / (0.010 * fs));
        avgCoef = 1.0 - std::exp (-1.0 / (0.400 * fs));
        reset();
    }

    void reset()
    {
        for (auto& c : ch)
        {
            std::fill (c.delay.begin(), c.delay.end(), 0.0f);
            c.dpos = 0; c.e = 1.0; c.avg = 0.0;
            c.tp.reset(); c.tpOut.reset(); c.sm.reset(); c.ma.reset();
        }
        gIn = std::pow (10.0, (double) p.gainDb / 20.0);
        outTp.store (0.0f); inPk.store (0.0f); outPk.store (0.0f); grLin.store (1.0f);
    }

    int latencySamples() const noexcept { return D; }
    void setParams (const LimiterParams& np) noexcept { p = np; }

    // Block meters (linear): read from any thread.
    std::atomic<float> grLin { 1.0f };       // lowest gain applied in the last block (1 = no reduction)
    std::atomic<float> inPk { 0.0f };        // peak after input gain, before limiting
    std::atomic<float> outPk { 0.0f };       // sample peak of the output
    std::atomic<float> outTp { 0.0f };       // true peak of the output

    void process (float* l, float* r, int n) noexcept
    {
        const double ceilLin = std::pow (10.0, (double) p.ceilingDb / 20.0);
        const float ceilF = (float) ceilLin;
        const double gTarget = std::pow (10.0, (double) p.gainDb / 20.0);
        const float link = std::min (1.0f, std::max (0.0f, p.link));
        const bool tpOn = p.truePeak;

        // release coefficients (per block; program dependent when AUTO)
        double coef[2];
        for (int c = 0; c < 2; ++c)
        {
            double tau = std::max (1.0, (double) p.releaseMs) * 0.001;
            if (p.autoRelease)
            {
                const double depth = std::min (1.0, ch[c].avg / 0.30);      // 0.30 = about 3 dB sustained reduction
                tau *= 0.3 + depth * 2.7;
            }
            coef[c] = 1.0 - std::exp (-1.0 / (tau * fs));
        }

        float gMin = 1.0f, pkIn = 0.0f, pkOut = 0.0f, tpMax = 0.0f;
        float* io[2] = { l, r };

        for (int i = 0; i < n; ++i)
        {
            gIn += (gTarget - gIn) * gainCoef;
            float x[2], pk[2];
            for (int c = 0; c < 2; ++c)
            {
                float v = io[c][i];
                if (! std::isfinite (v)) v = 0.0f;
                v *= (float) gIn;
                x[c] = v;
                pkIn = std::max (pkIn, std::abs (v));
                pk[c] = ch[c].tp.process (v, tpOn);
            }
            const float both = std::max (pk[0], pk[1]);
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[c];
                const float det = link * both + (1.0f - link) * pk[c];
                const float req = det > ceilF ? ceilF / det : 1.0f;
                const double rel = s.e + (1.0 - s.e) * coef[c];
                s.e = std::min ((double) req, rel);
                s.avg += ((1.0 - s.e) - s.avg) * avgCoef;
                const float m = s.sm.push ((float) s.e);
                float g = s.ma.push (m);
                g = std::min (1.0f, std::max (0.0f, g));
                gMin = std::min (gMin, g);

                s.delay[(size_t) (s.dpos & dmask)] = x[c];
                const float y = s.delay[(size_t) ((s.dpos - D) & dmask)];
                ++s.dpos;
                float o = y * g;
                o = std::min (ceilF, std::max (-ceilF, o));     // sample-peak safety net
                io[c][i] = o;
                pkOut = std::max (pkOut, std::abs (o));
                if (p.metering) tpMax = std::max (tpMax, s.tpOut.process (o, true));
            }
        }
        grLin.store (gMin); inPk.store (pkIn); outPk.store (pkOut); outTp.store (tpMax);
    }

private:
    struct Chain
    {
        std::vector<float> delay; int dpos = 0;
        TruePeakDetector tp, tpOut;
        SlidingMin sm; MovingAverage ma;
        double e = 1.0, avg = 0.0;
    };

    double fs = 48000.0;
    int A = 96, D = 102, dmask = 255;
    double gIn = 1.0, gainCoef = 0.002, avgCoef = 0.0001;
    LimiterParams p;
    Chain ch[2];
};
} // namespace lmf
