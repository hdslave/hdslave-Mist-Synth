#pragma once
#include "presets.h"
#include "xy.h"
#include <sixteen/screen.h>
namespace mist
{
struct Screen
{
    static constexpr int header = 72;
    static constexpr int padRow = (190 - header) / 2;
    static constexpr int soundRow = (285 - header) / 3;
    static constexpr int pitch = 42;
    static constexpr int column(int step) { return (step < 8 ? 4 : 440) + (step % 8) * pitch; }
    static constexpr int stepAt(int x)
    {
        if (x < column(7) + pitch)
            return std::max(0, x - column(0)) / pitch;
        if (x >= column(8))
            return std::min(15, 8 + (x - column(8)) / pitch);
        return -1;
    }
    static constexpr int helpX = 320;
    static constexpr int previous = 484, sound = 532, next = 732;
    int page = 0, preset = 0, drag = -1, prevX = -1, prevY = -1;
    float dragValue = 0;
    bool pulled = false; // a drag of a stepped dial has left the reach of a tap
    bool list = false, help = false;
    bool modified = false;
    XY xy;
    int w = 780, h = 285;
    std::array<uint32_t, 780 * 285> pixels{};
    struct Damage
    {
        std::array<sixteen_screen_rect_t, SIXTEEN_SCREEN_MAX_DIRTY> rects;
        unsigned count = 0;
        void add(int x, int y, int width, int height);
    };
    // UI-only. Keep the newest contact and a fixed length of its wake.
    struct Ripple
    {
        struct Crest
        {
            int x, y, frame;
            uint32_t born;
        };
        static constexpr int limit = 6, spacing = 24;
        sixteen_screen_rect_t footprint{};
        struct Side
        {
            int x, y, light;
        };
        std::array<Side, limit> sides{};
        std::array<Crest, limit> crests{};
        int count = 0;
        int x = 0, y = 0, tipX = 0, tipY = 0;
        bool held = false, fresh = false, moved = false, trailing = false;

        void begin(int u, int v);
        void move(int u, int v);
        bool active() const { return fresh || moved || count; }
        bool advance(uint32_t now, Damage& damage);
        void paint(const Screen& screen, const sixteen_screen_surface_t& surface) const;
    };
    Damage draw(const float* params, int tempo, int step, int lamps, uint32_t pads, int cursor);

    uint32_t present(const sixteen_screen_surface_t& surface, bool force, sixteen_screen_rect_t* out,
                     uint32_t capacity, const Damage& changes) const;

  private:
    // The main thread keeps the last complete panel in pixels.
    Patch painted{};
    XY lastXY{};
    std::array<uint32_t, 29 * 29> underCursor{};
    int lastView = -2, lastPreset = -1, lastTempo = -1, lastLamps = -1, lastStep = -1, lastCursor = -1;
    uint32_t lastPads = 0;
};
} // namespace mist
