#include "expand.h"
#include <cstdio>

int main()
{
    using namespace riptide;
    std::puts("inline constexpr unsigned char pitches[] = {");
    auto write = [](ChordNotes c)
    {
        expand(c);
        if (c.count != 8 || c.note[0] < 0)
            std::abort();
        std::printf("%d,", c.note[0] | (c.hasBass ? 128 : 0));
        for (int j = 1; j < 8; ++j)
            std::printf("%d,", c.note[j]);
        std::puts("");
    };
    for (int i = 0; i < allProgressionCount; ++i)
        for (int key = 0; key < 12; ++key)
            for (int slot = 0; slot < padSlots; ++slot)
                write(padChord(i, Voicing::open, key, slot));
    for (int mood = 1; mood <= moodCount; ++mood)
        for (int shift = -12; shift <= 12; ++shift)
            for (int slot = 0; slot < padSlots; ++slot)
                write(performanceChord(0, 0, 0, slot, mood, shift));
    std::puts("};");
}
