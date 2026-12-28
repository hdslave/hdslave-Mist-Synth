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
        tone,
        shape
    };
    static constexpr int left = 120, top = 50, width = 660, height = 194, laneWidth = width / 6;
    // Give the pearl a reachable centre at both ends, including on a scaled panel.
    static constexpr int insetX = 14, insetY = 34, travelY = height - 1 - 2 * insetY;
    static float padDetune(int x, int w)
    {
        const int travel = w - 1 - 2 * insetX;
        return 100.f * std::clamp(x - insetX, 0, travel) / travel;
    }
    static float padShape(int y) { return 100.f * std::clamp(height - 1 - insetY - y, 0, travelY) / travelY; }
    static constexpr int rates[] = {8, 5, 3, 2, 1, 0};
    static constexpr Id targets[] = {arp, arpDiv, arpWidth, cutoff, detune, morph};
    static constexpr int row = 47; // one of the five buttons beside the pad
    static constexpr int buttonX = 640, buttonWidth = 120;
    bool open = false, hold = false;
    Mode mode = both;
    uint32_t point = 0;

    static int x(uint32_t point) { return (point >> 3) & 1023; }
    static int y(uint32_t point) { return (point >> 13) & 255; }
    static int lane(uint32_t point) { return point >> 21; }

    void position(int u, int v, bool down)
    {
        int px = std::clamp(u - left, 0, width - 1);
        int py = std::clamp(v - top, 0, height - 1);
        // A finger can move within the label margins without changing
        // either value. Publish the same point and retain the wave drawing.
        if (mode == shape)
        {
            px = std::clamp(px, insetX, width - 1 - insetX);
            py = std::clamp(py, insetY, height - 1 - insetY);
        }
        int zone = px / laneWidth;
        // A small dead band at each tempo boundary prevents chatter. A
        // fresh touch and a jump over multiple lanes always land directly.
        if (mode >= tone)
            zone = 0; // Only the two rhythm modes have rate lanes.
        else if (!down && point)
        {
            int prev = lane(point);
            if (px >= prev * laneWidth - 7 && px < (prev + 1) * laneWidth + 7)
                zone = prev;
        }
        point = mode | (px << 3) | (py << 13) | (zone << 21);
    }
    static float value(uint32_t point, uint32_t id, float base)
    {
        int mode = point & 7;
        if (!mode)
            return base;
        if (mode == both || mode == rhythm)
        {
            if (id == arp && !base)
                return 3; // Up Down while playing a patch with its arp off.
            if (id == arpDiv)
                return rates[lane(point)];
        }
        float up = float(height - 1 - y(point)) / (height - 1);
        if (mode == rhythm && id == arpWidth)
            return 8 + 92 * up;
        if (mode == shape && id == morph)
            return padShape(y(point));
        if (mode == shape && id == detune)
            return padDetune(x(point), width);
        if ((mode == both || mode == tone) && id == cutoff)
            return 18 + 82 * up;
        if (mode == tone && id == detune)
            return 100.f * x(point) / (width - 1);
        return base;
    }
};
} // namespace mist
