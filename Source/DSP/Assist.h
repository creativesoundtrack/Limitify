// Limitify by Creative Audio Tools - ASSIST: listens to a whole track and finds the GAIN that brings the integrated loudness of the
// LIMITED output to the TARGET (JUCE-free).
//
// A limiter is not linear, so the answer cannot be computed from the input loudness alone. While listening, kAssistN "shadow"
// limiters (same Ceiling / Release / Link / Auto as the real one, gains -12 ... +24 dB in 2 dB steps) process the same input, each
// with its own BS.1770 gated meter. At the end the gain is interpolated on that loudness-vs-gain curve. Shadows use sample-peak
// detection (the real limiter adds true-peak detection: a few hundredths of a LU of difference).
#pragma once

#include "Limiter.h"
#include "Loudness.h"
#include <memory>

namespace lmf
{
inline constexpr int kAssistN = 19;
inline constexpr float kAssistMinDb = -12.0f, kAssistStepDb = 2.0f;

enum class AssistStatus : int
{
    NoSignal = 0,      // nothing above the -70 LUFS gate heard yet
    Ok = 1,            // target reached
    MaxReached = 2,    // the Ceiling stops the loudness from growing: this is the loudest the limiter can go
    MinReached = 3     // even at the lowest Gain the master is louder than the Target
};

struct AssistEstimate
{
    float gainDb = 0.0f;
    float predictedLufs = -100.0f;
    AssistStatus status = AssistStatus::NoSignal;
};

// L[i] = integrated loudness of the limited output at gain kAssistMinDb + i * kAssistStepDb.
inline AssistEstimate estimateFromCurve (const float* L, float target)
{
    AssistEstimate e;
    bool any = false;
    for (int i = 0; i < kAssistN; ++i) any = any || L[i] > -99.0f;
    if (! any) return e;

    auto g = [] (int i) { return kAssistMinDb + (float) i * kAssistStepDb; };
    const int last = kAssistN - 1;

    if (L[0] >= target)
    {
        e.gainDb = g (0); e.predictedLufs = L[0]; e.status = AssistStatus::MinReached;
        return e;
    }
    if (L[last] < target)
    {
        // loudness saturates against the ceiling: pick the lowest gain that is within 0.1 LU of the maximum
        int pick = last;
        for (int i = 0; i < kAssistN; ++i)
            if (L[i] >= L[last] - 0.1f) { pick = i; break; }
        e.gainDb = g (pick); e.predictedLufs = L[pick]; e.status = AssistStatus::MaxReached;
        return e;
    }
    int i = 0;
    for (int k = last - 1; k >= 0; --k)
        if (L[k] <= target) { i = k; break; }
    const float d = L[i + 1] - L[i];
    float gain = g (i);
    if (d > 1e-4f)
        gain += std::min (1.0f, std::max (0.0f, (target - L[i]) / d)) * kAssistStepDb;
    gain = std::floor (gain * 10.0f) / 10.0f;                  // round DOWN to the knob step: never above the target
    e.gainDb = std::min (24.0f, std::max (kAssistMinDb, gain));
    e.predictedLufs = target;
    e.status = AssistStatus::Ok;
    return e;
}

class AssistEngine
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        fs = sampleRate;
        block = std::max (64, maxBlock);
        sl.assign ((size_t) block, 0.0f); sr.assign ((size_t) block, 0.0f);
        if (shadows.empty())
            for (int i = 0; i < kAssistN; ++i) shadows.push_back (std::make_unique<Shadow>());
        for (auto& s : shadows) { s->lim.prepare (fs); s->loud.prepare (fs); }
        seconds_ = 0.0;
    }

    // Restart the measurement with the current Ceiling / Release / Link / Auto.
    void start (const LimiterParams& base)
    {
        setParams (base);
        for (auto& s : shadows) { s->lim.reset(); s->loud.reset(); }
        seconds_ = 0.0;
    }

    void setParams (const LimiterParams& base) noexcept
    {
        for (int i = 0; i < kAssistN; ++i)
        {
            auto p = base;
            p.gainDb = kAssistMinDb + (float) i * kAssistStepDb;
            p.truePeak = false;
            p.metering = false;
            shadows[(size_t) i]->lim.setParams (p);
        }
    }

    // Input is the signal BEFORE the real limiter. Does not modify l / r.
    void process (const float* l, const float* r, int n) noexcept
    {
        for (int off = 0; off < n; off += block)
        {
            const int m = std::min (block, n - off);
            for (auto& s : shadows)
            {
                std::copy (l + off, l + off + m, sl.begin());
                std::copy (r + off, r + off + m, sr.begin());
                s->lim.process (sl.data(), sr.data(), m);
                s->loud.process (sl.data(), sr.data(), m);
            }
        }
        seconds_ += (double) n / fs;
    }

    AssistEstimate estimate (float target) const noexcept
    {
        float L[kAssistN];
        for (int i = 0; i < kAssistN; ++i) L[i] = shadows[(size_t) i]->loud.integrated.load();
        return estimateFromCurve (L, target);
    }

    double seconds() const noexcept { return seconds_; }

private:
    struct Shadow { StereoLimiter lim; LoudnessMeter loud; };
    double fs = 48000.0, seconds_ = 0.0;
    int block = 512;
    std::vector<std::unique_ptr<Shadow>> shadows;
    std::vector<float> sl, sr;
};
} // namespace lmf
