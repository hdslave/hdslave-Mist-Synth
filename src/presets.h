#pragma once
#include "params.h"

namespace mist
{
struct Edit
{
    Id id;
    float value;
};
struct Preset
{
    const char *key, *name;
    Edit settings[26];
};
inline constexpr Preset presetTable[] = {
    {"blue-hour", "Blue Hour", {}},
    {"ion-trail",
     "Ion Trail",
     {{arp, 3},
      {arpDiv, 2},
      {arpRange, 2},
      {arpWidth, 46},
      {decay, 115},
      {sustain, 26},
      {release, 135},
      {depth, 0},
      {cutoff, 44},
      {contour, 49},
      {resonance, 39},
      {fall, 153},
      {echo, 53},
      {feedback, 61},
      {reverb, 23},
      {pump, 40},
      {volume, 93}}},
    {"night-drive",
     "Night Drive",
     {{pattern, 1},
      {width, 94},
      {pump, 45},
      {bounce, 4},
      {sub, 46},
      {subWave, 1},
      {filter, 1},
      {cutoff, 57},
      {resonance, 16},
      {contour, 30},
      {detune, 38},
      {tone1, 21},
      {phaseMix, 26},
      {reverb, 9},
      {echo, 14}}},
    {"prism",
     "Prism Steps",
     {{arp, 4},
      {arpRange, 2},
      {arpSwing, 14},
      {arpWidth, 52},
      {accent, 51},
      {release, 240},
      {pattern, 2},
      {division, 5},
      {width, 82},
      {depth, 46},
      {bounce, 58},
      {cutoff, 59},
      {resonance, 35},
      {contour, 30},
      {echo, 46},
      {reverb, 35},
      {shimmer, 24},
      {volume, 89}}},
    {"white-caps", "White Caps", {{arp, 7},     {arpWidth, 42}, {arpDiv, 3},    {pattern, 3},  {depth, 0},
                                  {decay, 85},  {sustain, 20},  {release, 65},  {cutoff, 43},  {contour, 51},
                                  {fall, 98},   {resonance, 15}, {detune, 70},  {echoTime, 5}, {feedback, 60},
                                  {echo, 40},   {volume, 95}}},
    {"open-sky",
     "Open Sky",
     {{depth, 0},
      {pump, 14},
      {bounce, 0},
      {attack, 530},
      {release, 1800},
      {cutoff, 60},
      {detune, 67},
      {sweep, 1300},
      {fall, 2400},
      {reverb, 40},
      {tail, 6},
      {shimmer, 12},
      {phaseMix, 28},
      {chorus, 43},
      {tone1, 15},
      {speed1, 13}}},
    {"sundown",
     "Sundown",
     {{pattern, 4},
      {division, 3},
      {width, 82},
      {steps, 12},
      {target, 2},
      {edge, 12},
      {pump, 45},
      {cutoff, 65},
      {tone1, 26},
      {phaseMix, 38},
      {phaseRate, 11},
      {reverb, 27},
      {echoTime, 3},
      {echo, 43},
      {feedback, 48}}},
    {"static-rush",
     "Static Rush",
     {{pattern, 2},
      {division, 0},
      {width, 52},
      {depth, 100},
      {edge, 2},
      {bounce, 68},
      {detune, 63},
      {cutoff, 72},
      {filter, 2},
      {resonance, 33},
      {phaseMix, 24},
      {echoTime, 4},
      {reverb, 23},
      {volume, 100}}},
    {"aerial",
     "Aerial",
     {{arp, 6},
      {arpDiv, 5},
      {arpWidth, 40},
      {pattern, 6},
      {depth, 51},
      {width, 95},
      {release, 320},
      {sub, 32},
      {subWave, 2},
      {cutoff, 43},
      {contour, 38},
      {fall, 143},
      {echo, 54},
      {feedback, 55},
      {reverb, 31},
      {volume, 91}}},
    {"laser",
     "Laser Lines",
     {{arp, 2},
      {arpRange, 2},
      {arpDiv, 1},
      {arpWidth, 84},
      {release, 52},
      {cutoff, 54},
      {contour, 47},
      {fall, 82},
      {resonance, 42},
      {pattern, 2},
      {depth, 0},
      {detune, 29},
      {mix, 35},
      {echo, 35},
      {echoTime, 3},
      {volume, 98}}},
    {"tidepool",
     "Tidepool",
     {{pattern, 5},
      {depth, 83},
      {target, 1},
      {width, 98},
      {edge, 25},
      {bounce, 49},
      {phaseMix, 52},
      {echo, 41},
      {reverb, 38},
      {pump, 56},
      {filter, 1},
      {resonance, 27},
      {sweep, 300},
      {tone1, 20}}},
    {"skyline",
     "Skyline Lead",
     {{depth, 0},
      {bounce, 0},
      {pump, 18},
      {detune, 72},
      {spread, 98},
      {sub, 32},
      {cutoff, 80},
      {tone1, 3},
      {pitch2, 9},
      {speed2, 3},
      {echo, 38},
      {reverb, 23},
      {chorus, 21},
      {volume, 52}}},
    {"hollow-core",
     "Hollow Core",
     {{morph, 100},
      {detune, 24},
      {spread, 54},
      {sub, 40},
      {subWave, 1},
      {cutoff, 47},
      {contour, 39},
      {sustain, 58},
      {fall, 180},
      {release, 135},
      {pattern, 1},
      {width, 87},
      {depth, 73},
      {pump, 21},
      {bounce, 0},
      {echo, 8},
      {reverb, 6}}},
    {"glass-current", "Glass Current", {{morph, 27},  {detune, 68}, {layout, 1},   {spread, 94},  {depth, 0},
                                        {pump, 0},    {bounce, 0},  {cutoff, 62},  {attack, 180}, {release, 1350},
                                        {sweep, 980}, {fall, 1800}, {shimmer, 10}, {reverb, 36},  {echo, 25},
                                        {tail, 5},    {speed1, 13}, {morph1, 26},  {speed2, 11},  {detune2, -15}}},
    {"wire-bloom",
     "Wire Bloom",
     {{morph, 52},
      {detune, 31},
      {layout, 1},
      {fmRate, 220},
      {fmDepth, 93},
      {arp, 4},
      {arpRange, 2},
      {arpWidth, 53},
      {depth, 0},
      {cutoff, 55},
      {contour, 33},
      {decay, 146},
      {sustain, 24},
      {release, 120},
      {echo, 37},
      {feedback, 48},
      {reverb, 18}}},
    {"polar-light",
     "Polar Light",
     {{morph, 78},
      {detune, 53},
      {spread, 99},
      {layout, 1},
      {speed1, 10},
      {detune1, 18},
      {speed2, 12},
      {morph2, -21},
      {cutoff, 76},
      {pattern, 3},
      {bounce, 32},
      {chorus, 29},
      {attack, 35},
      {release, 460},
      {echo, 28},
      {reverb, 28}}}};
constexpr int presetCount = int(std::size(presetTable));
inline const Preset* findPreset(const char* k)
{
    if (k)
        for (auto& s : presetTable)
            if (!std::strcmp(s.key, k))
                return &s;
    return nullptr;
}
inline constexpr void settingsOf(const Preset& s, float* p, unsigned first, unsigned end)
{
    for (unsigned i = first; i < end; ++i)
        p[i] = paramTable[i].def;
    for (auto& e : s.settings)
        if (e.id >= first && e.id < end)
            p[e.id] = e.value;
}
// What a host's preset loads: the gate, the pulse, the arp and the tone.
inline constexpr void presetValuesOf(const Preset& s, float* p)
{
    settingsOf(s, p, pattern, paramCount);
}
// What the selector and the sound list load: SAW to SPACE, SHAPE and MOD. The chords, the playing, the gate, the
// pulse and the arp stay as the player set them up.
inline constexpr bool toneParam(unsigned id)
{
    return (id >= detune && id < step0) || (id >= morph && id < paramCount);
}
template <class T> inline bool sameTone(const float* a, const T* b)
{
    return std::equal(a + detune, a + step0, b + detune) && std::equal(a + morph, a + paramCount, b + morph);
}
inline void toneOf(const Preset& s, float* p)
{
    settingsOf(s, p, detune, step0);
    settingsOf(s, p, morph, paramCount);
}

// Expand the factory settings once, so comparing or painting tones needs no temporary patches.
inline constexpr auto factoryPatches = []
{
    std::array<Patch, presetCount> patches{};
    for (int i = 0; i < presetCount; ++i)
        presetValuesOf(presetTable[i], patches[i].data());
    return patches;
}();

inline int matchingTone(const float* values)
{
    for (int i = 0; i < presetCount; ++i)
    {
        const auto& patch = factoryPatches[i];
        if (sameTone(patch.data(), values))
            return i;
    }
    return -1;
}
} // namespace mist
