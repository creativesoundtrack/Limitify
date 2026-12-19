// Limitify by Creative Audio Tools - the .catlmf user preset file (plain-text JSON, one preset per file).
//   { "format": "catlmf", "version": 1, "plugin": "Limitify", "name": "My Master",
//     "gain": 6.0, "ceiling": -1.0, "release": 100.0, "link": 100.0, "target": -14.0, "auto": 1, "truepeak": 1 }
#pragma once

#include "PresetData.h"
#include <juce_core/juce_core.h>

namespace lmf::presetfile
{
inline constexpr const char* extension = ".catlmf";
inline constexpr const char* wildcard = "*.catlmf";

inline juce::File userFolder()
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    d = d.getChildFile ("Application Support");
   #endif
    return d.getChildFile ("Creative Audio Tools").getChildFile ("Limitify").getChildFile ("Presets");
}

inline juce::Array<juce::File> userPresets()
{
    juce::Array<juce::File> files;
    auto dir = userFolder();
    if (dir.isDirectory())
        files = dir.findChildFiles (juce::File::findFiles, false, wildcard);
    files.sort();
    return files;
}

inline bool write (const juce::File& file, const PresetValues& v, const juce::String& name)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("format", "catlmf");
    o->setProperty ("version", 1);
    o->setProperty ("plugin", "Limitify");
    o->setProperty ("name", name);
    o->setProperty ("gain", (double) v.gain);
    o->setProperty ("ceiling", (double) v.ceiling);
    o->setProperty ("release", (double) v.release);
    o->setProperty ("link", (double) v.link);
    o->setProperty ("target", (double) v.target);
    o->setProperty ("auto", v.autoRelease > 0.5f ? 1 : 0);
    o->setProperty ("truepeak", v.truePeak > 0.5f ? 1 : 0);
    file.getParentDirectory().createDirectory();
    return file.replaceWithText (juce::JSON::toString (juce::var (o)), false, false, "\n");
}

// Returns an empty string on success, otherwise a short error message. Out-of-range numbers are clamped.
inline juce::String read (const juce::File& file, PresetValues& out, juce::String& name)
{
    if (! file.existsAsFile())
        return "File not found.";
    if (file.getSize() > 64 * 1024)
        return "This is not a Limitify preset (file too large).";

    juce::var root;
    if (juce::JSON::parse (file.loadFileAsString(), root).failed() || ! root.isObject())
        return "This is not a valid .catlmf preset.";
    if (root.getProperty ("format", {}).toString() != "catlmf")
        return "This is not a Limitify preset.";
    if ((int) root.getProperty ("version", 0) < 1)
        return "Unsupported preset version.";

    auto num = [&root] (const char* key, float lo, float hi, float& dst) {
        const auto v = root.getProperty (key, {});
        if (! (v.isDouble() || v.isInt() || v.isInt64() || v.isBool()))
            return false;
        const double d = (double) v;
        if (! std::isfinite (d))
            return false;
        dst = juce::jlimit (lo, hi, (float) d);
        return true;
    };
    PresetValues p;
    if (! (num ("gain", range::gainMin, range::gainMax, p.gain) && num ("ceiling", range::ceilMin, range::ceilMax, p.ceiling)
           && num ("release", range::relMin, range::relMax, p.release) && num ("link", range::linkMin, range::linkMax, p.link)
           && num ("target", range::targetMin, range::targetMax, p.target) && num ("auto", 0.0f, 1.0f, p.autoRelease)
           && num ("truepeak", 0.0f, 1.0f, p.truePeak)))
        return "The preset is missing one of Gain, Ceiling, Release, Link, Target, Auto, True Peak.";

    out = p;
    name = root.getProperty ("name", {}).toString().trim().substring (0, 60);
    if (name.isEmpty())
        name = file.getFileNameWithoutExtension();
    return {};
}
} // namespace lmf::presetfile
