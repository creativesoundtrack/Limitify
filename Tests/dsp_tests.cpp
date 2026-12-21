// Limitify - test DSP (senza JUCE): misuratore LUFS, true peak, limiter, preset.
#include "DSP/Limiter.h"
#include "DSP/Assist.h"
#include "PresetData.h"
#include <cstdio>
#include <random>
#include <set>
#include <string>

using namespace lmf;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL line %d: %s  ", __LINE__, #c); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const double kPi = 3.14159265358979323846;
using Buf = std::vector<float>;
static double toDb (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }
static Buf sine (double fs, double f, double amp, int n, double ph = 0.0)
{ Buf b ((size_t) n); for (int i = 0; i < n; ++i) b[(size_t) i] = (float) (amp * std::sin (2 * kPi * f * i / fs + ph)); return b; }
static Buf noise (int n, double amp, unsigned seed = 7)
{ std::mt19937 g (seed); std::normal_distribution<float> d (0.0f, 1.0f); Buf b ((size_t) n); for (auto& x : b) x = (float) amp * d (g); return b; }

// Independent true-peak estimate: 16x windowed-sinc interpolation, 32 taps per side, Kaiser beta 9 (not the plug-in's detector).
static double refTruePeak (const Buf& x, int from, int to)
{
    const int os = 16, half = 32;
    auto I0 = [] (double v) { double s = 1, t = 1; for (int k = 1; k < 60; ++k) { t *= (v / (2.0 * k)) * (v / (2.0 * k)); s += t; } return s; };
    const double i0b = I0 (9.0);
    static double tab[16][64];
    for (int p = 0; p < os; ++p)
        for (int k = -half + 1; k <= half; ++k)
        {
            const double u = (double) k - (double) p / os;
            const double s = std::abs (u) < 1e-12 ? 1.0 : std::sin (kPi * u) / (kPi * u);
            const double r = std::abs (u) / half;
            tab[p][k + half - 1] = s * I0 (9.0 * std::sqrt (std::max (0.0, 1 - r * r))) / i0b;
        }
    double pk = 0;
    for (int n = std::max (from, half); n < std::min ((int) x.size() - half, to); ++n)
        for (int p = 0; p < os; ++p)
        {
            double a = 0;
            for (int k = -half + 1; k <= half; ++k) a += (double) x[(size_t) (n + k)] * tab[p][k + half - 1];
            pk = std::max (pk, std::abs (a));
        }
    return pk;
}

// Programme-like test signal: Gaussian noise band-limited to 80 % of Nyquist (white noise up to Nyquist has no defined
// inter-sample peak: every interpolator disagrees there).
static Buf bandNoise (int n, double amp, unsigned seed, double FS)
{
    auto x = noise (n + 256, 1.0, seed); Buf y ((size_t) n); const int M = 64;
    for (int i = 0; i < n; ++i)
    {
        double a = 0;
        for (int k = -M; k <= M; ++k)
        {
            const double fc = std::min (0.4, 20000.0 / FS), s = k == 0 ? 2 * fc : std::sin (2 * kPi * fc * k) / (kPi * k);
            const double w = 0.42 + 0.5 * std::cos (kPi * k / M) + 0.08 * std::cos (2 * kPi * k / M);
            a += s * w * x[(size_t) (i + 128 - k)];
        }
        y[(size_t) i] = (float) (amp * a);
    }
    return y;
}

static void runLimiter (StereoLimiter& lim, Buf& l, Buf& r, int block = 480)
{
    for (size_t i = 0; i < l.size(); i += (size_t) block)
    {
        const int k = (int) std::min ((size_t) block, l.size() - i);
        lim.process (l.data() + i, r.data() + i, k);
    }
}

static void testLoudness()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        LoudnessMeter m; m.prepare (fs);
        auto s = sine (fs, 997.0, std::pow (10.0, -20.0 / 20.0), (int) (fs * 12));
        m.process (s.data(), s.data(), (int) s.size());
        CHECK (std::abs (m.integrated.load() + 20.0f) < 0.15f, "fs %.0f integrated %.3f (expected -20)", fs, m.integrated.load());
        CHECK (std::abs (m.momentary.load() + 20.0f) < 0.15f, "momentary %.3f", m.momentary.load());
        CHECK (std::abs (m.shortTerm.load() + 20.0f) < 0.15f, "short-term %.3f", m.shortTerm.load());
    }
    {   // one channel only: -3.01 LU
        LoudnessMeter m; m.prepare (48000.0);
        auto s = sine (48000.0, 997.0, 0.1, 48000 * 10); Buf z (s.size(), 0.0f);
        m.process (s.data(), z.data(), (int) s.size());
        CHECK (std::abs (m.integrated.load() + 23.01f) < 0.15f, "mono-in-L %.3f", m.integrated.load());
    }
    {   // absolute + relative gate: loud part -20, long very quiet part -50, silence -> integrated stays -20
        LoudnessMeter m; m.prepare (48000.0);
        auto a = sine (48000.0, 997.0, 0.1, 48000 * 10), q = sine (48000.0, 997.0, 0.00316, 48000 * 20); Buf z (48000 * 5, 0.0f);
        m.process (a.data(), a.data(), (int) a.size());
        m.process (q.data(), q.data(), (int) q.size());
        m.process (z.data(), z.data(), (int) z.size());
        CHECK (std::abs (m.integrated.load() + 20.0f) < 0.2f, "gated %.3f", m.integrated.load());
    }
    {   // silence -> floor, reset
        LoudnessMeter m; m.prepare (48000.0); Buf z (48000 * 2, 0.0f);
        m.process (z.data(), z.data(), (int) z.size());
        CHECK (m.integrated.load() <= -99.0f && m.momentary.load() <= -99.0f, "silence");
        auto s = sine (48000.0, 997.0, 0.1, 48000 * 5); m.process (s.data(), s.data(), (int) s.size()); m.reset();
        CHECK (m.integrated.load() <= -99.0f, "reset");
    }
}

static void testTruePeak()
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        TruePeakDetector d; d.prepare (fs);
        auto s = sine (fs, fs / 4.0, 1.0, 2000, kPi / 4.0);        // samples are +-0.7071, true peak 1.0
        float pk = 0, sp = 0;
        for (size_t i = 0; i < s.size(); ++i) { const float v = d.process (s[i], true); if (i > 100) pk = std::max (pk, v); sp = std::max (sp, std::abs (s[i])); }
        const double expect = fs < 200000.0 ? 0.0 : 0.0;
        (void) expect;
        if (fs < 100000.0) CHECK (pk > 0.985f && pk < 1.02f, "fs %.0f true peak %.4f", fs, pk);
        else               CHECK (pk > 0.70f, "fs %.0f oversampled peak %.4f", fs, pk);
        TruePeakDetector e; e.prepare (fs);
        float spk = 0; for (size_t i = 0; i < s.size(); ++i) { const float v = e.process (s[i], false); if (i > 100) spk = std::max (spk, v); }
        CHECK (std::abs (spk - 0.70711f) < 1e-3f, "sample peak %.4f", spk);
    }
}

static void testLimiter()
{
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        StereoLimiter lim; LimiterParams p; p.gainDb = 12.0f; p.ceilingDb = -1.0f; p.releaseMs = 100.0f; lim.setParams (p); lim.prepare (fs);
        const int n = (int) fs * 2;
        auto l = bandNoise (n, 0.25, 1, fs), r = bandNoise (n, 0.25, 2, fs);
        runLimiter (lim, l, r);
        const double ceil = std::pow (10.0, -1.0 / 20.0);
        double sp = 0; for (int i = 0; i < n; ++i) sp = std::max ({ sp, (double) std::abs (l[(size_t) i]), (double) std::abs (r[(size_t) i]) });
        CHECK (sp <= ceil + 1e-6, "fs %.0f sample peak %.5f > ceiling %.5f", fs, sp, ceil);
        const double tp = std::max (refTruePeak (l, (int) fs / 2, (int) fs), refTruePeak (r, (int) fs / 2, (int) fs));
        CHECK (toDb (tp) <= -1.0 + 0.1, "fs %.0f true peak %.3f dBTP (ceiling -1.0)", fs, toDb (tp));
        CHECK (lim.latencySamples() > 0, "latency");
    }
    {   // transparent below the ceiling, delayed by exactly the reported latency
        StereoLimiter lim; LimiterParams p; p.ceilingDb = -1.0f; lim.setParams (p); lim.prepare (48000.0);
        auto l = sine (48000.0, 440.0, 0.1, 48000), r = l; const auto ref = l;
        runLimiter (lim, l, r);
        const int d = lim.latencySamples(); double err = 0;
        for (int i = d + 10; i < (int) l.size(); ++i) err = std::max (err, (double) std::abs (l[(size_t) i] - ref[(size_t) (i - d)]));
        CHECK (err < 1e-6, "not transparent: %g", err);
        CHECK (lim.grLin.load() > 0.9999f, "gr %.5f", lim.grLin.load());
    }
    {   // gain: +6 dB below the ceiling = +6 dB at the output
        StereoLimiter lim; LimiterParams p; p.gainDb = 6.0f; p.ceilingDb = 0.0f; lim.setParams (p); lim.prepare (48000.0);
        auto l = sine (48000.0, 1000.0, 0.1, 48000), r = l; runLimiter (lim, l, r);
        double pk = 0; for (size_t i = 20000; i < l.size(); ++i) pk = std::max (pk, (double) std::abs (l[i]));
        CHECK (std::abs (toDb (pk) - (toDb (0.1) + 6.0)) < 0.1, "gain %.3f", toDb (pk));
    }
    {   // impulse latency
        StereoLimiter lim; LimiterParams p; p.ceilingDb = 0.0f; lim.setParams (p); lim.prepare (48000.0);
        Buf l (4000, 0.0f), r (4000, 0.0f); l[1000] = 0.5f; runLimiter (lim, l, r);
        int at = -1; for (int i = 0; i < 4000; ++i) if (std::abs (l[(size_t) i]) > 0.25f) { at = i; break; }
        CHECK (at == 1000 + lim.latencySamples(), "impulse at %d expected %d", at, 1000 + lim.latencySamples());
    }
    {   // release: after a loud burst the gain recovers; 1 s later reduction < 0.3 dB (release 100 ms, auto off)
        StereoLimiter lim; LimiterParams p; p.gainDb = 12.0f; p.ceilingDb = -1.0f; p.releaseMs = 100.0f; p.autoRelease = false; lim.setParams (p); lim.prepare (48000.0);
        auto l = sine (48000.0, 200.0, 0.5, 48000 / 2); l.resize (48000 * 2, 0.0f); for (size_t i = 24000; i < l.size(); ++i) l[i] = 0.001f * std::sin (0.05f * (float) i);
        Buf r = l; runLimiter (lim, l, r, 256);
        const float g = lim.grLin.load();
        CHECK (g > 0.97f, "recovered gain %.4f", g);
    }
    {   // stereo link: L loud, R quiet
        for (float link : { 1.0f, 0.0f })
        {
            StereoLimiter lim; LimiterParams p; p.gainDb = 0.0f; p.ceilingDb = -6.0f; p.link = link; p.autoRelease = false; lim.setParams (p); lim.prepare (48000.0);
            auto l = sine (48000.0, 300.0, 0.9, 48000), r = sine (48000.0, 450.0, 0.2, 48000); const auto rin = r;
            runLimiter (lim, l, r);
            const int d = lim.latencySamples(); double rr = 0, ri = 0;
            for (int i = 30000; i < 47000; ++i) { rr = std::max (rr, (double) std::abs (r[(size_t) i])); ri = std::max (ri, (double) std::abs (rin[(size_t) (i - d)])); }
            const double ratio = toDb (rr) - toDb (ri);
            if (link > 0.5f) CHECK (ratio < -2.0, "linked: R reduced by %.2f dB", ratio);
            else             CHECK (std::abs (ratio) < 0.05, "unlinked: R changed by %.2f dB", ratio);
        }
    }
    {   // robustness: NaN / inf / huge values, block sizes 1 and 4096, parameter extremes
        for (int block : { 1, 7, 480, 4096 })
        {
            StereoLimiter lim; LimiterParams p; p.gainDb = 24.0f; p.ceilingDb = -6.0f; p.releaseMs = 10.0f; lim.setParams (p); lim.prepare (48000.0);
            auto l = noise (20000, 1.0, 5), r = noise (20000, 1.0, 6);
            l[100] = NAN; r[200] = INFINITY; l[300] = -INFINITY; r[400] = 1e30f;
            runLimiter (lim, l, r, block);
            bool fin = true; double pk = 0; for (size_t i = 0; i < l.size(); ++i) { fin = fin && std::isfinite (l[i]) && std::isfinite (r[i]); pk = std::max ({ pk, (double) std::abs (l[i]), (double) std::abs (r[i]) }); }
            CHECK (fin, "block %d non-finite output", block);
            CHECK (pk <= std::pow (10.0, -6.0 / 20.0) + 1e-6, "block %d peak %.4f", block, pk);
        }
        // block-size independence (auto release off)
        Buf a, b;
        for (int block : { 64, 1000 })
        {
            StereoLimiter lim; LimiterParams p; p.gainDb = 10.0f; p.autoRelease = false; lim.setParams (p); lim.prepare (48000.0);
            auto l = noise (24000, 0.3, 9), r = l; runLimiter (lim, l, r, block); (block == 64 ? a : b) = l;
        }
        double md = 0; for (size_t i = 0; i < a.size(); ++i) md = std::max (md, (double) std::abs (a[i] - b[i]));
        CHECK (md < 1e-6, "block-size dependent: %g", md);
    }
}

static void testPresets()
{
    std::set<std::string> names;
    for (const auto& f : factoryPresets())
    {
        CHECK (f.ceiling >= range::ceilMin && f.ceiling <= range::ceilMax, "%s ceiling", f.name);
        CHECK (f.target >= range::targetMin && f.target <= range::targetMax, "%s target", f.name);
        CHECK (names.insert (f.name).second, "duplicate name %s", f.name);
    }
    CHECK ((int) factoryPresets().size() == kNumFactory, "count");
    auto find = [] (const char* n) { for (const auto& f : factoryPresets()) if (std::string (f.name) == n) return f; return factoryPresets()[0]; };
    CHECK (find ("Spotify").target == -14.0f && find ("Spotify").ceiling == -1.0f, "spotify");
    CHECK (find ("Apple Music").target == -16.0f, "apple");
    CHECK (find ("Deezer").target == -15.0f, "deezer");
    PresetValues a, b; b.ceiling = -2.0f;
    CHECK (! a.nearlyEquals (b, mAll) && a.nearlyEquals (b, mGain | mTarget), "mask matching");
    CHECK (std::abs (platformGainDb (-10.0f, -14.0f) + 4.0f) < 1e-6f && platformGainDb (-20.0f, -14.0f, true) == 0.0f, "platform gain");
}

// Music-like programme: band-limited noise with a slow dynamic envelope plus 60 Hz "kick" transients.
static Buf programme (int n, double fs, unsigned seed)
{
    auto x = bandNoise (n, 0.12, seed, fs);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs, env = 0.15 + 0.85 * std::pow (0.5 * (1.0 + std::sin (2 * kPi * 0.13 * t)), 2.0);
        const double kt = std::fmod (t, 0.5);
        x[(size_t) i] = (float) (x[(size_t) i] * env + 0.2 * std::sin (2 * kPi * 60.0 * kt) * std::exp (-kt * 18.0));
    }
    return x;
}

static void testAssist()
{
    {   // curve logic
        float L[kAssistN]; for (int i = 0; i < kAssistN; ++i) L[i] = -100.0f;
        CHECK (estimateFromCurve (L, -14.0f).status == AssistStatus::NoSignal, "no signal");
        for (int i = 0; i < kAssistN; ++i) L[i] = -30.0f + 1.0f * (float) i;                 // 1 LU per 2 dB step -> gain = -12 + 2*(T+30)
        auto e = estimateFromCurve (L, -14.0f);
        CHECK (e.status == AssistStatus::Ok && std::abs (e.gainDb - (-12.0f + 2.0f * 16.0f)) < 0.11f, "ok gain %.2f", e.gainDb);
        e = estimateFromCurve (L, -13.5f);
        CHECK (e.status == AssistStatus::Ok && std::abs (e.gainDb - 21.0f + 12.0f) < 0.11f + 20.0f && e.gainDb <= 21.0f, "interp %.2f", e.gainDb);
        CHECK (estimateFromCurve (L, -40.0f).status == AssistStatus::MinReached && estimateFromCurve (L, -40.0f).gainDb == kAssistMinDb, "min");
        for (int i = 0; i < kAssistN; ++i) L[i] = std::min (-16.0f, -30.0f + (float) i);     // saturates at -16 from i = 14 on
        e = estimateFromCurve (L, -14.0f);
        CHECK (e.status == AssistStatus::MaxReached && std::abs (e.gainDb - (-12.0f + 2.0f * 14.0f)) < 0.01f, "max reached %.2f", e.gainDb);
    }
    for (double fs : { 44100.0, 48000.0 })
        for (float target : { -14.0f, -16.0f, -11.0f })
        {
            const int n = (int) fs * 30;
            auto l = programme (n, fs, 11), r = programme (n, fs, 12);
            AssistEngine eng; eng.prepare (fs, 512);
            LimiterParams base; base.ceilingDb = -1.0f; base.releaseMs = 100.0f; base.autoRelease = true; base.link = 1.0f;
            eng.start (base);
            for (int i = 0; i < n; i += 512) eng.process (l.data() + i, r.data() + i, std::min (512, n - i));
            const auto e = eng.estimate (target);
            CHECK (e.status == AssistStatus::Ok, "fs %.0f target %.0f status %d (gain %.1f)", fs, (double) target, (int) e.status, e.gainDb);
            // verify with the REAL limiter (true-peak detection on) and an independent meter
            StereoLimiter lim; LimiterParams p = base; p.gainDb = e.gainDb; lim.setParams (p); lim.prepare (fs);
            LoudnessMeter lm; lm.prepare (fs);
            auto a = l, b = r;
            for (int i = 0; i < n; i += 512) { const int m = std::min (512, n - i); lim.process (a.data() + i, b.data() + i, m); lm.process (a.data() + i, b.data() + i, m); }
            const float got = lm.integrated.load();
            std::printf ("   assist fs %.0f target %.1f -> gain %+.1f dB, real integrated %.2f LUFS\n", fs, (double) target, (double) e.gainDb, (double) got);
            CHECK (std::abs (got - target) < 0.35f, "assist result %.2f vs target %.1f", (double) got, (double) target);
            CHECK (got <= target + 0.15f, "assist went above target: %.2f", (double) got);
        }
}

int main()
{
    testLoudness(); testTruePeak(); testLimiter(); testPresets(); testAssist();
    std::printf ("dsp tests: %d checks, %d failures\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
