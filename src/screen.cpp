#include "screen.h"
#include "harmony.h"
#include "type.h"
#include "voice.h"
#include <cctype>
#include <cmath>
#include <tuple>
#include <type_traits>

namespace mist
{
namespace
{
using Color = uint32_t;
constexpr int lampX = 164, lampY = 22;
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
constexpr auto logo = []
{
    std::array<Color, 244 * Screen::header> tile{};
    for (int y = 0; y < Screen::header; ++y)
        for (int x = 0; x < 244; ++x)
        {
            int amt = std::min(207, 128 + (244 - x) * 2);
            Color c = 0xff000000 | blend(art::pool[y][x], ink, amt);
            if (x >= 6 && x < 142 && y >= 1 && y < 49)
                c = over(c, art::title[y - 1][x - 6]);
            tile[y * 244 + x] = c;
        }
    return tile;
}();
// The pink light changes the transparent corners of a key, but the
// opaque centre and its number never change during playback.
constexpr int keyRows = Screen::body - Screen::keyTop;
template <bool Live, bool On>
constexpr auto keyStrip = []
{
    const auto& lane = Live ? art::playing : art::lane;
    const auto& button = On ? art::stepOn : art::step;
    std::array<Color, keyRows * Screen::pitch> result{};
    for (int y = 0; y < keyRows; ++y)
        for (int x = 0; x < Screen::pitch; ++x)
        {
            auto c = lane[y + Screen::keyTop][x];
            if (y >= 4 && y < 46 && x >= 2 && x < 40)
                c = over(c, button[y - 4][x - 2]);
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
                    : size == 24 ? font24
                                 : font28;
        if (body && size >= 16)
            font = size == 21 ? body21 : size == 18 ? body18 : body16;
        int w = -spacing;
        auto glyph = [&](char a) { return font[(a >= 32 && a <= 126 ? a : '?') - 32]; };
        for (auto* t = s; *t; ++t)
            w += glyph(*t).width + spacing;
        if (w > max && size > 12)
            return text(x, y, s,
                        size == 28   ? 24
                        : size == 24 ? 21
                        : size == 21 ? 18
                                     : size - 2,
                        c, max, 0, left, body);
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
            led(lampX + i * 15, lampY, 13, i < lamps, ice);
    }
    void button(int x, int width, const char* label, bool on)
    {
        if (width == Screen::helpWidth)
            sprite(x - width / 2, 5, on ? art::smallOn : art::small);
        else
            sprite(x - width / 2, 5, on ? art::wideOn : art::wide);
        text(x, 26, label, 24, on ? ink : ice, width - 12);
    }
    void header(int lamps)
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
        sprite(152, 5, art::status);
        voices(lamps);
    }
    void backdrop()
    {
        for (int y = Screen::header; y < Screen::tabs - 1; ++y)
            std::transform(art::pool[y], art::pool[y] + 780, pixels + y * 780, shade);
    }
    void gateBase()
    {
        for (int y = Screen::header; y < Screen::tabs - 1; ++y)
        {
            // Leave the centre free of touch targets and meter graphics.
            std::copy_n(art::pool[y] + 340, 100, pixels + y * 780 + 340);
            rect(0, y, 4, 1, ink);
            rect(776, y, 4, 1, ink);
        }
        rect(340, Screen::header + 14, 1, Screen::body - 14, 0x7871c2);
        rect(439, Screen::header + 14, 1, Screen::body - 14, 0x7871c2);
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
                dirty.add(x, Screen::header, Screen::pitch, Screen::body);
            bool enabled = i < int(p[steps]), live = i == step;
            int level = std::clamp(grooveLevel(p, i), 0, 3);
            bool on = enabled && level > 0;
            const auto& lane = !enabled ? art::inactive : live ? art::playing : art::lane;
            for (int j = 0; j < Screen::keyTop; ++j)
                std::copy_n(lane[j], Screen::pitch, pixels + (Screen::header + j) * 780 + x);
            const auto& key = live && enabled ? (on ? keyStrip<true, true> : keyStrip<true, false>)
                                              : (on ? keyStrip<false, true> : keyStrip<false, false>);
            for (int j = 0; j < keyRows; ++j)
            {
                auto* dst = pixels + (Screen::header + Screen::keyTop + j) * 780 + x;
                auto* src = key.data() + j * Screen::pitch;
                if (!full && j >= 9 && j < 41)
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
                rect(x, Screen::header + 6, 1, Screen::body - 13, 0x6e6aa7);
            if (live)
            {
                constexpr int top = Screen::header + 2;
                rect(x + 7, top, 28, 5, rose);
                rect(x + 8, top, 26, 1, 0xffcbf6);
                for (int j = 0; j < 7; ++j)
                    rect(x + 14 + j, top + 5 + j, 14 - j * 2, 1, rose);
            }
            // Keep both rounded ends when the gate time is short.
            int w = std::clamp(int(p[width] * .32f), 4, 32);
            int cap = std::min(w / 2, 4);
            const auto& bar = live ? art::current : art::level;
            for (int j = 0; enabled && j < level; ++j)
            {
                int top = Screen::header + Screen::slotTop + Screen::slotPitch * (2 - j);
                for (int row = 0; row < int(std::size(bar)); ++row)
                {
                    auto* out = pixels + (top + row) * 780 + x + 5;
                    std::copy_n(bar[row], w - cap, out);
                    std::copy_n(bar[row] + 32 - cap, cap, out + w - cap);
                }
            }
            if (!full)
                continue;
            char num[16];
            std::snprintf(num, sizeof(num), "%02d", i + 1);
            text(x + 21, Screen::header + Screen::keyTop + 25, num, 21, on ? ink : enabled ? white : muted);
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
                dirty.add(x, y, 91, 92);
                for (int j = y; j < y + 92; ++j)
                    std::transform(art::pool[j] + x, art::pool[j] + x + 91, pixels + j * 780 + x, shade);
            }
            bool on = held & (1u << i);
            sprite(x, y, on ? art::padOn : art::pad);
            char name[40];
            std::snprintf(name, sizeof(name), "%02d", i + 1);
            text(x + 20, y + 19, name, 18, on ? ink : ice);
            led(x + 65, y + 16, 14, on, rose);
            if (p[bank] != 2 && i >= 8 && !p[mode])
                text(x + 45, y + 76, "LIFT", 14, on ? ink : ice);
            padName(p, i, name, sizeof(name));
            text(x + 45, y + 49, name, 28, on ? ink : white, 82);
        }
    }
    void tabs(int page, int previous)
    {
        if (previous < 0)
            rect(0, Screen::tabs, 780, 41, ink);
        for (int i = 0; i < tabCount; ++i)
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
        if (mode != XY::shape)
        {
            for (int y = 0; y < XY::height; ++y)
            {
                auto* row = pixels + (y + XY::top) * 780 + XY::left;
                const auto* src = art::pool[y + 18] + 60;
                int dim = 122 + std::max(0, 27 - y) * 4;
                for (int x = 0; x < XY::width; ++x)
                    row[x] = 0xff000000 | blend(src[x], ink, dim);
            }
            for (int i = 1; i < 4; ++i)
                tint(XY::left, XY::top + XY::height * i / 4, XY::width, 1, i == 2 ? ice : white, i == 2 ? 80 : 46);
            for (int i = 0; i < 6; ++i)
            {
                int x = XY::left + XY::laneWidth * i;
                if (i)
                    tint(x, XY::top, 1, XY::height, 0xa4cdff, 112);
                if (mode != XY::tone)
                    text(x + 55, XY::top + 18, divisions[XY::rates[i]], 21, white);
                for (int j = 1; j < 4; ++j)
                    rect(x + j * 55 / 2, 239, 1, 4, 0x98a2ec);
            }
            if (mode == XY::tone)
            {
                text(175, XY::top + 18, "TIGHT", 18, white, 94, 2);
                text(725, XY::top + 18, "WIDE", 18, white, 94, 2);
            }
            for (int y = 0; y < 3; ++y)
            {
                int n = XY::top + XY::height * (y + 1) / 4;
                rect(XY::left, n - 1, 7, 2, ice);
                rect(773, n - 1, 7, 2, ice);
            }
        }
        rect(XY::left, XY::top, XY::width, 1, 0x888de4);
        rect(XY::left, 243, XY::width, 1, 0x89b4ef);
        text(145, 264, "X", 21, ice);
        text(221, 264, mode >= XY::tone ? "DETUNE" : "RATE", 16, white);
        text(559, 264, "Y", 21, rose);
        text(631, 264, mode == XY::rhythm ? "LENGTH" : mode == XY::shape ? "SHAPE" : "CUTOFF", 16, white);
        rect(369, 253, 1, 22, 0x504886);
        rect(531, 253, 1, 22, 0x504886);
    }

    void xyControls(const XY& xy)
    {
        static constexpr const char* titles[] = {"BOTH", "ARP", "TONE", "SHAPE", "HOLD"};
        for (int i = 0; i < 5; ++i)
        {
            bool on = i == 4 ? xy.hold : i + 1 == xy.mode;
            int y = XY::top + XY::row * i;
            rect(0, y, XY::left, i == 4 ? 285 - y : XY::row, ink);
            sprite(9, y + 1, on ? art::modeOn : art::mode);
            text(59, y + 23, titles[i], 18, on ? ink : (i == 4 ? rose : white), 90);
        }
    }

    void xyReadout(const XY& xy, const float* p, int slot)
    {
        char number[24];
        auto value = [&](Id id) { return XY::value(xy.point, id, p[id]); };
        const char* label = number;
        if (slot == 0 && xy.mode < XY::tone)
            label = divisions[int(value(arpDiv))];
        else if (slot == 1)
            label = xy.point ? (xy.hold ? "HELD" : "LIVE") : "TOUCH + DRAG";
        else
        {
            Id id = slot == 0 ? detune : xy.mode == XY::rhythm ? arpWidth : xy.mode == XY::shape ? morph : cutoff;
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
              "Turn Rate to change speed. Raise Width for longer gates."}},
            {"Pulse",
             {"Steps sets the loop length. Rotate shifts the pattern along the grid.",
              "Route sends the gate to volume, filter cutoff or both. Bounce alternates sides.",
              "Pump ducks each beat. Raise Recovery for a slower swell."}},
            {"Arpeggiator",
             {"Tap a pattern to start the arp, then hold a pad. OFF plays plain chords.",
              "The keys beside it set the note rate. D means dotted and T means triplet.",
              "Drag in the notes for Length, Swing and Accent. Tap the arrows for Octaves."}},
            {"Chord pads",
             {"Tap a pad to play it. The lit pads show held notes.",
              "Turn Bank to switch collections. The next knob selects the set.",
              "Trance 8 spreads each chord over eight voices. Keys plays individual notes."}},
            {"Playing style",
             {"Hold one pad as you press another to hear Glide between chords.",
              "Raise Strum to spread the notes in time. Humanize adds small variations.",
              "Latch keeps a selection playing after release. Set it to Off for momentary play."}},
            {"Super Saw",
             {"Each light is a saw. Drag sideways to detune, and up to add the side six.",
              "Drag up in the beam for width, and in the wave beside it for more bass.",
              "Tap a shape for the sub. The stack on the right is the volume."}},
            {"Filter",
             {"Tap a filter type. Drag the curve sideways for cutoff and up for resonance.",
              "Drag the pink arrow to set the envelope sweep. The faint curve is its peak.",
              "Drag up on the keys to open high notes, and on the bars to follow velocity."}},
            {"Envelopes",
             {"Drag the beads. The first sets the attack, the next two decay and sustain.",
              "The last sets the release, after the line where you let go of the note.",
              "The pink envelope sweeps the filter. Set its depth on FILTER."}},
            {"LFO 1",
             {"Tap a wave and how long it takes. Then drag a bead to choose what it moves.",
              "From left to right: pitch, filter, level and pan. A flat line is off.",
              "Drag below the middle to turn a wave over. Try a triangle on pan over 2 bars."}},
            {"LFO 2",
             {"A second wave, on top of LFO 1. Give it a different length.",
              "From left to right: pitch, filter, level and pan. A flat line is off.",
              "The mod wheel adds this wave to the pitch."}},
            {"Chorus and echo",
             {"Drag up on the waves for chorus. The keys beside them set its speed.",
              "In the echo, drag up on the left for level and on the right for more repeats.",
              "Tap the arrows for the echo time. The last picture is the reverb level."}},
            {"Phaser and reverb",
             {"Drag up on the first curve for the phaser, and on the pink one to sharpen it.",
              "The large picture is the reverb: drag for size, length and shimmer.",
              "Set how much reverb you hear on ECHO."}},
            {"Shape the oscillators",
             {"Drag right to detune and up for a square wave. This pad edits the tone.",
              "Mix and Stereo use knobs 3 and 4. Tap a layout. Drag Fine to tune in cents.",
              "For a temporary sweep, open XY and tap SHAPE."}},
            {"Oscillator modulation",
             {"Drag the first four waves for signed LFO amounts. Centre turns a route off.",
              "Choose each wave and speed on LFO 1 and LFO 2.",
              "The last two knobs set the shared sine FM rate and pitch deviation in Hz."}},
        };
        static_assert(std::size(tips) == pageCount);
        static constexpr Tip performance = {"XY performance",
                                            {"Hold a pad and drag. BOTH pairs arp rate with filter cutoff.",
                                             "ARP changes rate and length. TONE changes detune and cutoff.",
                                             "SHAPE pairs detune with saw to square. HOLD latches. BACK releases."}};
        const auto& tip = page == pageCount ? performance : tips[page];
        gradient(0, Screen::header, 780, Screen::tabs - Screen::header, 0x171544, ink);
        text(23, 78, tip.name, 28, ice, 520, 0, true);
        text(660, 78, "Tap this guide to close", 16, white, 222);
        waterline(102);
        for (int i = 0; i < 3; ++i)
        {
            int y = 131 + i * 42;
            rect(24, y - 3, 9, 6, 0x609bdc);
            gradient(25, y - 4, 7, 8, ice, 0x2694d8);
            rect(26, y - 3, 3, 2, white);
            text(47, y, tip.lines[i], 21, white, 715, 0, true, true);
        }
    }

    void tones(int selected, int previous, bool full, Screen::Damage& dirty)
    {
        // Restore the water under translucent tiles before drawing a changed highlight.
        auto background = [&](int x, int y, int w, int h)
        {
            for (int row = y; row < y + h; ++row)
            {
                const int src = Screen::header + (row - Screen::header) * Screen::body / (285 - Screen::header);
                std::copy_n(art::pool[src] + x, w, pixels + row * 780 + x);
            }
            tint(x, y, w, h, ink, 179);
            dirty.add(x, y, w, h);
        };
        if (full)
            background(0, Screen::header, 780, 285 - Screen::header);
        // Describe the timbre here. The factory preset names belong to the host's PRESET card.
        static constexpr const char* labels[] = {"Super Saw",    "Echo Pluck",   "Square Sub",   "Shimmer Saw",
                                                 "Short Pluck",  "Slow Pad",     "Phased Saw",   "Band Pass",
                                                 "Soft Echo",    "Sharp Lead",   "Filter Sweep", "Wide Lead",
                                                 "Super Square", "Moving Glass", "FM Pluck",     "Wide Pulse"};
        static_assert(std::size(labels) == presetCount);
        for (int i = 0; i < presetCount; ++i)
        {
            if (!full && i != previous && i != selected)
                continue;
            const auto& patch = factoryPatches[i];
            int x = i % 4 * 195 + 5, y = i / 4 * Screen::toneRow + Screen::header + 2;
            if (!full)
                background(x, y, std::size(art::patch[0]), std::size(art::patch));
            const bool on = i == selected;
            Color accent = on ? ink : ice;
            sprite(x, y, on ? art::patchOn : art::patch);
            text(x + 92, y + 16, labels[i], 18, on ? ink : white, 168);
            // How a note swells, falls and fades in this tone, let go after ten of the sixteen bars.
            constexpr float reach = 6, off = 10;
            const auto duration = [&](Id id) { return std::max(.5f, spot(id, patch[id]) * reach); };
            const float held = patch[sustain] * .01f, rise = duration(attack), down = duration(decay),
                        fade = duration(release);
            for (int j = 0; j < 16; ++j)
            {
                const float at = j + .5f;
                const float level = at < rise  ? at / rise
                                    : at < off ? held + (1 - held) * fast::exp2(-5.77f * std::min((at - rise) / down, 3.f))
                                               : held * fast::exp2(-7.21f * std::min((at - off) / fade, 3.f));
                const int xx = x + 12 + 7 * j, h = int(std::lround(15 * level));
                tint(xx, y + 31, 5, 15, 0x0e3c96, 132);
                gradient(xx, y + 46 - h, 5, h, accent, on ? 0x163369 : 0x3467db);
            }
            text(x + 153, y + 37, filters[int(patch[filter])], 16, accent, 50);
        }
    }
};
#include "views.h"
} // namespace
Screen::Choices Screen::choices(int page, int column)
{
    // The keys read in the order the host's knob turns: the notes grow longer, the straight ones down the right.
    if (page == 2)
        return column == 0 ? Choices{2, 4, 8} : column == 1 ? Choices{3, 3, 9} : Choices{};
    if (page == 5)
        return column == 4 ? Choices{1, 3, 3} : Choices{};
    if (page == 6)
        return column == 0 ? Choices{1, 4, 4} : Choices{};
    if (page >= 8 && page < tabCount && column == 1)
        return {3, 5, 14};
    return (page == 8 || page == 9) && column == 0 ? Choices{1, 4, 4} : Choices{};
}
int Screen::choiceAt(int page, int x, int y)
{
    const auto set = choices(page, x / cell);
    if (!set.count)
        return -1;
    const int i = std::clamp((x % cell - 3) / set.across(), 0, set.columns - 1) +
                  std::clamp((y - viewTop) / set.down(), 0, set.rows - 1) * set.columns;
    return i >= set.count ? -2 : i;
}
Screen::Pull Screen::pull(int page, int x, int y, int selectedBank)
{
    const int column = x / cell;
    if (page == 5 && column < 2)
        return {detune, mix, 230, 150};
    if (page == 6 && column >= 1 && column <= 3)
    {
        // The envelope's track runs above the curve, at the same octaves to the pixel.
        if (y < curveTrack)
            return {contour, paramCount, 2 * 5.5f / 9.6f * curveWidth, 0};
        return {cutoff, resonance, curveWidth, 130};
    }
    if (page == 7)
    {
        // An attack grows to the left, away from its peak.
        if (column == 1)
            return {decay, sustain, envelopeReach, envelopeHeight};
        if (column == 2)
            return {sustain, paramCount, 0, envelopeHeight};
        return {control(page, column, 0), paramCount, column == 0 || column == 4 ? -110.f : 110.f, 150};
    }
    if ((page == 8 || page == 9) && column >= 2)
        // Every bead rides on a crest of its wave. The level's rides on a dip, which reaches the middle.
        return {control(page, column, 0), paramCount, column == 5 ? 96.f : 0,
                motionReach * (column == 4 ? 1.f : 2.f)};
    return {control(page, column, selectedBank)};
}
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

Screen::Damage Screen::draw(const float* p, int step, int lamps, uint32_t pads, int cursor, int latest)
{
    Damage dirty{};
    Views r{{pixels.data()}};
    constexpr int xyView = pageCount * 2;
    int view = list ? -1 : xy.open ? xyView + int(help) : page + (help ? pageCount : 0);
    bool switched = lastView != view;
    bool edited = !std::equal(painted.begin(), painted.end(), p);
    // Page changes normally leave the header alone. The guide button
    // has three appearances (closed, open and hidden in the browser).
    const bool special = (view >= 0 && view < xyView && view % pageCount >= tabCount) ||
                         (lastView >= 0 && lastView < xyView && lastView % pageCount >= tabCount);
    if ((switched && special) || lastView == -2 || list != (lastView == -1) ||
        (!list && xy.open) != (lastView >= xyView) ||
        (!list && help) != (lastView >= pageCount && lastView != xyView))
    {
        r.header(lamps);
        if (list)
        {
            r.tint(300, 0, 270, header, ink, 176);
            r.text(435, 26, "TONE ONLY", 24, ice, 260, 2);
        }
        if (!list && !xy.open)
        {
            r.button(shapeX, 120, "SHAPE", page == shapePage);
            r.button(modX, 120, "MOD", page == modPage);
        }
        bool back = list || xy.open;
        r.button(XY::buttonX, XY::buttonWidth, back ? "BACK" : "XY", back);
        if (!list)
            r.button(helpX, helpWidth, "?", help);
        dirty.add(0, 0, 780, header);
    }
    else if (lamps != lastLamps)
    {
        r.voices(lamps);
        dirty.add(lampX, lampY, 118, 6);
    }
    if (!lamps && !pads)
        step = cursor = -1;
    if (!p[arp])
        cursor = -1;
    if (list)
    {
        if (switched || (edited && !sameTone(painted.data(), p)))
        {
            const int selected = matchingTone(p);
            if (switched || selected != lastTone)
                r.tones(selected, lastTone, switched, dirty);
            lastTone = selected;
        }
    }
    else if (help)
    {
        if (switched)
        {
            if (xy.open)
                r.rect(0, tabs, 780, 41, ink);
            r.guide(xy.open ? pageCount : page);
            dirty.add(0, header, 780, (xy.open ? 285 : tabs) - header);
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
        if (xy.mode == XY::shape)
        {
            if (whole || xy.point != lastXY.point ||
                (!xy.point && (p[detune] != painted[detune] || p[morph] != painted[morph])))
            {
                r.oscillatorPad(XY::left, XY::width, p, xy.point);
                if (!whole)
                    dirty.add(XY::left, viewTop, XY::width, viewHeight);
            }
        }
        else if (whole || xy.point != lastXY.point)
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
                    Id id = slot == 0 ? (xy.mode >= XY::tone ? detune : arpDiv)
                                      : (xy.mode == XY::rhythm  ? arpWidth
                                         : xy.mode == XY::shape ? morph
                                                                : cutoff);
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
        bool views = pictures(page);
        bool whole = switched || (!views && edited);
        if (whole)
        {
            r.waterline(tabs - 1);
            dirty.add(0, header, 780, tabs - header);
        }
        if (grid && (whole || pads != lastPads))
        {
            if (whole)
                r.backdrop();
            r.padGrid(p, pads, whole ? 0xffffu : pads ^ lastPads, whole, dirty);
        }
        if (page <= 1 && (whole || step != lastStep))
            r.sequencer(p, step, lastStep, whole, dirty);
        if (views)
        {
            unsigned changes = whole ? 63 : 0;
            for (int i = 0; edited && i < 6; ++i)
                if (Id id = control(page, i, 0); painted[id] != p[id])
                    changes |= 1u << i;
            // ECHO shows the reverb that SPACE sets up.
            if (page == 10 && (painted[size] != p[size] || painted[tail] != p[tail]))
                changes |= 0x20;
            if (page == modPage)
            {
                if (painted[shape1] != p[shape1])
                    changes |= 3;
                if (painted[shape2] != p[shape2])
                    changes |= 12;
            }
            int notes = lastNotes;
            if (page == 2)
            {
                // The arp plays the newest held pad. Once released, show how that pad would play now.
                notes = std::max(1, latest & 15);
                if (!pads)
                {
                    const auto next = chord(p, latest >> 4);
                    notes = p[mode] ? 1 : next.count - (next.hasBass && p[bass] <= 0);
                }
                if (notes != lastNotes)
                    changes |= 4;
            }
            if (whole)
            {
                r.restore(0, header, 780, viewTop - header);
                r.restore(0, Views::foot, 780, tabs - 1 - Views::foot);
            }
            const Views::Group* set;
            const int count = Views::groups(page, set);
            bool rolled = false;
            for (int i = 0; i < count; ++i)
            {
                const auto& part = set[i];
                if (!(part.uses & changes))
                    continue;
                if (choices(page, part.column).count)
                {
                    r.choices(p, page, part.column, whole ? -1 : int(painted[control(page, part.column, 0)]), dirty);
                    continue;
                }
                if (whole)
                    r.surround(part.column, part.width);
                else if (page == 7)
                    std::tie(r.from, r.to) = Views::reached(part.uses & changes);
                if (page == 2 && part.column == 2)
                {
                    rolled = true;
                    if (!whole)
                    {
                        // Only the notes move. The glass around them stays.
                        r.roll(p, notes, cursor, 255);
                        dirty.add(Views::rollLeft, Views::rollTop, 16 * Views::tickWidth, Views::rollHeight);
                        continue;
                    }
                }
                r.picture(p, page, part.column, notes, cursor);
                if (whole)
                    continue;
                const int left = std::max(part.column * cell, r.from);
                dirty.add(left, viewTop, std::min((part.column + part.width) * cell, r.to) - left, viewHeight);
            }
            if (page == 2 && !rolled && cursor != lastCursor)
            {
                // The light moves within a pair of steps. A new bar brings the next sixteen.
                auto pair = [](int at) { return at < 0 ? 0u : 1u << ((at & 15) >> 1); };
                const bool turned = (std::max(0, cursor) ^ std::max(0, lastCursor)) & ~15;
                const unsigned pairs = turned ? 255 : pair(cursor) | pair(lastCursor);
                r.roll(p, notes, cursor, pairs);
                if (turned)
                    dirty.add(Views::rollLeft, Views::rollTop, 16 * Views::tickWidth, Views::rollHeight);
                else
                    for (int i = 0; i < 8; ++i)
                        if (pairs & (1u << i))
                            dirty.add(Views::rollLeft + i * 2 * Views::tickWidth, Views::rollTop,
                                      2 * Views::tickWidth, Views::rollHeight);
            }
            lastNotes = notes;
        }
    }
    if (!list && !xy.open && switched)
    {
        int old = lastView < 0 || lastView >= xyView ? -1 : lastView % pageCount;
        if (old != page)
        {
            r.tabs(page, old);
            if (old < 0)
                dirty.add(0, tabs, 780, 41);
            else
            {
                if (old < tabCount)
                    dirty.add(65 * old, tabs, 65, 41);
                if (page < tabCount)
                    dirty.add(65 * page, tabs, 65, 41);
            }
        }
    }
    if (edited)
        std::copy_n(p, paramCount, painted.begin());
    lastView = view;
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
} // namespace mist
