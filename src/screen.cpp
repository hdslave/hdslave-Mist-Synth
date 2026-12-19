#include "screen.h"
#include "harmony.h"
#include "type.h"
#include <cctype>
#include <cmath>
#include <type_traits>

namespace riptide
{
namespace
{
using Color = uint32_t;
constexpr Color ink = 0x090627, white = 0xf8faff, ice = 0x76fff0, rose = 0xff7ddd, muted = 0x959bbe;
constexpr Color blend(Color a, Color b, int amt)
{
    unsigned rb = ((a & 0xff00ff) * (256 - amt) + (b & 0xff00ff) * amt) >> 8;
    unsigned g = ((a & 0xff00) * (256 - amt) + (b & 0xff00) * amt) >> 8;
    return (rb & 0xff00ff) | (g & 0xff00);
}
constexpr Color over(Color back, Color front)
{
    return (front >> 24) == 255 ? front : 0xff000000 | blend(back, front, front >> 24);
}
// Quiet the pool behind the controls, keeping the portal visible between banks.
constexpr Color shade(Color c)
{
    return 0xff000000 | (((c & 0xfefefe) >> 1) + 0x030520);
}
// Precompose the shadows and the clear gel, leaving only dial positions and
// indicator lights to paint on the UI thread.
constexpr auto logo = []
{
    std::array<Color, 244 * Screen::header> tile{};
    for (int y = 0; y < Screen::header; ++y)
        for (int x = 0; x < 244; ++x)
        {
            int amt = std::min(207, 128 + (244 - x) * 2);
            Color c = 0xff000000 | blend(art::pool[y][x], ink, amt);
            if (x >= 6 && x < 182 && y >= 3 && y < 65)
                c = over(c, art::title[y - 3][x - 6]);
            tile[y * 244 + x] = c;
        }
    return tile;
}();
template <int Index>
constexpr auto dial = []
{
    // One opaque strip per encoder. Include the pool and reflected rings
    // out to the edges, so restoring a dial needs no background pass.
    std::array<Color, 130 * 118> tile{};
    for (int y = 0; y < 118; ++y)
        for (int x = 0; x < 130; ++x)
        {
            Color c = shade(art::pool[y + Screen::header][x + 130 * Index]);
            if (y >= 78)
                c = over(c, art::ripples[y - 78][x]);
            if (x >= 13 && x < 117 && y >= 2 && y < 106)
                c = over(c, art::ring[y - 2][x - 13]);
            if (x >= 26 && x < 104 && y >= 15 && y < 93)
                c = over(c, art::drop[y - 15][x - 26]);
            tile[y * 130 + x] = c;
        }
    return tile;
}();
// The pink light changes the transparent corners of a key, but the
// opaque centre and its number never change during playback.
template <bool Live, bool On>
constexpr auto keyStrip = []
{
    const auto& lane = Live ? art::playing : art::lane;
    const auto& button = On ? art::stepOn : art::step;
    std::array<Color, 34 * Screen::pitch> result{};
    for (int y = 0; y < 34; ++y)
        for (int x = 0; x < Screen::pitch; ++x)
        {
            auto c = lane[y + 84][x];
            if (y < 31 && x >= 2 && x < 40)
                c = over(c, button[y][x - 2]);
            result[y * Screen::pitch + x] = c;
        }
    return result;
}();
struct Plate
{
    Color* pixels;
    void dot(int x, int y, Color c)
    {
        if (unsigned(x) < 780 && unsigned(y) < 285)
            pixels[y * 780 + x] = 0xff000000 | c;
    }
    void rect(int x, int y, int w, int h, Color c)
    {
        if (w <= 0 || h <= 0 || x >= 780 || x + w <= 0)
            return;
        for (int j = std::max(0, y); j < std::min(285, y + h); ++j)
            std::fill(pixels + j * 780 + std::max(0, x), pixels + j * 780 + std::min(780, x + w), 0xff000000 | c);
    }
    void gradient(int x, int y, int w, int h, Color a, Color b)
    {
        for (int i = 0; i < h; ++i)
            rect(x, y + i, w, 1, blend(a, b, i * 256 / h));
    }
    void text(int x, int y, const char* s, int size, Color c, int max = 780, int spacing = 0, bool left = false,
              bool body = false)
    {
        using namespace type;
        auto font = size == 12   ? font12
                    : size == 14 ? font14
                    : size == 16 ? font16
                    : size == 18 ? font18
                    : size == 21 ? font21
                                 : font24;
        if (body && size >= 16)
            font = size == 21 ? body21 : size == 18 ? body18 : body16;
        int w = -spacing;
        auto glyph = [&](char a) { return font[(a >= 32 && a <= 126 ? a : '?') - 32]; };
        for (auto* t = s; *t; ++t)
            w += glyph(*t).width + spacing;
        if (w > max && size > 12)
            return text(x, y, s, size == 24 ? 21 : size == 21 ? 18 : size - 2, c, max, 0, left, body);
        int pen = 0;
        for (auto* t = s; *t; ++t)
        {
            auto g = glyph(*t);
            for (int j = 0; j < size + 5; ++j)
                for (int i = 0; i < g.width + 2; ++i)
                {
                    int a = alpha[g.start + j * (g.width + 2) + i];
                    if (!a)
                        continue;
                    int xx = pen + i - 1 - (left ? 0 : w / 2);
                    if (w > max)
                        xx = xx * max / w;
                    xx += x;
                    int yy = y + j - size * 2 / 3;
                    if (unsigned(xx) < 780 && unsigned(yy) < 285)
                        dot(xx, yy, blend(pixels[yy * 780 + xx], c, a));
                }
            pen += g.width + spacing;
        }
    }
    void tint(int x, int y, int w, int h, Color c, int opacity)
    {
        for (int j = y; j < y + h; ++j)
        {
            auto* row = pixels + j * 780 + x;
            for (int i = 0; i < w; ++i)
                row[i] = 0xff000000 | blend(row[i], c, opacity);
        }
    }
    template <size_t H, size_t W> void sprite(int x, int y, const Color (&map)[H][W])
    {
        for (size_t j = 0; j < H; ++j)
        {
            Color* out = pixels + (y + j) * 780 + x;
            for (size_t i = 0; i < W; ++i)
            {
                Color c = map[j][i];
                unsigned a = c >> 24;
                if (a)
                    out[i] = a == 255 ? c : 0xff000000 | blend(out[i], c, a);
            }
        }
    }
    // Opaque surfaces can be restored a row at a time, including on a moving step.
    template <size_t H, size_t W> void tile(int x, int y, const Color (&map)[H][W])
    {
        for (size_t j = 0; j < H; ++j)
            std::copy_n(map[j], W, pixels + (y + j) * 780 + x);
    }
    void waterline(int y)
    {
        constexpr Color stops[] = {0x7265d2, 0x74e9ff, 0x8870eb, 0xffacee, 0x8870eb, 0x74e9ff, 0x7265d2};
        for (int x = 0; x < 780; ++x)
            dot(x, y, blend(stops[x / 130], stops[x / 130 + 1], (x % 130) * 256 / 130));
    }
    void triangle(int x, int y, int r, bool right, Color c)
    {
        for (int j = -r; j <= r; ++j)
        {
            int w = (r - std::abs(j)) * 5 / 4 + 1;
            rect(x + (right ? -r * 5 / 8 : r * 5 / 8 - w + 1), y + j, w, 1, c);
        }
    }
    void led(int x, int y, int w, bool lit, Color c)
    {
        rect(x, y + 1, w, 4, ink);
        rect(x + 1, y, w - 2, 6, ink);
        rect(x + 1, y + 1, w - 2, 4, lit ? c : 0x49487c);
        rect(x + 2, y + 1, w - 4, 1, lit ? white : 0x656294);
    }
    void voices(int lamps)
    {
        for (int i = 0; i < 8; ++i)
            led(203 + i * 10, 43, 8, i < lamps, ice);
    }
    void header(int preset, bool modified, int tempo, int lamps)
    {
        for (int y = 0; y < Screen::header; ++y)
        {
            auto* row = pixels + y * 780;
            const auto* pool = art::pool[y];
            for (int x = 244; x < 780; ++x)
            {
                int outside = std::abs(390 - x) - 70;
                int dim = std::clamp(32 + 2 * outside, 32, 128);
                row[x] = 0xff000000 | blend(pool[x], ink, dim);
            }
        }
        for (int j = 0; j < Screen::header; ++j)
            std::copy_n(logo.data() + 244 * j, 244, pixels + 780 * j);
        sprite(189, 11, art::status);
        char value[64];
        std::snprintf(value, sizeof(value), "%d", tempo);
        text(223, 29, value, 24, white);
        text(267, 30, "BPM", 14, ice);
        voices(lamps);
        for (int side = 0; side < 2; ++side)
        {
            int x = side ? 734 : 486;
            sprite(x, 13, art::arrow);
            triangle(x + 22, 35, 8, side, white);
        }
        sprite(534, 12, art::readout);
        if (preset >= 0)
            std::snprintf(value, sizeof(value), "%02d", preset + 1);
        else
            std::snprintf(value, sizeof(value), "--");
        text(554, 34, value, 18, ice);
        rect(572, 23, 1, 24, 0x6d6cbe);
        std::snprintf(value, sizeof(value), "%s%s", preset >= 0 ? presetTable[preset].name : "User Sound",
                      modified ? " *" : "");
        text(643, 34, value, 21, white, 127);
        for (int k = 0; k < 5; ++k)
            rect(708 + k, 33 + k, 9 - 2 * k, 1, ice);
    }
    void backdrop(int top = Screen::header)
    {
        for (int y = top; y < 190; ++y)
            std::transform(art::pool[y], art::pool[y] + 780, pixels + y * 780, shade);
    }
    void gateBase()
    {
        for (int y = Screen::header; y < 190; ++y)
        {
            // Leave the centre free of touch targets and meter graphics.
            std::copy_n(art::pool[y] + 340, 100, pixels + y * 780 + 340);
            rect(0, y, 4, 1, ink);
            rect(776, y, 4, 1, ink);
        }
        rect(340, 86, 1, 104, 0x7871c2);
        rect(439, 86, 1, 104, 0x7871c2);
    }
    void arch(bool right)
    {
        // Round the two shoulders framing the arch. Each lives entirely
        // inside its own channel so a clock tick can repaint either one.
        for (int y = 0; y < 14; ++y)
            for (int x = 0; x < 14; ++x)
            {
                // A one-pixel blend at radius 14 spans roughly 28 squared units.
                int edge = ((14 - x) * (14 - x) + (14 - y) * (14 - y) - 14 * 14) * 9;
                if (edge <= -256)
                    continue;
                int px = right ? Screen::column(8) + x : Screen::column(7) + Screen::pitch - 1 - x;
                int py = Screen::header + y;
                auto& c = pixels[py * 780 + px];
                c = 0xff000000 |
                    blend(blend(c, 0x7871c2, std::min(256, edge + 256)), art::pool[py][px], std::clamp(edge, 0, 256));
            }
    }
    void sequencer(const float* p, int step, int previous, bool full, Screen::Damage& dirty)
    {
        if (full)
            gateBase();
        for (int i = 0; i < 16; ++i)
        {
            if (!full && i != step && i != previous)
                continue;
            int x = Screen::column(i);
            if (!full)
                dirty.add(x, Screen::header, Screen::pitch, 118);
            bool enabled = i < int(p[steps]), live = i == step;
            int level = std::clamp(grooveLevel(p, i), 0, 3);
            bool on = enabled && level > 0;
            const auto& lane = !enabled ? art::inactive : live ? art::playing : art::lane;
            for (int j = 0; j < 84; ++j)
                std::copy_n(lane[j], Screen::pitch, pixels + (Screen::header + j) * 780 + x);
            const auto& key = live && enabled ? (on ? keyStrip<true, true> : keyStrip<true, false>)
                                              : (on ? keyStrip<false, true> : keyStrip<false, false>);
            for (int j = 0; j < 34; ++j)
            {
                auto* dst = pixels + (156 + j) * 780 + x;
                auto* src = key.data() + j * Screen::pitch;
                if (!full && j >= 6 && j < 25)
                {
                    std::copy_n(src, 6, dst);
                    std::copy_n(src + 36, 6, dst + 36);
                }
                else
                    std::copy_n(src, Screen::pitch, dst);
            }
            if (i == 7 || i == 8)
                arch(i == 8);
            // Keep the beat dividers independent of rests and playback.
            if (i % 8 == 4)
                rect(x, 78, 1, 105, 0x6e6aa7);
            if (live)
            {
                rect(x + 7, 74, 28, 5, rose);
                rect(x + 8, 74, 26, 1, 0xffcbf6);
                for (int j = 0; j < 6; ++j)
                    rect(x + 15 + j, 79 + j, 12 - j * 2, 1, rose);
            }
            // Keep both rounded ends when the gate time is short.
            int w = std::clamp(int(p[width] * .32f), 4, 32);
            int cap = std::min(w / 2, 4);
            const auto& bar = live ? art::current : art::level;
            for (int j = 0; enabled && j < level; ++j)
            {
                for (int row = 0; row < 17; ++row)
                {
                    auto* out = pixels + (133 - 23 * j + row) * 780 + x + 5;
                    std::copy_n(bar[row], w - cap, out);
                    std::copy_n(bar[row] + 32 - cap, cap, out + w - cap);
                }
            }
            if (!full)
                continue;
            char num[16];
            std::snprintf(num, sizeof(num), "%02d", i + 1);
            text(x + 21, 171, num, 18, on ? ink : enabled ? white : muted);
        }
    }
    void padGrid(const float* p, uint32_t held, uint32_t mask, bool full, Screen::Damage& dirty)
    {
        for (int i = 0; i < 16; ++i)
        {
            if (!(mask & (1u << i)))
                continue;
            int x = (i % 8 * 780 + 7) / 8 + 3, y = Screen::header + 2 + (1 - i / 8) * Screen::padRow;
            if (!full)
            {
                dirty.add(x, y, 91, 54);
                for (int j = y; j < y + 54; ++j)
                    std::transform(art::pool[j] + x, art::pool[j] + x + 91, pixels + j * 780 + x, shade);
            }
            bool on = held & (1u << i);
            sprite(x, y, on ? art::padOn : art::pad);
            char name[40];
            std::snprintf(name, sizeof(name), "%02d", i + 1);
            text(x + 18, y + 13, name, 16, on ? ink : ice);
            led(x + 65, y + 11, 13, on, rose);
            if (p[bank] != 2 && i >= 8 && !p[mode])
                text(x + 45, y + 14, "LIFT", 12, on ? ink : ice);
            padName(p, i, name, sizeof(name));
            text(x + 45, y + 34, name, 24, on ? ink : white, 82);
        }
    }
    void pointer(int cx, int cy, art::Point pos)
    {
        // Project pixel centres along and across the pointer, in 1/1024 px.
        // A one-pixel coverage ramp smooths both the paint and its recess.
        int dx = pos.x * 35 / 1024, dy = pos.y * 35 / 1024;
        for (int j = std::min(0, dy) - 4; j <= std::max(0, dy) + 4; ++j)
            for (int i = std::min(0, dx) - 4; i <= std::max(0, dx) + 4; ++i)
            {
                int u = i * pos.x + j * pos.y, v = std::abs(i * pos.y - j * pos.x);
                int dist = std::max(v, std::max(11 * 1024 - u, u - 33 * 1024));
                if (dist >= 3584)
                    continue;
                Color& c = pixels[(cy + j) * 780 + cx + i];
                Color stripe = blend(ink, white, std::clamp((2048 - dist) / 4, 0, 256));
                c = 0xff000000 | blend(c, stripe, std::min((3584 - dist) / 4, 256));
            }
    }
    void knobs(const float* p, int page, unsigned mask)
    {
        constexpr const std::array<Color, 130 * 118>* tiles[] = {&dial<0>, &dial<1>, &dial<2>,
                                                                 &dial<3>, &dial<4>, &dial<5>};
        for (int i = 0; i < 6; ++i)
        {
            if (!(mask & (1u << i)))
                continue;
            int x = 65 + 130 * i, y = 126;
            Id id = control(page, i, int(p[bank]));
            const auto& a = paramTable[id];
            int n = std::clamp(int(120 * (p[id] - a.min) / (a.max - a.min) + .5f), 0, 120);
            for (int j = 0; j < 118; ++j)
                std::copy_n(tiles[i]->data() + 130 * j, 130, pixels + (Screen::header + j) * 780 + i * 130);
            for (int j = 0; j <= 120; j += 5)
            {
                auto pos = art::positions[j];
                int cx = x + pos.x * 45 / 1024, cy = y + pos.y * 45 / 1024;
                led(cx - 3, cy - 3, 6, j <= n, ice);
            }
            pointer(x, y, art::positions[n]);
        }
    }
    void arpLamps(int cursor, int previous, bool full, Screen::Damage& dirty)
    {
        for (int i = 0; i < 16; ++i)
            if (full || i == previous || i == cursor)
            {
                int x = Screen::column(i) + 4;
                led(x, 181, 34, cursor == i, rose);
                if (!full)
                    dirty.add(x, 181, 34, 6);
            }
    }
    void fields(const float* p, int page, unsigned mask)
    {
        for (int i = 0; i < 6; ++i)
        {
            if (!(mask & (1u << i)))
                continue;
            int x = i * 130 + 65;
            auto id = control(page, i, int(p[bank]));
            const auto& a = paramTable[id];
            char name[48], v[64];
            std::snprintf(name, sizeof(name), "%s", a.name);
            for (char* j = name; *j; ++j)
                *j = char(std::toupper(*j));
            formatParam(a, p[id], v, sizeof(v));
            tile(x - 65, 190, i % 2 ? art::fieldRight : art::fieldLeft);
            bool disabled = p[mode] && page == 3 && i < 4;
            text(x, 203, name, 16, disabled ? muted : 0xd5dcff, 120);
            bool choice = a.kind != Kind::continuous;
            if (choice)
            {
                for (int j = -5; j <= 5; ++j)
                {
                    int dx = 57 - std::abs(j);
                    rect(x - dx, 225 + j, 3, 1, disabled ? muted : 0xc7baff);
                    rect(x + dx - 2, 225 + j, 3, 1, disabled ? muted : 0xc7baff);
                }
            }
            else
            {
                // Centre the fill on zero for bipolar modulation depths.
                int pos = x - 48 + std::clamp(int((p[id] - a.min) * 96 / (a.max - a.min) + .5f), 0, 96);
                int zero = a.min < 0 ? x : x - 48;
                rect(x - 48, 239, 97, 2, 0x363967);
                if (a.min < 0)
                    rect(x, 238, 1, 4, 0xb5adf4);
                rect(std::min(zero, pos), 239, std::abs(pos - zero), 2, 0x42bdd2);
                rect(pos - 1, 238, 3, 4, ice);
                rect(pos - 2, 239, 5, 2, ice);
            }
            text(x, 225, v, 24, disabled ? muted : ice, choice ? 86 : 111);
        }
        waterline(190);
    }
    void tabs(int page, int previous)
    {
        if (previous < 0)
            rect(0, 244, 780, 41, ink);
        for (int i = 0; i < pageCount; ++i)
        {
            if (previous >= 0 && i != page && i != previous)
                continue;
            int x = i * 65;
            bool on = i == page;
            tile(x + 1, 245, on ? art::tabOn : art::tab);
            text(x + 32, 265, pages[i].title, 18, on ? ink : white, 59);
        }
    }
    void xyBoard(XY::Mode mode)
    {
        // This is static until the playing mode changes. Centre the arch
        // under the pad and leave the readouts outside the player's hand.
        rect(0, XY::top, 780, 285 - XY::top, ink);
        for (int y = 0; y < XY::height; ++y)
        {
            auto* row = pixels + (y + XY::top) * 780 + XY::left;
            const auto* src = art::pool[y + 18] + 60;
            int dim = 122 + std::max(0, 27 - y) * 4;
            for (int x = 0; x < XY::width; ++x)
                row[x] = 0xff000000 | blend(src[x], ink, dim);
        }
        for (int i = 1; i < 4; ++i)
            tint(XY::left, XY::top + 43 * i, XY::width, 1, i == 2 ? ice : white, i == 2 ? 80 : 46);
        for (int i = 0; i < 6; ++i)
        {
            int x = XY::left + XY::laneWidth * i;
            if (i)
                tint(x, XY::top, 1, XY::height, 0xa4cdff, 112);
            if (mode != XY::tone)
                text(x + 55, 87, divisions[XY::rates[i]], 18, white);
            for (int j = 1; j < 4; ++j)
                rect(x + j * 55 / 2, 239, 1, 4, 0x98a2ec);
        }
        if (mode == XY::tone)
        {
            text(175, 87, "TIGHT", 16, white, 94, 2);
            text(725, 87, "WIDE", 16, white, 94, 2);
        }
        for (int y = 0; y < 3; ++y)
        {
            int n = XY::top + 43 * (y + 1);
            rect(XY::left, n - 1, 7, 2, ice);
            rect(773, n - 1, 7, 2, ice);
        }
        rect(XY::left, XY::top, XY::width, 1, 0x888de4);
        rect(XY::left, 243, XY::width, 1, 0x89b4ef);
        text(145, 264, "X", 21, ice);
        text(221, 264, mode == XY::tone ? "DETUNE" : "RATE", 16, white);
        text(559, 264, "Y", 21, rose);
        text(631, 264, mode == XY::rhythm ? "LENGTH" : "CUTOFF", 16, white);
        rect(369, 253, 1, 22, 0x504886);
        rect(531, 253, 1, 22, 0x504886);
    }

    void xyControls(const XY& xy)
    {
        static constexpr const char* titles[] = {"BOTH", "ARP", "TONE", "HOLD"};
        for (int i = 0; i < 4; ++i)
        {
            bool on = i == 3 ? xy.hold : i + 1 == xy.mode;
            int y = XY::top + 53 * i;
            rect(0, y, XY::left, 53, ink);
            sprite(14, y, on ? art::padOn : art::pad);
            text(59, y + 26, titles[i], 18, on ? ink : (i == 3 ? rose : white), 82);
        }
    }

    void xyReadout(const XY& xy, const float* p, int slot)
    {
        char number[24];
        auto value = [&](Id id) { return XY::value(xy.point, id, p[id]); };
        const char* label = number;
        if (slot == 0 && xy.mode != XY::tone)
            label = divisions[int(value(arpDiv))];
        else if (slot == 1)
            label = xy.point ? (xy.hold ? "HELD" : "LIVE") : "TOUCH + DRAG";
        else
        {
            Id id = slot == 0 ? detune : xy.mode == XY::rhythm ? arpWidth : cutoff;
            std::snprintf(number, sizeof(number), "%d%%", int(.5f + value(id)));
        }
        int x = slot == 0 ? 318 : slot == 1 ? 450 : 730;
        int w = slot == 1 ? 150 : 92;
        rect(x - w / 2, 249, w, 31, ink);
        text(x, 264, label, slot == 1 ? 16 : 21, slot == 2 ? rose : slot == 1 && !xy.point ? muted : ice, w - 4);
    }

    void xyCursor(uint32_t point, std::array<uint32_t, 29 * 29>& under, bool restore, Screen::Damage& dirty)
    {
        if (!point)
            return;
        int x = XY::left + std::clamp(XY::x(point), 14, XY::width - 15);
        int y = XY::top + std::clamp(XY::y(point), 14, XY::height - 15);
        for (int j = 0; j < 29; ++j)
        {
            auto* row = pixels + (y - 14 + j) * 780 + x - 14;
            auto* saved = under.data() + 29 * j;
            if (restore)
                std::copy_n(saved, 29, row);
            else
                std::copy_n(row, 29, saved);
        }
        dirty.add(x - 14, y - 14, 29, 29);
        if (restore)
            return;
        rect(x - 14, y - 1, 29, 3, ink);
        rect(x - 1, y - 14, 3, 29, ink);
        rect(x - 14, y, 29, 1, ice);
        rect(x, y - 14, 1, 29, rose);
        sprite(x - 9, y - 9, art::pearl);
        rect(x - 2, y - 1, 5, 3, white);
        rect(x - 1, y - 2, 3, 5, white);
    }
    void guide(int page)
    {
        struct Tip
        {
            const char* name;
            const char* lines[3];
        };
        static constexpr Tip tips[] = {
            {"Trance gate",
             {"Tap a number to open or mute that step. Pink marks playback.",
              "Drag across the rows to set levels. Your first edit makes a Custom pattern.",
              "Tap either side of Rate to change speed. Drag Width up for longer gates."}},
            {"Pulse",
             {"Steps sets the loop length. Rotate shifts the pattern along the grid.",
              "Route sends the gate to volume, filter cutoff or both. Bounce alternates sides.",
              "Pump ducks each beat. Raise Recovery for a slower swell."}},
            {"Arpeggiator",
             {"Tap the right half of Mode to turn on the arp. Hold a chord pad.",
              "Choose Up or Down for runs, or Chord for repeated stabs.",
              "Rate sets the pulse. Lower Length for shorter notes and add Swing for shuffle."}},
            {"Chord pads",
             {"Tap a pad to play it. The lit pads show held notes.",
              "Tap either side of Bank to switch collections. The next control selects the set.",
              "Trance 8 spreads each chord over eight voices. Keys plays individual notes."}},
            {"Playing style",
             {"Hold one pad as you press another to hear Glide between chords.",
              "Raise Strum to spread the notes in time. Humanize adds small variations.",
              "Latch keeps a selection playing after release. Set it to Off for momentary play."}},
            {"Super Saw",
             {"Drag a bubble or its value up or down. The six encoders follow the same order.",
              "Detune separates the saws. Raise Mix to bring out the six side saws.",
              "Stereo widens the sound. Raise Sub for bass. Tap Sub Wave to change shape."}},
            {"Filter",
             {"Tap either side of Filter to select low-pass, band-pass or high-pass.",
              "Drag Cutoff to sweep the filter. Resonance brings out the cutoff frequency.",
              "Envelope sets sweep depth and direction. Set the sweep times on ENV."}},
            {"Envelopes",
             {"Raise Attack to fade in. Decay is the time to reach the Sustain level.",
              "Release sets how long the note lasts after you lift your finger.",
              "VCF Attack and VCF Decay shape the filter sweep. Set its depth on FILTER."}},
            {"LFO 1",
             {"Tap Shape and Rate to pick a waveform and a beat division.",
              "Pitch adds vibrato. Filter moves the cutoff. Level adds tremolo.",
              "Raise Pan for stereo motion. Try a triangle over two bars."}},
            {"LFO 2",
             {"This second modulation runs independently of LFO 1.",
              "Set Rate to a different division. D means dotted and T means triplet.",
              "Use Pitch for vibrato or Pan to move the sound across the stereo field."}},
            {"Chorus and echo",
             {"Chorus thickens the sound. Speed sets its modulation rate.",
              "Raise Echo to hear repeats. Try Time at 1/8D against a 1/16 gate.",
              "Feedback adds more repeats. Raise Reverb here and shape it on SPACE."}},
            {"Phaser and reverb",
             {"Raise Phaser to hear the sweep. Speed sets its rate and Feedback its intensity.",
              "Set reverb on ECHO. Size changes the room and Decay sets the tail.",
              "Add Shimmer for a bright pitched layer above the reverb."}},
        };
        static_assert(std::size(tips) == pageCount);
        static constexpr Tip performance = {
            "XY performance",
            {"Hold a pad and drag. BOTH pairs arp rate with filter cutoff.",
             "ARP changes rate and length. TONE changes detune and cutoff.",
             "HOLD keeps the last point. Tap HOLD again or BACK to release it."}};
        const auto& tip = page == pageCount ? performance : tips[page];
        gradient(0, Screen::header, 780, 244 - Screen::header, 0x171544, ink);
        text(23, 95, tip.name, 24, ice, 520, 0, true);
        text(660, 95, "Tap this guide to close", 16, white, 222);
        waterline(115);
        for (int i = 0; i < 3; ++i)
        {
            int y = 137 + i * 38;
            rect(24, y - 3, 9, 6, 0x609bdc);
            gradient(25, y - 4, 7, 8, ice, 0x2694d8);
            rect(26, y - 3, 3, 2, white);
            text(47, y, tip.lines[i], 21, white, 715, 0, true, true);
        }
    }

    void browser(int preset)
    {
        for (int i = 0; i < presetCount; ++i)
        {
            Patch patch{};
            presetValuesOf(presetTable[i], patch.data());
            int x = i % 4 * 195 + 5, y = i / 4 * Screen::soundRow + Screen::header + 4;
            bool on = preset == i;
            Color accent = on ? ink : ice;
            sprite(x, y, on ? art::patchOn : art::patch);
            char num[16];
            std::snprintf(num, sizeof(num), "%02d", i + 1);
            text(x + 22, y + 18, num, 18, accent, 30);
            text(x + 108, y + 18, presetTable[i].name, 21, on ? ink : white, 142);
            if (patch[depth])
            {
                for (int j = 0; j < 16; ++j)
                {
                    int level = grooveLevel(patch.data(), j);
                    int xx = x + 12 + 7 * j;
                    tint(xx, y + 37, 5, 15, 0x0e3c96, 132);
                    if (j < int(patch[steps]) && level)
                        gradient(xx, y + 52 - level * 5, 5, level * 5, accent, on ? 0x163369 : 0x3467db);
                }
                text(x + 153, y + 44, divisions[int(patch[division])], 16, accent, 50);
            }
            else if (patch[arp])
            {
                text(x + 28, y + 44, "ARP", 14, accent, 37, 1);
                text(x + 88, y + 44, arpModes[int(patch[arp])], 16, on ? ink : white, 85);
                text(x + 153, y + 44, divisions[int(patch[arpDiv])], 16, accent, 50);
            }
            else
            {
                char label[32];
                formatParam(paramTable[attack], patch[attack], label, sizeof(label));
                text(x + 47, y + 44, "ATTACK", 14, accent, 75, 1);
                text(x + 129, y + 44, label, 16, on ? ink : white, 90);
            }
        }
    }
};
} // namespace
void Screen::Damage::add(int x, int y, int width, int height)
{
    if (count == rects.size())
    {
        rects[0] = {0, 0, 780, 285};
        count = 1;
    }
    else
        rects[count++] = {int16_t(x), int16_t(y), uint16_t(width), uint16_t(height)};
}

Screen::Damage Screen::draw(const float* p, int tempo, int step, int lamps, uint32_t pads, int cursor)
{
    Damage dirty{};
    Plate r{pixels.data()};
    constexpr int xyView = pageCount * 2;
    int view = list ? -1 : xy.open ? xyView + int(help) : page + (help ? pageCount : 0);
    bool switched = lastView != view;
    bool edited = lastPreset != preset || !std::equal(painted.begin(), painted.end(), p);
    bool wasModified = modified;
    if (edited)
    {
        Patch expected{};
        if (preset >= 0)
            presetValuesOf(presetTable[preset], expected.data());
        modified = preset >= 0 && !std::equal(expected.begin() + pattern, expected.end(), p + pattern);
    }
    // Page changes normally leave the header alone. The guide button
    // has three appearances (closed, open and hidden in the browser).
    if (lastPreset != preset || tempo != lastTempo || modified != wasModified || list != (lastView == -1) ||
        (!list && xy.open) != (lastView >= xyView) ||
        (!list && help) != (lastView >= pageCount && lastView != xyView))
    {
        r.header(preset, modified, tempo, lamps);
        if (!list)
        {
            r.sprite(helpX - 19, 19, help ? art::stepOn : art::step);
            r.text(helpX, 34, "?", 24, help ? ink : white);
            r.tile(XY::buttonX - 31, 15, xy.open ? art::tabOn : art::tab);
            r.text(XY::buttonX, 34, xy.open ? "BACK" : "XY", 18, xy.open ? ink : ice, 55);
        }
        dirty.add(0, 0, 780, header);
    }
    else if (lamps != lastLamps)
    {
        r.voices(lamps);
        dirty.add(203, 43, 78, 6);
    }
    if (!lamps && !pads)
        step = cursor = -1;
    if (!p[arp])
        cursor = -1;
    if (list)
    {
        if (switched || lastPreset != preset)
        {
            for (int y = Screen::header; y < 285; ++y)
                std::copy_n(art::pool[Screen::header +
                                      (y - Screen::header) * (190 - Screen::header) / (285 - Screen::header)],
                            780, pixels.data() + y * 780);
            r.tint(0, Screen::header, 780, 285 - Screen::header, ink, 179);
            r.browser(preset);
            dirty.add(0, header, 780, 285 - header);
        }
    }
    else if (help)
    {
        if (switched)
        {
            if (xy.open)
                r.rect(0, 244, 780, 41, ink);
            r.guide(xy.open ? pageCount : page);
            dirty.add(0, header, 780, (xy.open ? 285 : 244) - header);
        }
    }
    else if (xy.open)
    {
        bool whole = switched || lastXY.mode != xy.mode;
        if (whole)
        {
            r.xyBoard(xy.mode);
            dirty.add(0, header, 780, 285 - header);
        }
        if (whole || xy.hold != lastXY.hold)
        {
            r.xyControls(xy);
            if (!whole)
                dirty.add(0, header, XY::left, 285 - header);
        }
        if (whole || xy.point != lastXY.point)
        {
            if (!whole)
                r.xyCursor(lastXY.point, underCursor, true, dirty);
            r.xyCursor(xy.point, underCursor, false, dirty);
        }
        for (int slot = 0; slot < 3; ++slot)
        {
            if (!whole)
            {
                if (slot == 1)
                {
                    if (bool(xy.point) == bool(lastXY.point) && xy.hold == lastXY.hold)
                        continue;
                    dirty.add(375, 249, 150, 31);
                }
                else
                {
                    Id id = slot == 0 ? (xy.mode == XY::tone ? detune : arpDiv)
                                      : (xy.mode == XY::rhythm ? arpWidth : cutoff);
                    if (int(XY::value(xy.point, id, p[id]) + .5f) ==
                        int(XY::value(lastXY.point, id, painted[id]) + .5f))
                        continue;
                    dirty.add(slot == 0 ? 272 : 684, 249, 92, 31);
                }
            }
            r.xyReadout(xy, p, slot);
        }
        lastXY = xy;
    }
    else
    {
        bool grid = page == 3 || page == 4;
        bool dials = page == 2 || page >= 5;
        bool whole = switched || (!dials && edited);
        unsigned mask = whole ? 63 : 0;
        if (whole)
            dirty.add(0, header, 780, 244 - header);
        else if (edited)
        {
            for (int i = 0; i < 6; ++i)
            {
                auto id = control(page, i, int(p[bank]));
                if (painted[id] != p[id])
                {
                    mask |= 1u << i;
                    dirty.add(130 * i, header, 130, 244 - header);
                }
            }
        }
        if (grid && (whole || pads != lastPads))
        {
            if (whole)
                r.backdrop();
            r.padGrid(p, pads, whole ? 0xffffu : pads ^ lastPads, whole, dirty);
        }
        if (dials && mask)
            r.knobs(p, page, mask);
        if (page <= 1 && (whole || step != lastStep))
            r.sequencer(p, step, lastStep, whole, dirty);
        if (page == 2 && (mask || cursor != lastCursor))
        {
            // Restoring any dial also restores the background under the arp strip.
            r.arpLamps(cursor, lastCursor, mask != 0, dirty);
            if (mask && !whole && cursor != lastCursor)
                dirty.add(0, 181, 780, 6);
        }
        if (mask)
            r.fields(p, page, mask);
    }
    if (!list && !xy.open && switched)
    {
        int old = lastView < 0 || lastView >= xyView ? -1 : lastView % pageCount;
        if (old != page)
        {
            r.tabs(page, old);
            if (old < 0)
                dirty.add(0, 244, 780, 41);
            else
            {
                dirty.add(65 * old, 244, 65, 41);
                dirty.add(65 * page, 244, 65, 41);
            }
        }
    }
    if (edited)
        std::copy_n(p, paramCount, painted.begin());
    lastView = view;
    lastPreset = preset;
    lastTempo = tempo;
    lastLamps = lamps;
    lastStep = step;
    lastCursor = cursor;
    lastPads = pads;
    return dirty;
}

void Screen::Ripple::begin(int u, int v)
{
    x = tipX = u;
    y = tipY = v;
    fresh = held = true;
    moved = false;
}

void Screen::Ripple::move(int u, int v)
{
    if (!held)
        return;
    // Coalesce touch packets until the next host frame. Measure from the
    // last visible tip so even slow strokes accumulate past sensor jitter.
    tipX = u;
    tipY = v;
    moved = (u - x) * (u - x) + (v - y) * (v - y) >= 9;
}

bool Screen::Ripple::advance(uint32_t now, Damage& damage)
{
    if (!active())
        return false;
    constexpr unsigned tick = 33;
    auto old = footprint;
    if (fresh)
    {
        fresh = trailing = false;
        crests[0] = {x, y, -1, now};
        count = 1;
    }
    if (moved)
    {
        // Fill gaps during fast sweeps, always ending at the newest input.
        // On a big jump discard the distant end instead of catching up.
        int dx = tipX - x, dy = tipY - y;
        int steps = 1 + std::max(std::abs(dx), std::abs(dy)) / spacing;
        int add = std::min(limit, steps);
        count = std::min(limit, count + add);
        for (int i = count - 1; i >= add; --i)
            crests[i] = crests[i - add];
        crests[0] = {tipX, tipY, art::taps, now};
        for (int i = 1; i < add; ++i)
            crests[i] = {tipX - i * dx / steps, tipY - i * dy / steps, art::taps, now};
        x = tipX;
        y = tipY;
        trailing = true;
        moved = false;
    }

    // The host can skip frames under load. Age by unsigned clock time, with
    // at least one phase between neighbours so interpolated points fan out.
    for (int i = 0; i < count; ++i)
    {
        auto& c = crests[i];
        if (now - c.born < i * tick)
            c.born = now - i * tick;
        unsigned age = (now - c.born) / tick;
        if (trailing ? age >= std::size(art::wake) : age > art::taps)
        {
            count = i;
            break;
        }
        c.frame = trailing ? art::taps + int(age) : int(age) - 1;
    }

    int left = 780, top = 285, right = 0, bottom = 0;
    for (int i = 0; i < count; ++i)
    {
        const auto& c = crests[i];
        if (c.frame < 0)
            break;
        int rx = art::radii[c.frame], ry = rx;
        if (count > 1)
        {
            // One perpendicular per bend, shared by both adjoining segments.
            const auto& a = crests[std::max(0, i - 1)];
            const auto& b = crests[std::min(count - 1, i + 1)];
            float dx = float(5 * (b.x - a.x)), dy = float(6 * (b.y - a.y));
            int age = c.frame - art::taps;
            float scale = art::wake[age] / std::sqrt(std::max(1.f, dx * dx + dy * dy));
            auto& side = sides[i];
            // All offsets are small. Round directly without a libm call per axis.
            auto nearest = [](float f) { return int(f + std::copysign(.5f, f)); };
            side.x = nearest(dy * scale);
            side.y = nearest(-dx * scale * (5.f / 6.f));
            side.light = std::max(0, 244 - age * 28 - i * 20);
            // Only the tip draws a ring. Elsewhere bound the actual stroke.
            rx = std::max(i ? 0 : rx, std::abs(side.x) + 1);
            ry = std::max(i ? 0 : ry, std::abs(side.y) + 1);
        }
        left = std::min(left, c.x - rx);
        top = std::min(top, c.y - ry);
        right = std::max(right, c.x + rx + 1);
        bottom = std::max(bottom, c.y + ry + 1);
    }
    // Only restore the old and new footprints. Never bridge a retrigger
    // across the whole screen. The clean backing also includes live edits.
    auto mark = [&](int x0, int y0, int w, int h)
    {
        for (unsigned i = 0; i < damage.count; ++i)
        {
            auto& area = damage.rects[i];
            if (x0 >= area.x && y0 >= area.y && x0 + w <= area.x + area.width && y0 + h <= area.y + area.height)
                return;
        }
        damage.add(x0, y0, w, h);
    };
    footprint = {};
    if (left < right)
    {
        left = std::max(0, left);
        top = std::max(0, top);
        right = std::min(780, right);
        bottom = std::min(285, bottom);
        footprint = {int16_t(left), int16_t(top), uint16_t(right - left), uint16_t(bottom - top)};
        if (old.width)
        {
            int x0 = std::min(left, int(old.x)), y0 = std::min(top, int(old.y));
            int w = std::max(right, old.x + old.width) - x0, h = std::max(bottom, old.y + old.height) - y0;
            if (w * h <= old.width * old.height + footprint.width * footprint.height)
            {
                mark(x0, y0, w, h);
                return true;
            }
        }
        mark(left, top, right - left, bottom - top);
    }
    if (old.width)
        mark(old.x, old.y, old.width, old.height);
    return count != 0;
}

void Screen::Ripple::paint(const Screen& screen, const sixteen_screen_surface_t& surface) const
{
    const auto& head = crests[0];
    if (head.frame < 0)
        return;

    auto draw = [&](auto native)
    {
        auto plot = [&](int u, int v, int dx, int dy, Color light)
        {
            if (unsigned(u) >= 780 || unsigned(v) >= 285)
                return;
            const auto* src = screen.pixels.data() + 780 * v + u;
            Color base = *src;
            // Leave bright lettering, the pointer and LED cores sharp.
            if ((base & 0xc0c0c0) == 0xc0c0c0 || (base & 0xf0f0f0) == 0x70f0f0)
                return;
            if ((dx || dy) && unsigned(u + dx) < 780 && unsigned(v + dy) < 285)
                base = blend(base, src[dy * 780 + dx], 64);
            Color result = over(base, light);
            if constexpr (decltype(native)::value)
                surface.pixels[v * surface.stride + u] = result;
            else
            {
                int l = (u * surface.width + 779) / 780, r = ((u + 1) * surface.width + 779) / 780;
                int t = (v * surface.height + 284) / 285, b = ((v + 1) * surface.height + 284) / 285;
                for (int row = t; row < b; ++row)
                    std::fill_n(surface.pixels + size_t(row) * surface.stride + l, r - l, result);
            }
        };

        // Two narrow, antialiased reflections along each side. Interpolate
        // coverage and light in fixed point. No scan over the interior.
        struct Point
        {
            int x, y, light;
        };
        auto line = [&](Point a, Point b, Color colour)
        {
            bool steep = std::abs(b.y - a.y) > std::abs(b.x - a.x);
            if (steep)
            {
                std::swap(a.x, a.y);
                std::swap(b.x, b.y);
            }
            int n = std::abs(b.x - a.x);
            if (!n)
                return;
            int step = a.x < b.x ? 1 : -1;
            // The centres are spaced at most one stride apart. At a
            // reversal the two offsets can point in opposite directions.
            static constexpr auto slopes = []
            {
                constexpr int radius = *std::max_element(std::begin(art::wake), std::end(art::wake));
                std::array<int, spacing + 2 * radius + 1> table{};
                for (int i = 1; i < int(table.size()); ++i)
                    table[i] = 65536 / i;
                return table;
            }();
            int inv = slopes[n];
            int y = a.y * 65536, dy = (b.y - a.y) * inv;
            int light = a.light * 65536, fade = (b.light - a.light) * inv;
            for (int x = a.x; x != b.x; x += step, y += dy, light += fade)
            {
                int z = y >> 16, w = light >> 16;
                int lower = (((y >> 8) & 255) * w) >> 8;
                if (w - lower > 3)
                    plot(steep ? z : x, steep ? x : z, 0, 0, colour | (unsigned(w - lower) << 24));
                if (lower > 3)
                    plot(steep ? z + 1 : x, steep ? x : z + 1, 0, 0, colour | (unsigned(lower) << 24));
            }
        };
        Point edge[4];
        for (int j = 0; count > 1 && j < count; ++j)
        {
            const auto& c = crests[j];
            auto s = sides[j];
            for (int k = 0; k < (j <= 3 ? 4 : 2); ++k)
            {
                int sign = k & 1 ? -1 : 1;
                Point p{c.x + sign * (k < 2 ? s.x : s.x * 5 / 8), c.y + sign * (k < 2 ? s.y : s.y * 5 / 8),
                        k < 2 ? s.light : std::max(0, s.light - 110)};
                if (j && (p.light || edge[k].light))
                    line(edge[k], p, k & 1 ? 0xfcd1ff : 0xa1fbff);
                edge[k] = p;
            }
        }
        // One precomputed ring at the tip refracts the original panel.
        for (int i = art::offsets[head.frame]; i < art::offsets[head.frame + 1]; ++i)
        {
            const auto& spot = art::wave[i];
            plot(head.x + spot.x, head.y + spot.y, spot.dx, spot.dy, spot.colour);
        }
    };
    if (surface.width == 780 && surface.height == 285)
        draw(std::true_type{});
    else
        draw(std::false_type{});
}

uint32_t Screen::present(const sixteen_screen_surface_t& s, bool force, sixteen_screen_rect_t* out, uint32_t capacity,
                         const Damage& changes) const
{
    // A v2 host retains the surface between frames. A forced refresh must
    // also work with an empty destination, including a scaled preview.
    if (!force && !changes.count)
        return 0;
    if (s.width != 780 || s.height != 285)
    {
        for (unsigned y = 0; y < s.height; ++y)
        {
            const auto* row = pixels.data() + (y * 285 / s.height) * 780;
            auto* dst = s.pixels + size_t(y) * s.stride;
            for (unsigned x = 0; x < s.width; ++x)
                dst[x] = row[x * 780 / s.width];
        }
        *out = {0, 0, s.width, s.height};
        return 1;
    }
    unsigned n = changes.count;
    if (force)
    {
        *out = {0, 0, 780, 285};
        n = 1;
    }
    else if (n > capacity)
    {
        int l = 780, t = 285, r = 0, b = 0;
        for (unsigned i = 0; i < n; ++i)
        {
            auto a = changes.rects[i];
            l = std::min(l, int(a.x));
            t = std::min(t, int(a.y));
            r = std::max(r, a.x + a.width);
            b = std::max(b, a.y + a.height);
        }
        *out = {int16_t(l), int16_t(t), uint16_t(r - l), uint16_t(b - t)};
        n = 1;
    }
    else
        std::copy_n(changes.rects.data(), n, out);
    for (unsigned i = 0; i < n; ++i)
    {
        auto a = out[i];
        if (a.width == 780 && s.stride == 780)
            std::copy_n(pixels.data() + 780 * a.y, 780 * a.height, s.pixels + 780 * a.y);
        else
            for (int y = a.y; y < a.y + a.height; ++y)
                std::copy_n(pixels.data() + 780 * y + a.x, a.width, s.pixels + s.stride * y + a.x);
    }
    return n;
}
} // namespace riptide
