#pragma once
#include "params.h"

namespace mist
{
// A performance overlay, separate from the stored sound. Publish both
// axes together so the audio thread cannot observe a half-updated gesture.
struct XY
{
    enum Mode
    {
        both = 1,
        rhythm,
        tone
    };
    static constexpr int left = 120, top = 50, width = 660, height = 194, laneWidth = width / 6;
    static constexpr int rates[] = {8, 5, 3, 2, 1, 0};
    static constexpr Id targets[] = {arp, arpDiv, arpWidth, cutoff, detune};
    static constexpr int row = 58; // one of the four buttons beside the pad
    static constexpr int buttonX = 640, buttonWidth = 120;
    bool open = false, hold = false;
    Mode mode = both;
    uint32_t point = 0;

    static int x(uint32_t point) { return (point >> 2) & 1023; }
    static int y(uint32_t point) { return (point >> 12) & 255; }
    static int lane(uint32_t point) { return point >> 20; }

    void position(int u, int v, bool down)
    {
        int px = std::clamp(u - left, 0, width - 1);
        int py = std::clamp(v - top, 0, height - 1);
        int zone = px / laneWidth;
        // A small dead band at each tempo boundary prevents chatter. A
        // fresh touch and a jump over multiple lanes always land directly.
        if (!down && point)
        {
            int prev = lane(point);
            if (px >= prev * laneWidth - 7 && px < (prev + 1) * laneWidth + 7)
                zone = prev;
        }
        point = mode | (px << 2) | (py << 12) | (zone << 20);
    }
    static float value(uint32_t point, uint32_t id, float base)
    {
        int mode = point & 3;
        if (!mode)
            return base;
        if (mode != tone)
        {
            if (id == arp && !base)
                return 3; // Up Down while playing a patch with its arp off.
            if (id == arpDiv)
                return rates[lane(point)];
        }
        float up = float(height - 1 - y(point)) / (height - 1);
        if (mode == rhythm && id == arpWidth)
            return 8 + 92 * up;
        if (mode != rhythm && id == cutoff)
            return 18 + 82 * up;
        if (mode == tone && id == detune)
            return 100.f * x(point) / (width - 1);
        return base;
    }
};
} // namespace mist
