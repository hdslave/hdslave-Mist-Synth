#pragma once
#include "voicings.h"

namespace riptide
{
inline int progression(const float* p)
{
    return p[bank] == 1 ? int(p[factorySet]) : factoryBank::progressionCount + int(p[original]);
}

// Eight MIDI pitches per pad, with the bass flag packed in the first byte.
namespace trance
{
#include "trance.inc"
constexpr size_t progressionRows = allProgressionCount * 12;
static_assert(sizeof(pitches) == (progressionRows + moodCount * 25) * padSlots * 8);
} // namespace trance
inline ChordNotes chord(const float* p, int slot)
{
    const int style = int(p[voicing]);
    const bool isMood = p[bank] == 2;
    if (isMood ? p[moodVoicing] == 0 : style != 6)
        return performanceChord(progression(p), style, int(p[key]), slot, isMood ? int(p[mood]) + 1 : 0,
                                int(p[shift]));
    size_t row = isMood ? trance::progressionRows + int(p[mood]) * 25 + (12 + int(p[shift]))
                        : progression(p) * 12 + int(p[key]);
    const auto* bytes = trance::pitches + (row * padSlots + std::clamp(slot, 0, padSlots - 1)) * 8;
    ChordNotes c{};
    c.count = 8;
    c.hasBass = bytes[0] & 128;
    std::memcpy(c.note, bytes, 8);
    c.note[0] &= 127;
    return c;
}

inline void padName(const float* p, int i, char* text, size_t n)
{
    if (p[mode])
    {
        const int note = 60 + i + 12 * int(p[octave]);
        std::snprintf(text, n, "%s%d", keyChoices[note % 12], note / 12 - 1);
    }
    else if (p[bank] == 2)
    {
        const auto& c = moodPads[int(p[mood])][i];
        std::snprintf(text, n, "%s%s%s%s", moodPitchName(c.root, int(p[shift])), c.quality, *c.slashBass ? "/" : "",
                      moodPitchName(c.slashBass, int(p[shift])));
    }
    else
    {
        int index = progression(p);
        chordText(parsedProgressions()[index].chords[i % 8], int(p[key]), progressionMinor(index), text, n);
    }
}
} // namespace riptide
