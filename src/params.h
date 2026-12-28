#pragma once
#include "progressions.h"
#include "mood_data.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

namespace mist
{
inline constexpr const char* keyChoices[] = {"C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
inline constexpr const char* keyMinorChoices[] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B"};
namespace Voicing
{
enum : int
{
    neoSoul,
    open,
    close,
    air,
    quartal,
    rootless,
    count
};
}
inline constexpr const char* styles[] = {"Neo Soul", "Open", "Close", "Air", "Quartal", "Rootless", "Trance 8"};
inline constexpr const char* moodStyles[] = {"Original", "Trance 8"};
inline constexpr const char* banks[] = {"Original", "Factory", "Mood"};
inline constexpr const char* modes[] = {"Chords", "Keys"};
inline constexpr const char* onOff[] = {"Off", "On"};
inline constexpr const char* layouts[] = {"Classic", "Distributed"};
inline constexpr const char* subWaves[] = {"Saw", "Square", "Triangle"};
inline constexpr const char* filters[] = {"LP 12", "LP 24", "BP 12", "HP 12"};
inline constexpr const char* waves[] = {"Triangle", "Saw", "Square", "Random"};
inline constexpr const char* arpModes[] = {"Off", "Up", "Down", "Up Down", "Outside In", "Random", "Octave", "Chord"};
inline constexpr const char* divisions[] = {"1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8",    "1/4T",
                                            "1/8D", "1/4",   "1/4D", "1/2",  "1 bar", "2 bars", "4 bars"};
inline constexpr double beats[] = {.125, 1. / 6, .25, 1. / 3, .375, .5, 2. / 3, .75, 1, 1.5, 2, 4, 8, 16};
inline constexpr const char* destinations[] = {"Amp", "Filter", "Both"};
inline constexpr const char* grooves[] = {"Rush",  "Offbeat", "Strobe", "Trip Wire", "Afterglow",
                                          "Surge", "Skip",    "Hold",   "Custom"};
inline constexpr const char* rhythms[] = {"3032033030303302", "0033003300330033", "3333333333333333",
                                          "3003003030030030", "3310233033102303", "1233123312331233",
                                          "3023302030233023", "3330333033303300"};
enum Id : uint32_t
{
    bank,
    original,
    factorySet,
    mood,
    key,
    shift,
    voicing,
    moodVoicing,
    octave,
    mode,
    strum,
    human,
    bass,
    velocity,
    glide,
    latch,
    pattern,
    division,
    width,
    depth,
    swing,
    edge,
    steps,
    rotate,
    target,
    bounce,
    pump,
    rise,
    arp,
    arpDiv,
    arpRange,
    arpWidth,
    arpSwing,
    accent,
    detune,
    mix,
    spread,
    sub,
    subWave,
    volume,
    filter,
    cutoff,
    resonance,
    contour,
    tracking,
    sensitivity,
    attack,
    decay,
    sustain,
    release,
    sweep,
    fall,
    shape1,
    speed1,
    pitch1,
    tone1,
    amp1,
    pan1,
    shape2,
    speed2,
    pitch2,
    tone2,
    amp2,
    pan2,
    chorus,
    chorusRate,
    echo,
    echoTime,
    feedback,
    reverb,
    phaseMix,
    phaseRate,
    phaseFeedback,
    size,
    tail,
    shimmer,
    step0,
    // Preserve every gate step ID in projects from 0.6.6 and earlier.
    morph = step0 + 16,
    layout,
    fine,
    detune1,
    morph1,
    detune2,
    morph2,
    fmRate,
    fmDepth,
    paramCount
};
enum class Kind
{
    continuous,
    integer,
    choice
};
struct Param
{
    uint32_t id;
    const char *name, *module;
    float min, max, def;
    Kind kind;
    const char* suffix;
    const char* const* choices;
};
inline constexpr const char* stepNames[] = {"Gate 01", "Gate 02", "Gate 03", "Gate 04", "Gate 05", "Gate 06",
                                            "Gate 07", "Gate 08", "Gate 09", "Gate 10", "Gate 11", "Gate 12",
                                            "Gate 13", "Gate 14", "Gate 15", "Gate 16"};
inline constexpr auto paramTable = []
{
    std::array<Param, paramCount> t{};
    const char* m = "Chords";
    auto num = [&](uint32_t id, const char* name, float d, float lo = 0, float hi = 100, const char* suffix = "%",
                   Kind k = Kind::continuous) { t[id] = {id, name, m, lo, hi, d, k, suffix, nullptr}; };
    auto sel = [&](Id id, const char* name, int d, int n, const char* const* opts)
    { t[id] = {id, name, m, 0, float(n - 1), float(d), Kind::choice, "", opts}; };
    auto integer = [&](uint32_t id, const char* name, int d, int lo, int hi, const char* suffix = "")
    { num(id, name, d, lo, hi, suffix, Kind::integer); };
    sel(bank, "Bank", 2, 3, banks);
    sel(original, "Original", 0, progressionCount, progressionNameList.list);
    sel(factorySet, "Factory", 0, factoryBank::progressionCount, factoryBank::progressionNameList.list);
    sel(mood, "Mood", 0, moodCount, moodNames + 1);
    sel(key, "Key", 0, 12, keyChoices);
    integer(shift, "Transpose", 0, -12, 12, " st");
    sel(voicing, "Voicing", 6, 7, styles);
    sel(moodVoicing, "Voicing", 1, 2, moodStyles);
    integer(octave, "Octave", 0, -2, 2);
    sel(mode, "Mode", 0, 2, modes);
    m = "Play";
    num(strum, "Strum", 0, 0, 150, " ms");
    num(human, "Humanize", 0);
    num(bass, "Bass", 82);
    num(velocity, "Velocity", 60);
    num(glide, "Glide", 0, 0, 1500, " ms");
    sel(latch, "Latch", 0, 2, onOff);
    m = "Gate";
    sel(pattern, "Pattern", 0, 9, grooves);
    sel(division, "Rate", 2, 9, divisions);
    num(width, "Width", 71, 3, 100);
    num(depth, "Depth", 95);
    num(swing, "Swing", 0, 0, 70);
    num(edge, "Smooth", 4, 0.5, 60, " ms");
    m = "Pulse";
    integer(steps, "Steps", 16, 1, 16);
    integer(rotate, "Rotate", 0, 0, 15);
    sel(target, "Route", 0, 3, destinations);
    num(bounce, "Bounce", 21);
    num(pump, "Pump", 26);
    num(rise, "Recovery", 47, 5, 100);
    m = "Arp";
    sel(arp, "Mode", 0, 8, arpModes);
    sel(arpDiv, "Rate", 2, 9, divisions);
    integer(arpRange, "Octaves", 1, 1, 3);
    num(arpWidth, "Length", 70, 5, 100);
    num(arpSwing, "Swing", 0, 0, 70);
    num(accent, "Accent", 22);
    m = "Super Saw";
    num(detune, "Detune", 57);
    num(mix, "Mix", 77);
    num(spread, "Stereo", 80);
    num(sub, "Sub", 15);
    sel(subWave, "Sub Wave", 0, 3, subWaves);
    num(volume, "Volume", 73);
    m = "Filter";
    sel(filter, "Filter", 0, 4, filters);
    num(cutoff, "Cutoff", 73);
    num(resonance, "Resonance", 23);
    num(contour, "Envelope", 23, -100);
    num(tracking, "Key Track", 26);
    num(sensitivity, "Velocity", 11);
    m = "Envelope";
    num(attack, "Attack", 5, 1, 3000, " ms");
    num(decay, "Decay", 340, 4, 3000, " ms");
    num(sustain, "Sustain", 86);
    num(release, "Release", 215, 5, 5000, " ms");
    num(sweep, "VCF Attack", 2, 1, 3000, " ms");
    num(fall, "VCF Decay", 490, 4, 5000, " ms");
    m = "LFO 1";
    sel(shape1, "Shape", 0, 4, waves);
    sel(speed1, "Rate", 12, 14, divisions);
    num(pitch1, "Pitch", 0, -100, 100, " ct");
    num(tone1, "Filter", 13, -100);
    num(amp1, "Level", 0);
    num(pan1, "Pan", 0, -100);
    m = "LFO 2";
    sel(shape2, "Shape", 0, 4, waves);
    sel(speed2, "Rate", 4, 14, divisions);
    num(pitch2, "Pitch", 0, -100, 100, " ct");
    num(tone2, "Filter", 0, -100);
    num(amp2, "Level", 0);
    num(pan2, "Pan", 9, -100);
    m = "Echo";
    num(chorus, "Chorus", 29);
    sel(chorusRate, "Speed", 12, 14, divisions);
    num(echo, "Echo", 28);
    sel(echoTime, "Time", 7, 11, divisions);
    num(feedback, "Feedback", 46, 0, 93);
    num(reverb, "Reverb", 19, 0, 90);
    m = "Space";
    num(phaseMix, "Phaser", 0);
    sel(phaseRate, "Speed", 13, 14, divisions);
    num(phaseFeedback, "Feedback", 45);
    num(size, "Size", 68);
    num(tail, "Decay", 3, 0.3, 12, " s");
    num(shimmer, "Shimmer", 0);
    m = "User gate";
    for (int i = 0; i < 16; ++i)
        integer(step0 + i, stepNames[i], rhythms[0][i] - '0', 0, 3);
    m = "Oscillator";
    num(morph, "Shape", 0);
    sel(layout, "Layout", 0, 2, layouts);
    num(fine, "Fine", 0, -100, 100, " ct");
    m = "Oscillator modulation";
    num(detune1, "Detune 1", 0, -100);
    num(morph1, "Shape 1", 0, -100);
    num(detune2, "Detune 2", 0, -100);
    num(morph2, "Shape 2", 0, -100);
    num(fmRate, "FM Rate", 110, 20, 2000, " Hz");
    num(fmDepth, "FM Depth", 0, 0, 400, " Hz");
    return t;
}();
static_assert(step0 == 76 && morph == 92);
using Patch = std::array<float, paramCount>;
inline int paramIndex(uint32_t id)
{
    return id < paramCount ? int(id) : -1;
}
inline float clampParam(const Param& p, float v)
{
    if (!std::isfinite(v))
        return p.def;
    v = std::clamp(v, p.min, p.max);
    return p.kind == Kind::continuous ? v : std::round(v);
}
inline void formatParam(const Param& p, float v, char* text, size_t n)
{
    v = clampParam(p, v);
    if (p.choices)
        std::snprintf(text, n, "%s", p.choices[int(v)]);
    else
        std::snprintf(text, n, "%.*f%s", (p.id == tail || p.id == edge) ? 1 : 0, v, p.suffix);
}
inline bool parseParam(const Param& p, const char* s, float& v)
{
    if (p.choices)
        for (int i = 0; i <= int(p.max); ++i)
            if (!strcasecmp(s, p.choices[i]))
            {
                v = float(i);
                return true;
            }
    char* end = nullptr;
    float f = std::strtof(s, &end);
    if (end == s || !std::isfinite(f) || (*end && strcmp(end, p.suffix)))
        return false;
    v = clampParam(p, f);
    return true;
}
inline int grooveLevel(const float* p, int step)
{
    int pat = int(p[pattern]);
    return pat == 8 ? int(p[step0 + step]) : rhythms[pat][step] - '0';
}
struct Page
{
    const char* title;
    Id first;
};
inline constexpr Page pages[] = {{"GATE", pattern}, {"PULSE", steps},  {"ARP", arp},       {"PADS", bank},
                                 {"PLAY", strum},   {"SAW", detune},   {"FILTER", filter}, {"ENV", attack},
                                 {"LFO 1", shape1}, {"LFO 2", shape2}, {"ECHO", chorus},   {"SPACE", phaseMix},
                                 {"SHAPE", morph},  {"MOD", detune1}};
constexpr int tabCount = 12, shapePage = tabCount, modPage = shapePage + 1;
constexpr int pageCount = int(std::size(pages));
// Where a setting stands between its ends on the panel. Long times would crowd the short ones into a corner.
inline bool timed(Id id)
{
    return (id >= attack && id <= fall && id != sustain) || id == tail;
}
inline float spot(Id id, float v)
{
    const auto& p = paramTable[id];
    const float u = std::clamp((v - p.min) / (p.max - p.min), 0.f, 1.f);
    return timed(id) ? std::cbrt(u) : u;
}
inline float valueAt(Id id, float u)
{
    const auto& p = paramTable[id];
    u = std::clamp(u, 0.f, 1.f);
    const float v = p.min + (p.max - p.min) * (timed(id) ? u * u * u : u);
    // A finger cannot find the exact middle of a setting that runs both ways.
    return p.min < 0 && std::abs(v) < p.max * .03f ? 0 : v;
}
inline Id control(int page, int slot, int selectedBank)
{
    if (page == shapePage)
    {
        constexpr Id ids[] = {detune, morph, mix, spread, layout, fine};
        return ids[slot];
    }
    if (pages[page].first == bank)
    {
        const Id ids[] = {bank,
                          Id(original + selectedBank),
                          selectedBank == 2 ? shift : key,
                          selectedBank == 2 ? moodVoicing : voicing,
                          octave,
                          mode};
        return ids[slot];
    }
    return Id(pages[page].first + slot);
}
} // namespace mist
