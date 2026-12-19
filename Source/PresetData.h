// Limitify by Creative Audio Tools - preset values and the factory platform presets (JUCE-free).
//
// Platform presets set only CEILING (true-peak limit) and TARGET (loudness the platform normalises to, LUFS integrated);
// GAIN, RELEASE, LINK and the switches stay as the producer set them. User presets (.catlmf) store every control.
//
// Figures: Spotify and SoundCloud publish theirs; Apple Music, YouTube, Tidal, Amazon Music and Deezer do not publish an official
// number, the values below are the ones widely measured/reported by the industry (checked December 2026). They are starting points:
// both knobs stay editable.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace lmf
{
namespace range
{
    inline constexpr float gainMin = -12.0f, gainMax = 24.0f, gainDef = 0.0f;
    inline constexpr float ceilMin = -6.0f, ceilMax = 0.0f, ceilDef = -1.0f;
    inline constexpr float relMin = 10.0f, relMax = 1000.0f, relDef = 100.0f;
    inline constexpr float linkMin = 0.0f, linkMax = 100.0f, linkDef = 100.0f;
    inline constexpr float targetMin = -24.0f, targetMax = -6.0f, targetDef = -14.0f;
}

enum PresetMask : int { mGain = 1, mCeiling = 2, mRelease = 4, mLink = 8, mTarget = 16, mAuto = 32, mTruePeak = 64,
                        mPlatform = mCeiling | mTarget, mAll = 127 };

struct PresetValues
{
    float gain = range::gainDef, ceiling = range::ceilDef, release = range::relDef, link = range::linkDef,
          target = range::targetDef, autoRelease = 1.0f, truePeak = 1.0f;

    bool nearlyEquals (const PresetValues& o, int mask = mAll, float tol = 0.06f) const
    {
        return (! (mask & mGain) || closeTo (gain, o.gain, tol)) && (! (mask & mCeiling) || closeTo (ceiling, o.ceiling, tol))
            && (! (mask & mRelease) || closeTo (release, o.release, 0.6f)) && (! (mask & mLink) || closeTo (link, o.link, 0.6f))
            && (! (mask & mTarget) || closeTo (target, o.target, tol)) && (! (mask & mAuto) || closeTo (autoRelease, o.autoRelease, 0.5f))
            && (! (mask & mTruePeak) || closeTo (truePeak, o.truePeak, 0.5f));
    }
private:
    static bool closeTo (float a, float b, float t) { return std::abs (a - b) <= t; }
};

enum class Group { Default, Streaming, Stores, Broadcast };

struct FactoryPreset { const char* name; Group group; float ceiling; float target; };

inline constexpr int kNumFactory = 17;
inline const std::array<FactoryPreset, kNumFactory>& factoryPresets()
{
    static const std::array<FactoryPreset, kNumFactory> list { {
        { "Default (-14 LUFS / -1 dBTP)", Group::Default,   -1.0f, -14.0f },
        // Streaming
        { "Spotify",                      Group::Streaming, -1.0f, -14.0f },
        { "Spotify Loud",                 Group::Streaming, -2.0f, -11.0f },
        { "Apple Music",                  Group::Streaming, -1.0f, -16.0f },
        { "YouTube / YouTube Music",      Group::Streaming, -1.0f, -14.0f },
        { "Amazon Music",                 Group::Streaming, -1.0f, -14.0f },
        { "Deezer",                       Group::Streaming, -1.0f, -15.0f },
        { "Tidal",                        Group::Streaming, -1.0f, -14.0f },
        { "SoundCloud",                   Group::Streaming, -1.0f, -14.0f },
        // Download stores / physical
        { "Apple Digital Masters",        Group::Stores,    -1.0f, -16.0f },
        { "Bandcamp / Beatport",          Group::Stores,    -1.0f,  -9.0f },
        { "Qobuz / Hi-Res download",      Group::Stores,    -1.0f, -14.0f },
        { "CD (Red Book)",                Group::Stores,    -0.3f,  -9.0f },
        // Broadcast / other
        { "Podcast",                      Group::Broadcast, -1.0f, -16.0f },
        { "TV / Radio EBU R128",          Group::Broadcast, -1.0f, -23.0f },
        { "TV ATSC A/85",                 Group::Broadcast, -2.0f, -24.0f },
        { "Club / DJ",                    Group::Broadcast, -0.5f,  -8.0f },
    } };
    return list;
}

inline const char* groupTitle (Group g)
{
    switch (g)
    {
        case Group::Streaming: return "Streaming";
        case Group::Stores:    return "Stores & download";
        case Group::Broadcast: return "Broadcast & other";
        case Group::Default:   break;
    }
    return "";
}

// Loudness change a normalising platform applies to a master measured at 'measuredLufs' (positive = turned up).
// downOnly platforms (YouTube, Spotify in a few cases) never raise a quiet master.
inline float platformGainDb (float measuredLufs, float targetLufs, bool downOnly = false)
{
    const float g = targetLufs - measuredLufs;
    return downOnly ? std::min (0.0f, g) : g;
}
} // namespace lmf
