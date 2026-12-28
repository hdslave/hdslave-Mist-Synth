#pragma once
#include "presets.h"
#include "xy.h"
#include <sixteen/screen.h>
namespace mist
{
struct Screen
{
    // The host shows the tempo and the preset above the panel and the six knobs' names and values below it. In
    // between stand a slim header, the page's own controls and the tabs. One row under the controls holds the
    // waterline.
    static constexpr int header = 50, tabs = 244;
    static constexpr int body = tabs - header - 1;
    static constexpr int padRow = body / 2;
    static constexpr int toneRow = (285 - header) / 4;
    static constexpr int shapeX = 364, modX = 502;
    static constexpr int padWidth = 4 * 130;
    // A gate step: three level slots, one above the other, over its numbered key. Offsets from the header.
    static constexpr int slotTop = 16, slotPitch = 44, keyTop = 144;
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
    static constexpr int levelAt(int y) { return std::clamp((header + keyTop - 1 - y) / slotPitch + 1, 1, 3); }
    static constexpr int helpX = 740, helpWidth = 60;
    // The sound pages stand on six columns, one above each knob of the host. A column offers its choices as
    // keys, or belongs to a picture that follows a drag.
    static constexpr int cell = 130, viewTop = header + 3, viewHeight = body - 6;
    static constexpr int curveLeft = cell + 10, curveWidth = 370, curveTrack = viewTop + 38;
    static constexpr int envelopeTop = 72, envelopeHeight = 150, envelopeReach = 110;
    static constexpr int motionMiddle = viewTop + viewHeight / 2, motionReach = 72;
    static constexpr bool pictures(int page) { return page == 2 || page >= 5; }
    struct Choices
    {
        int columns = 0, rows = 0, count = 0;
        constexpr int across() const { return columns == 3 ? 42 : columns == 2 ? 63 : 124; }
        constexpr int down() const { return rows == 3 ? 63 : rows == 5 ? 38 : 48; }
        constexpr int wide() const { return columns == 3 ? 40 : columns == 2 ? 61 : 124; }
        constexpr int tall() const { return rows == 3 ? 60 : rows == 5 ? 35 : 43; }
    };
    static Choices choices(int page, int column);
    static int choiceAt(int page, int x, int y); // -1 on a column without keys, -2 beside the last key
    // The settings under a finger. The first follows both directions, or only one when a second takes the other.
    struct Pull
    {
        Id id, second = paramCount;
        float across = 150, up = 150; // pixels for the whole range, 0 where that direction does nothing
    };
    static Pull pull(int page, int x, int y, int selectedBank);
    int page = 0, drag = -1, second = -1, prevX = -1, prevY = -1;
    float dragValue = 0, across = 0, up = 0, spots[2]{};
    bool pulled = false; // a drag has left the reach of a tap
    bool list = false, help = false;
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
    // `latest` is the newest held pad's slot * 16 + the notes it plays. It stays after the release.
    Damage draw(const float* params, int step, int lamps, uint32_t pads, int cursor, int latest);

    uint32_t present(const sixteen_screen_surface_t& surface, bool force, sixteen_screen_rect_t* out,
                     uint32_t capacity, const Damage& changes) const;

  private:
    // The main thread keeps the last complete panel in pixels.
    Patch painted{};
    XY lastXY{};
    std::array<uint32_t, 29 * 29> underCursor{};
    int lastView = -2, lastTone = -1, lastNotes = 0, lastLamps = -1, lastStep = -1, lastCursor = -1;
    uint32_t lastPads = 0;
};
} // namespace mist
