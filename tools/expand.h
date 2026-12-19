#pragma once
#include "voicings.h"
namespace riptide
{
// Keep every chord tone. Add octave doublings in the holes between the hands,
// then extend the top. Avoid seconds against the original voicing where possible.
inline void expand(ChordNotes& c)
{
    const int originalCount = c.count;
    // Keep slash chords and inversions anchored. If a Mood chord starts high,
    // give it an octave foundation before filling the upper register.
    int floor = c.note[0];
    if (c.hasBass && floor >= 48 && c.count < 8)
    {
        floor -= 12;
        c.note[c.count++] = int8_t(floor);
    }
    while (c.count < 8)
    {
        int best = -1, score = -100000;
        for (int i = 0; i < originalCount; ++i)
        {
            for (int k = -5; k <= 6; ++k)
            {
                int n = c.note[i] + 12 * k;
                if (n < floor + 1 || n > 105)
                    continue;
                int gap = 127;
                for (int j = 0; j < c.count; ++j)
                    gap = std::min(gap, std::abs(n - c.note[j]));
                if (!gap)
                    continue;
                int rank =
                    std::min(gap, 7) * 5 - std::abs(n - 63) - (gap == 1 ? 35 : 0) - (n < 49 && gap < 5 ? 40 : 0);
                if (rank > score)
                {
                    score = rank;
                    best = n;
                }
            }
        }
        if (best < 0)
            break;
        c.note[c.count++] = int8_t(best);
    }
    for (int i = 1; i < c.count; ++i)
        for (int j = i; j > 0 && c.note[j] < c.note[j - 1]; --j)
            std::swap(c.note[j], c.note[j - 1]);
}
} // namespace riptide
