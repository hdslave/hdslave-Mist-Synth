// Sound pictures and the shared oscillator pad. Included by screen.cpp after Plate.
#pragma once

struct Views : Plate
{
    static constexpr int top = Screen::viewTop, height = Screen::viewHeight, foot = top + height, cell = Screen::cell;
    static constexpr int base = foot - 18; // the ground of a picture with a grip under it
    static constexpr int rollTop = 64, rollHeight = 158, rollLeft = 2 * cell + 4, tickWidth = 32;
    static constexpr Color rim = 0x7871c2, dusk = 0x2c2a6e, lilac = 0xb9b4ff;
    // Only these columns of a window, its curves and its beads are drawn. An edit of one stage leaves the rest alone.
    int from = 0, to = 780;

    void mixIn(int x, int y, Color c, int amount)
    {
        auto& out = pixels[y * 780 + x];
        out = 0xff000000 | blend(out, c, amount);
    }
    void restore(int x, int y, int w, int h)
    {
        for (int j = y; j < y + h; ++j)
            std::transform(art::pool[j] + x, art::pool[j] + x + w, pixels + j * 780 + x, shade);
    }
    void upright(int x, int y, int h, Color c, int opacity)
    {
        if (x >= from && x < to)
            tint(x, y, 1, h, c, opacity);
    }
    // Dark glass over some of the six columns, with the pool faint behind it.
    void window(int column, int columns)
    {
        const int x = column * cell + 3, w = columns * cell - 6, last = int(std::size(art::shoulder)) - 1;
        const int left = std::max(x, from), right = std::min(x + w, to);
        for (int j = 0; j < height; ++j)
            std::copy_n(art::glass[j] + left, right - left, pixels + (top + j) * 780 + left);
        const int start = std::max(x + last, from), width = std::min(x + w - last, to) - start;
        tint(start, top, width, 1, rim, 210);
        tint(start, foot - 1, width, 1, rim, 210);
        for (int px : {x, x + w - 1})
            upright(px, top + last, height - 2 * last, rim, 210);
        for (int j = 0; j <= last; ++j)
            for (int i = 0; i <= last; ++i)
            {
                const auto& [edge, outside] = art::shoulder[j][i];
                for (int px : {x + i, x + w - 1 - i})
                    for (int py : {top + j, foot - 1 - j})
                    {
                        if (px < from || px >= to)
                            continue;
                        mixIn(px, py, rim, edge);
                        mixIn(px, py, shade(art::pool[py][px]), outside);
                    }
            }
    }
    // The pool shows around the windows and keys. Nobody sees it behind them.
    void surround(int column, int columns)
    {
        restore(column * cell, top, 3, height);
        restore((column + columns) * cell - 3, top, 3, height);
    }
    // Three ridges under a picture that follows a drag, or two arrows where a tap steps through the choices.
    void grip(int column, bool stepped = false)
    {
        const int x = column * cell + cell / 2, y = foot - 9;
        for (int i = -1; i <= 1; ++i)
            rect(x + i * 6 - 1, y - 4, 2, 8, lilac);
        for (int side = -1; stepped && side <= 1; side += 2)
            for (int j = -5; j <= 5; ++j)
                rect(x + side * (48 - std::abs(j)) - 1, y + j, 3, 1, ice);
    }
    void bead(float x, float y, int left, int right)
    {
        const int u = std::clamp(int(x), left + 18, right - 19) - 15, v = std::clamp(int(y), top + 17, foot - 18) - 15;
        constexpr int size = int(std::size(art::bead));
        for (int j = 0; j < size; ++j)
            for (int i = std::max(0, from - u); i < std::min(size, to - u); ++i)
            {
                auto& out = pixels[(v + j) * 780 + u + i];
                out = over(out, art::bead[j][i]);
            }
    }
    // One column of light between two heights. Only its ends cover part of a pixel.
    void span(int x, float high, float low, Color c, int opacity)
    {
        if (high >= low)
            return;
        int j = int(high);
        if (low <= float(j + 1))
            return mixIn(x, j, c, int((low - high) * opacity));
        mixIn(x, j, c, int((float(j + 1) - high) * opacity));
        const int last = int(low);
        for (++j; j < last; ++j)
            mixIn(x, j, c, opacity);
        if (low > float(last))
            mixIn(x, last, c, int((low - last) * opacity));
    }
    // A graph has one height per pixel edge: y[0] at left - 1/2, y[1] at left + 1/2 and so on.
    void stroke(const float* y, int left, int right, float half, Color c, int opacity)
    {
        for (int x = left; x < right; ++x, ++y)
            span(x, std::max(std::min(y[0], y[1]) - half, float(top + 1)),
                 std::min(std::max(y[0], y[1]) + half, float(foot - 1)), c, opacity);
    }
    void wash(const float* y, int left, int right, int ground, Color c, int opacity)
    {
        for (int x = left; x < right; ++x, ++y)
        {
            const int at = std::clamp(int((y[0] + y[1]) * .5f), top + 1, foot - 2);
            const int from = std::min(at, ground), n = std::max(at, ground) - from;
            if (!n)
                continue;
            // Strongest at the line, fading towards the ground.
            const int fade = opacity * 224 / n;
            int amount = at <= ground ? opacity * 256 : opacity * 32;
            for (int j = 0; j < n; ++j, amount += at <= ground ? -fade : fade)
                mixIn(x, from + j, c, amount >> 8);
        }
    }
    void neon(const float* y, int left, int right, Color c)
    {
        const Color core = blend(c, white, 110);
        for (int x = left; x < right; ++x, ++y)
        {
            const float upper = std::min(y[0], y[1]), lower = std::max(y[0], y[1]);
            const float high = std::max(upper - 1.2f, float(top + 1)), low = std::min(lower + 1.2f, float(foot - 1));
            // The glow stays out of the pixels that the core fills.
            const int from = int(high) + (high > float(int(high))), to = int(low);
            const bool solid = from < to;
            for (auto [half, opacity] : {std::pair{4.2f, 44}, std::pair{2.4f, 96}})
            {
                const float a = std::max(upper - half, float(top + 1)), b = std::min(lower + half, float(foot - 1));
                span(x, a, solid ? float(from) : b, c, opacity);
                if (solid)
                    span(x, float(to), b, c, opacity);
            }
            span(x, high, low, core, 256);
        }
    }
    template <class F> void plot(int left, int right, Color c, int ground, int opacity, F height)
    {
        float y[4 * cell + 1];
        // Every height, whatever is drawn of them: a vector and a scalar loop may round the same one differently.
        for (int i = 0; i <= right - left; ++i)
            y[i] = height(float(i));
        const int start = std::max(left, from), end = std::min(right, to);
        if (start >= end)
            return;
        if (opacity)
            wash(y + (start - left), start, end, ground, c, opacity);
        neon(y + (start - left), start, end, c);
    }
    // As Engine::lfo, from the start of a cycle. Random holds one value for a whole cycle.
    static float wave(int shape, float t, unsigned seed)
    {
        const int whole = int(t);
        const float f = t - whole;
        switch (shape)
        {
        case 0:
            return 1 - 4 * std::abs(f - .5f);
        case 1:
            return f * 2 - 1;
        case 2:
            return f < .5f ? 1 : -1;
        default:
            return float(noise(whole + seed) & 255) / 128 - 1;
        }
    }
    // Two cycles show a wave. Random needs a few more values to look like what it is.
    static constexpr int cycles(int shape) { return shape == 3 ? 8 : 2; }
    // Where the wave stands highest or lowest, in cycles. The beads ride there.
    static float extreme(int shape, unsigned seed, int sign)
    {
        static constexpr float high[] = {1.5f, .98f, 1.25f}, low[] = {1, 1.02f, .75f};
        if (shape < 3)
            return (sign > 0 ? high : low)[shape];
        int best = 1;
        for (int i = 2; i < cycles(3) - 1; ++i)
            if (sign * (wave(3, float(i), seed) - wave(3, float(best), seed)) > 0)
                best = i;
        return best + .5f;
    }
    static uint32_t noise(uint32_t n)
    {
        n = (n + 1) * 2654435769u;
        n = (n ^ (n >> 16)) * 2246822519u;
        return n ^ (n >> 13);
    }
    // Close enough for a pixel: within .05 dB.
    static float decibels(float power)
    {
        uint32_t bits;
        std::memcpy(&bits, &power, 4);
        const int whole = int(bits >> 23) - 128;
        bits = (bits & 0x7fffff) | 0x3f800000;
        float m;
        std::memcpy(&m, &bits, 4);
        return 3.0103f * (whole + (-.34484843f * m + 2.02466578f) * m - .67487759f);
    }

    // Which of the chord's notes, from the lowest up, an arp step plays. As Engine::arpeggiate.
    static int arpNote(int mode, int tick, int n)
    {
        int i = tick % n;
        if (mode == 2)
            i = n - 1 - i;
        else if (mode == 3 && n > 1)
        {
            i = tick % (2 * n - 2);
            i = i < n ? i : 2 * n - 2 - i;
        }
        else if (mode == 4)
            i = i % 2 ? n - 1 - i / 2 : i / 2;
        else if (mode == 5)
            i = noise(tick) % n;
        return i;
    }
    void icon(Id id, int value, int x, int y, int w, int h, bool on)
    {
        const Color c = on ? ink : ice;
        if (id == arp)
        {
            if (!value)
                return text(x + w / 2, y + h / 2, "OFF", 16, c, w - 8);
            for (int i = 0; i < 8; ++i)
                for (int note = 0; note < 4; ++note)
                {
                    const int at = arpNote(value, i, value == 6 ? 3 : 4);
                    if (value == 7 ? i % 2 == 0 : note == at || (value == 6 && note == at + 1))
                        rect(x + 7 + i * 6, y + h - 14 - note * 6, value == 7 ? 8 : 5, 4, c);
                }
            return;
        }
        if (id == filter)
        {
            text(x + 34, y + h / 2, filters[value], 16, on ? ink : white, 56);
            float line[45];
            for (int i = 0; i < 45; ++i)
                line[i] = y + h / 2 - 5 - .34f * std::max(-52.f, response(value, (i - 24) * .11f, .7f));
            return stroke(line, x + 66, x + 110, 1.2f, c, 256);
        }
        // Each cycle starts and ends on the tile's own ground.
        const bool bass = id == subWave;
        const int kind = !bass ? value : value == 0 ? 1 : value == 1 ? 2 : 0;
        const float cycle = 86.f / cycles(kind);
        float line[87];
        for (int i = 0; i < 87; ++i)
            line[i] = y + h / 2 - h * .24f * wave(kind, (i + .01f) / cycle, 3);
        stroke(line, x + 19, x + 105, 1.4f, c, 256);
    }
    // All keys of a column, or only the two that change when the choice moves on from `previous`.
    void choices(const float* p, int page, int column, int previous, Screen::Damage& dirty)
    {
        const auto set = Screen::choices(page, column);
        const Id id = control(page, column, int(p[bank]));
        if (previous < 0)
            restore(column * cell, top, cell, height);
        for (int i = 0; i < set.count; ++i)
        {
            const bool on = int(p[id]) == i;
            if (previous >= 0 && !on && i != previous)
                continue;
            const int x = column * cell + 3 + i % set.columns * set.across(), y = top + i / set.columns * set.down();
            if (previous >= 0)
            {
                restore(x, y, set.wide(), set.tall());
                dirty.add(x, y, set.wide(), set.tall());
            }
            if (set.columns == 3)
            {
                const char* name = divisions[i];
                if (set.rows == 3)
                    sprite(x, y, on ? art::tallOn : art::tall);
                else
                    sprite(x, y, on ? art::cellOn : art::cell);
                // One word and one number to a small key.
                char number[8];
                const char* unit = std::strchr(name, ' ');
                if (unit)
                {
                    std::snprintf(number, sizeof(number), "%c", *name);
                    text(x + 20, y + 11, number, 16, on ? ink : white);
                    text(x + 20, y + 26, "BAR", 12, on ? ink : ice, 34);
                }
                else
                    text(x + 20, y + set.tall() / 2, name, 14, on ? ink : white, 34);
                continue;
            }
            if (set.columns == 2)
                sprite(x, y, on ? art::halfOn : art::half);
            else if (set.rows == 3)
                sprite(x, y, on ? art::thirdOn : art::third);
            else
                sprite(x, y, on ? art::choiceOn : art::choice);
            icon(id, i, x, y, set.wide(), set.tall(), on);
        }
    }

    // The next sixteen steps as they will play: swing moves the attacks, length the ends and accent the light.
    void roll(const float* p, int count, int cursor, unsigned pairs)
    {
        const int kind = int(p[arp]), layers = int(p[arpRange]), n = count * layers;
        const int rows = kind ? n + (kind == 6 ? count : 0) : count;
        const int row = std::min(16, rollHeight / rows), ground = rollTop + (rollHeight + rows * row) / 2;
        const int first = std::max(0, cursor) & ~15;
        const float late = p[arpSwing] * .005f, soft = 1 - p[accent] * .005f;
        for (int pair = 0; pair < 8; ++pair)
        {
            if (!(pairs & (1u << pair)))
                continue;
            const int left = rollLeft + pair * 2 * tickWidth;
            for (int j = rollTop; j < rollTop + rollHeight; ++j)
                std::copy_n(art::glass[j - top] + left, 2 * tickWidth, pixels + j * 780 + left);
            for (int layer = 1; layer * count < rows; layer += 2)
                tint(left, ground - std::min(rows, (layer + 1) * count) * row, 2 * tickWidth,
                     std::min(count, rows - layer * count) * row, lilac, 20);
            tint(left, rollTop, 1, rollHeight, lilac, pair % 2 ? 34 : 96);
            for (int half = 0; half < 2; ++half)
            {
                const int tick = first + pair * 2 + half;
                const float length = tickWidth * (half ? 1 - late : 1 + late);
                const int x = left + (half ? int(tickWidth * (1 + late)) : 0) + 1;
                const int w = std::min(left + 2 * tickWidth - x,
                                       kind ? std::max(3, int(length * p[arpWidth] * .01f) - 1) : int(length));
                const bool live = kind && tick == cursor;
                auto note = [&](int index, float gain)
                {
                    const int y = ground - (index + 1) * row, h = std::max(2, row - 1 - (row > 6));
                    const int light = int(256 * gain);
                    const Color c = live ? rose : blend(dusk, kind == 5 ? lilac : ice, light);
                    gradient(x, y, w, h, blend(c, white, live ? 60 : 30), blend(c, 0x2b7be0, live ? 0 : 88));
                    if (kind == 5 && !live && h > 4 && w > 4)
                        rect(x + 2, y + 2, w - 4, h - 4, dusk); // a random step may land on any note
                };
                const float gain = tick % 4 ? soft : 1;
                if (!kind || kind == 7)
                    for (int i = 0; i < count; ++i)
                        note(i + (kind ? tick % layers * count : 0), kind ? gain : .45f);
                else
                {
                    const int at = arpNote(kind, tick, n);
                    note(at, gain);
                    if (kind == 6)
                        note(at + count, gain * .8f);
                }
            }
        }
    }

    // The same field serves permanent edits and the momentary XY overlay.
    // Draw the seven tuning ratios with a common time origin so their
    // separation is visible even when the instrument is idle.
    void oscillatorPad(int left, int width, const float* p, uint32_t point)
    {
        const int right = left + width;
        const float det = XY::value(point, detune, p[detune]);
        const float amount = XY::value(point, morph, p[morph]) * .01f;
        const int cx = left + XY::insetX + int(std::lround(det * .01f * (width - 1 - 2 * XY::insetX)));
        const int cy = XY::top + XY::insetY + int(std::lround((1 - amount) * XY::travelY));
        for (int j = 0; j < height; ++j)
            std::copy_n(art::glass[j] + left, width, pixels + (top + j) * 780 + left);
        const Color main = blend(ice, rose, int(amount * 256));
        for (int i = 1; i < 8; ++i)
            tint(left + width * i / 8, top, 1, height, lilac, 42);
        for (int i = 1; i < 4; ++i)
            tint(left, top + height * i / 4, width, 1, lilac, i == 2 ? 84 : 42);
        const float gain = 60.f / std::sqrt(.75f + .25f * (1 - amount) * (1 - amount));
        float trace[XY::width + 1];
        const float spacing = detuning(det * .01f);
        for (int i : {0, 4, 1, 5, 2, 6, 3})
        {
            const float shift = spacing * SawShape::shift[i];
            for (int x = 0; x <= width; ++x)
            {
                const float time = .28f + (3.f * x / width) * (1 + shift) + 2 * shift;
                const float ramp = 2 * (time - int(time)) - 1;
                const float level = ramp * (1 - amount) + std::copysign(.5f * amount, ramp);
                trace[x] = Screen::motionMiddle - level * gain;
            }
            if (i == 3)
                stroke(trace, left, right, 3.2f, main, 55);
            stroke(trace, left, right, i == 3 ? 1.35f : .72f, i == 3 ? main : i < 3 ? ice : rose, i == 3 ? 256 : 95);
        }
        for (int x = left + 2; x < right - 4; x += 8)
            tint(x, cy, 4, 1, white, 190);
        for (int y = top + 2; y < foot - 4; y += 8)
            tint(cx, y, 1, 4, white, 190);
        auto label = [&](int x, int y, int w, const char* name, Color color)
        {
            tint(x - w / 2, y - 11, w, 22, ink, 221);
            text(x, y, name, 16, color, w - 6, 1);
        };
        label(left + 86, top + 15, 160, "SUPER SQUARE", rose);
        label(left + 70, foot - 15, 128, "SUPER SAW", ice);
        label(right - 54, top + 15, 94, "SHAPE", rose);
        label(right - 61, foot - 15, 108, "DETUNE", ice);
        sprite(cx - 9, cy - 9, art::pearl);
        rect(cx - 2, cy - 1, 5, 3, white);
        rect(cx - 1, cy - 2, 3, 5, white);
    }
    void layoutKeys(const float* p)
    {
        restore(4 * cell, top, cell, height);
        for (int i = 0; i < 2; ++i)
        {
            const int x = 4 * cell + 5, y = top + 2 + i * 94;
            const bool on = int(p[layout]) == i;
            sprite(x, y, on ? art::layoutOn : art::layout);
            text(x + 60, y + 21, i ? "DISTRIBUTED" : "CLASSIC", 16, on ? ink : white, 113);
            const int width = int(46 * p[spread] * .01f);
            for (int j = -3; j <= 3; ++j)
            {
                const int offset = i ? j * width / 3 : j == 0 ? 0 : j < 0 ? -width : width;
                const int xx = x + 60 + offset, yy = y + 54 + (i || !j ? 0 : (std::abs(j) - 2) * 10);
                rect(xx - 3, yy - 3, 7, 7, on ? ink : !j ? white : j < 0 ? ice : rose);
            }
        }
    }
    void amountView(const float* p, int page, int column)
    {
        window(column, 1);
        const Id id = control(page, column, 0);
        const int x = column * cell, mid = x + cell / 2;
        const bool routed = page == modPage && column < 4;
        const Id source = column < 2 ? shape1 : shape2;
        const Color color = routed ? (column % 2 ? rose : ice) : lilac;
        text(mid, top + 17,
             routed       ? (column < 2 ? "LFO 1" : "LFO 2")
             : id == fine ? "FINE"
                          : "SINE FM",
             18, color, 115);
        text(mid, top + 40,
             routed          ? (column % 2 ? "SHAPE" : "DETUNE")
             : id == fmRate  ? "RATE"
             : id == fmDepth ? "DEPTH"
                             : "CENTS",
             14, white, 115, 1);
        float trace[cell];
        const float value = spot(id, p[id]);
        const int middle = top + 111, range = 46;
        tint(x + 9, middle, cell - 18, 1, lilac, 125);
        for (int j = 0; j <= cell - 20; ++j)
        {
            const float unit = float(j) / (cell - 20);
            const int kind = int(p[source]);
            const float v = routed       ? wave(kind, cycles(kind) * unit, source) * p[id] * .01f
                            : id == fine ? (2 * value - 1)
                                         : std::sin(6.2831853f * unit * (1 + 5 * spot(fmRate, p[fmRate]))) *
                                               (id == fmDepth ? value : .85f);
            trace[j] = middle - range * v;
        }
        stroke(trace, x + 10, x + cell - 10, 1.25f, color, 256);
        if (id == fine)
            bead(mid, middle - range * (2 * value - 1), x + 3, x + cell - 3);
        else
        {
            tint(x + 16, foot - 24, cell - 32, 3, lilac, 92);
            const int start = x + 16 + (routed ? (cell - 32) / 2 : 0);
            const int end = x + 16 + int((cell - 32) * value);
            rect(std::min(start, end), foot - 24, std::abs(end - start), 3, color);
            sprite(end - 9, foot - 32, art::pearl);
        }
        grip(column);
    }

    // One upright light per saw. Its place is its detuning, its height its loudness.
    void beam(float x, float tip, Color c, float half)
    {
        const float reach = half + 5;
        for (int i = int(x - reach); i <= int(x + reach); ++i)
        {
            const float d = std::abs(i + .5f - x);
            const int amount =
                int(d < half ? 256 : std::max(0.f, half + 1 - d) * 176 + (reach - d) * (reach - d) * 2.6f);
            const float start = tip + std::max(0.f, d - 1) * .8f;
            for (int y = int(start); y < base; ++y)
                mixIn(i, y, y < tip + 9 ? blend(c, white, 150) : c,
                      std::min(256, amount) * (256 - (y - int(start)) * 148 / 156) >> 8);
        }
    }
    void saws(const float* p)
    {
        window(0, 2);
        SawShape shape;
        shape.update(p);
        // Small offsets still beat audibly. A square root keeps them apart on the panel.
        auto place = [&](int i)
        {
            const float off = shape.ratio[i] - 1;
            return cell + std::copysign(std::sqrt(std::abs(off) * (1 / .1101f)) * 104, off);
        };
        tint(12, base, 2 * cell - 24, 1, lilac, 150);
        for (int octave = -4; octave <= 4; ++octave)
            tint(cell + octave * 26, base + 1, 1, octave ? 4 : 8, lilac, 150);
        const int wide = int(p[spread] * 2.56f), tip = base - int(150 * shape.side);
        for (int i : {0, 4, 1, 5, 2, 6})
            beam(place(i), tip, blend(lilac, i < 4 ? ice : rose, wide), 2);
        beam(cell, base - 150 * shape.center, white, 2.5f);
        bead(place(4), tip, 3, 2 * cell - 3);
    }
    void field(const float* p)
    {
        window(2, 1);
        const int x = 2 * cell + cell / 2;
        const float slope = .012f + p[spread] * .0036f;
        for (int y = top + 13; y < base; ++y)
        {
            const float half = (base - y) * slope + 1;
            const int strength = 70 + (y - top) * 120 / height;
            for (int i = -int(half) - 1; i <= int(half); ++i)
            {
                const float at = i + .5f, edge = half - std::abs(at);
                if (edge <= -.5f)
                    continue;
                const Color c = blend(ice, rose, std::clamp(int((at / half + 1) * 128), 0, 256));
                const int glow = std::max(strength, int(256 - std::max(0.f, edge - 1) * 60));
                mixIn(x + i, y, c, int(std::min(1.f, edge + .5f) * std::min(256, glow)));
            }
        }
        sprite(x - 9, base - 12, art::pearl);
        grip(2);
    }
    void bass(const float* p)
    {
        window(3, 1);
        const int left = 3 * cell + 10, mid = top + 85, kind = int(p[subWave]);
        const float size = p[sub] * .72f;
        tint(left, mid, cell - 20, 1, lilac, 90);
        plot(
            left, left + cell - 20, ice, mid, 80,
            [&](float x)
            {
                const float f = x * (4 / 111.f), s = f - 2 * int(f * .5f) - 1;
                return mid + .5f - size * (kind == 0 ? s : kind == 1 ? (s >= 0 ? .72f : -.72f) : 1 - 2 * std::abs(s));
            });
        grip(3);
    }
    void level(const float* p)
    {
        window(5, 1);
        constexpr int bars = 11, pitch = 15;
        const int lit = int(p[volume] * (bars * 256 / 100.f) + .5f);
        for (int i = 0; i < bars; ++i)
        {
            const int w = 48 + i * 5, x = 5 * cell + (cell - w) / 2, y = base - 11 - i * pitch + 2;
            rect(x, y, w, 11, 0x22244a);
            const int amount = std::clamp(lit - i * 256, 0, 256);
            const Color a = blend(ice, rose, i * 20), b = blend(0x2490d8, 0xb83ab0, i * 20);
            for (int j = 0; j < 11; ++j)
                tint(x, y + j, w, 1, j ? blend(a, b, j * 23) : white, amount);
        }
        grip(5);
    }

    // In dB, an octave distance from the cutoff. As StereoFilter: one two-pole stage, or two in a row.
    static float response(int kind, float octaves, float k)
    {
        const float r = fast::exp2(2 * octaves), d = (1 - r) * (1 - r) + k * k * r;
        const float gain = decibels((kind == 2 ? r : kind == 3 ? r * r : 1) / d);
        return kind == 1 ? 2 * gain : gain;
    }
    void curve(const float* p)
    {
        window(1, 3);
        constexpr int left = Screen::curveLeft, w = Screen::curveWidth;
        constexpr float octaves = 9.6f;
        const int kind = int(p[filter]), zero = top + 84;
        const float k = 1.8f - .0168f * p[resonance], cut = p[cutoff] * (octaves / 100);
        const float swept = p[contour] * .055f;
        for (float hz : {100.f, 1000.f, 10000.f})
            tint(left + int(std::log2(hz / 24) * (w / octaves)), top + 40, 1, height - 41, lilac, 40);
        tint(cell + 4, zero, 3 * cell - 8, 1, lilac, 56);
        // A peak may stand 37 dB high. Bend that into the room above the line.
        auto y = [&](float db) { return zero + .5f - (db > 0 ? 44 * db / (db + 11) : std::max(db, -60.f) * 2.35f); };
        auto shape = [&](float at)
        { return [&, at](float x) { return y(response(kind, x * (octaves / w) - at, k)); }; };
        if (std::abs(swept) >= .055f)
        {
            float ghost[w + 1];
            for (int i = 0; i <= w; ++i)
                ghost[i] = shape(cut + swept)(float(i));
            stroke(ghost, left, left + w, 1, rose, 150);
        }
        plot(left, left + w, ice, foot - 2, 104, shape(cut));
        // The envelope's reach, on its own track above the curve.
        const int track = top + 19, from = left + int(cut * (w / octaves));
        const int to = std::clamp(left + int((cut + swept) * (w / octaves)), left + 3, left + w - 4);
        tint(cell + 14, track, 3 * cell - 28, 1, lilac, 90);
        rect(std::min(from, to), track - 2, std::abs(to - from) + 1, 5, rose);
        rect(from - 1, track - 7, 3, 15, ice);
        for (int j = -8; j <= 8; ++j)
        {
            const int reach = 9 - std::abs(j), side = swept < 0 ? -1 : 1;
            rect(side > 0 ? to : to - reach, track + j, reach + 1, 1, rose);
        }
        bead(float(from), y(response(kind, 0, k)), cell + 3, 4 * cell - 3);
    }
    void keys(const float* p)
    {
        window(4, 1);
        const int left = 4 * cell + 10, bed = base - 40;
        for (int i = 0; i < 10; ++i)
        {
            rect(left + i * 11, bed, 10, 40, 0xc9cdf4);
            rect(left + i * 11, bed + 36, 10, 4, 0x8a8cd0);
        }
        for (int i : {0, 1, 3, 4, 5, 7, 8})
            rect(left + i * 11 + 7, bed, 7, 24, ink);
        const float rise = p[tracking] * .01f;
        const int mid = top + 66;
        tint(left, mid, 110, 1, lilac, 80);
        plot(left, left + 110, ice, bed - 1, 84, [&](float x) { return mid + .5f - (x - 55) * rise; });
        grip(4);
    }
    void touchBars(const float* p)
    {
        window(5, 1);
        for (int i = 0; i < 8; ++i)
        {
            const float gain = 1 - (7 - i) * p[sensitivity] * (.94f / 700);
            const int h = int(148 * gain), x = 5 * cell + 10 + i * 14;
            rect(x, base - 148, 11, 148 - h, 0x1b1b45);
            gradient(x, base - h, 11, h, i == 7 ? ice : blend(dusk, ice, 90 + i * 20), 0x2f62cc);
            rect(x, base - h, 11, 1, white);
        }
        grip(5);
    }

    // Every stage has its own column, so the peak stands between the attack and the decay.
    void envelopes(const float* p, bool sweeping)
    {
        const Id rise = sweeping ? sweep : attack, down = sweeping ? fall : decay;
        const int column = sweeping ? 4 : 0, columns = sweeping ? 2 : 4, left = column * cell + 4,
                  peak = left - 4 + cell;
        window(column, columns);
        constexpr int high = Screen::envelopeTop, ground = high + Screen::envelopeHeight,
                      reach = Screen::envelopeReach;
        const float a = std::max(1.f, spot(rise, p[rise]) * reach), d = std::max(1.f, spot(down, p[down]) * reach);
        const float held = sweeping ? 0 : p[sustain] * .01f,
                    r = sweeping ? 1 : std::max(1.f, spot(release, p[release]) * reach);
        const Color c = sweeping ? rose : ice;
        const int off = 3 * cell;
        upright(peak, top + 1, height - 2, lilac, 44);
        if (!sweeping)
            upright(off, top + 1, height - 2, lilac, 110); // the note ends here
        plot(left, left + columns * cell - 8, c, foot - 2, 96,
             [&](float x)
             {
                 const float at = left + x - peak;
                 float y;
                 if (at < 0)
                     y = std::max(0.f, 1 + at / a);
                 else if (sweeping || at < off - peak)
                     y = held + (1 - held) * fast::exp2(-5.77f * std::min(at / d, 3.f));
                 else
                     y = held * fast::exp2(-7.21f * std::min((at - (off - peak)) / r, 3.f));
                 return ground - y * (ground - high);
             });
        const int right = left + columns * cell - 7;
        const float rest = ground - held * (ground - high);
        bead(peak - a, ground, left, peak + 16);
        bead(peak + d, rest, peak, right);
        if (!sweeping)
        {
            bead(2 * cell + cell / 2, rest, left, right);
            bead(off + r, ground, off, right);
        }
    }

    // The wave as each destination receives it: a line for pitch and filter, a breathing band for level, a sway for
    // pan.
    void motion(const float* p, int page, int column)
    {
        window(column, 1);
        const Id first = page == 8 ? shape1 : shape2, id = Id(first + column);
        const int left = column * cell + 8, w = cell - 16, kind = int(p[first]);
        constexpr int mid = Screen::motionMiddle, reach = Screen::motionReach;
        const float amount = p[id] * .01f, span = cycles(kind), speed = span / w;
        const float crest = extreme(kind, first, 1), dip = extreme(kind, first, -1);
        if (column == 5)
        {
            const int centre = column * cell + cell / 2;
            tint(centre, top + 1, 1, height - 2, lilac, 80);
            text(column * cell + 17, top + 15, "L", 14, lilac);
            text(column * cell + cell - 17, top + 15, "R", 14, lilac);
            float last = centre + 48 * amount * wave(kind, 0, first);
            for (int y = top + 6; y < foot - 6; ++y)
            {
                const float next = centre + 48 * amount * wave(kind, (y - top - 5) * (span / (height - 12)), first);
                const float low = std::min(last, next), high = std::max(last, next);
                last = next;
                for (int x = int(low - 4); x <= int(high + 4); ++x)
                {
                    const float d = std::max({low - (x + .5f), (x + .5f) - high, 0.f});
                    mixIn(x, y, d < 1 ? blend(rose, white, 110) : rose,
                          int(d < 1.2f ? 256 : std::max(0.f, 4.2f - d) * 40));
                }
            }
            return bead(centre + 48 * amount, top + 6 + crest * (height - 12) / span, column * cell + 3,
                        column * cell + cell - 3);
        }
        if (column == 4)
        {
            float upper[cell], lower[cell];
            for (int i = 0; i <= w; ++i)
            {
                const float gain = 1 - (1 - wave(kind, i * speed, first)) * amount * .5f;
                upper[i] = mid - gain * reach;
                lower[i] = mid + gain * reach;
            }
            wash(upper, left, left + w, mid, ice, 120);
            wash(lower, left, left + w, mid, ice, 120);
            neon(upper, left, left + w, ice);
            neon(lower, left, left + w, ice);
            return bead(left + dip / speed, mid + reach * (1 - amount), column * cell + 3, column * cell + cell - 3);
        }
        tint(left, mid, w, 1, lilac, 80);
        plot(left, left + w, column == 2 ? ice : rose, mid, column == 2 ? 0 : 90,
             [&](float x) { return mid + .5f - reach * amount * wave(kind, x * speed, first); });
        bead(left + crest / speed, mid - reach * amount, column * cell + 3, column * cell + cell - 3);
    }

    void ensemble(const float* p)
    {
        window(0, 1);
        const int mid = top + 85;
        for (int i = 2; i >= 0; --i)
            plot(8, cell - 8,
                 i == 0   ? ice
                 : i == 1 ? lilac
                          : rose,
                 mid, 0, [&](float x)
                 { return mid + .5f - p[chorus] * .66f * fast::sin(x * (6.2831853f / 76) + i * 2.0943951f); });
        grip(0);
    }
    // The dry note, then its repeats: up is left, down is right. A line marks each beat.
    void repeats(const float* p)
    {
        window(2, 3);
        constexpr int left = 2 * cell + 22, mid = top + 85, tall = 74, beat = 88;
        for (int i = 0; i < 5; ++i)
            tint(left + i * beat, top + 1, 1, height - 2, lilac, i ? 58 : 90);
        for (int i = 1; i < 16; ++i)
            if (i % 4)
                tint(left + i * beat / 4, mid - 5, 1, 11, lilac, 70);
        tint(2 * cell + 4, mid, 3 * cell - 8, 1, lilac, 110);
        gradient(left - 5, mid - tall, 10, tall, white, lilac);
        gradient(left - 5, mid + 1, 10, tall, lilac, white);
        const float gap = float(beats[int(p[echoTime])]) * beat;
        const int w = std::clamp(int(gap) - 2, 5, 14);
        float size = p[echo] * .01f;
        for (int i = 1; i < 40 && left + int(i * gap) + w / 2 < 5 * cell - 8; ++i, size *= p[feedback] * .0092f)
        {
            // As loud as they sound: quiet repeats stay in sight.
            const int h = int(std::sqrt(size) * tall), x = left + int(i * gap) - w / 2;
            const Color c = i % 2 ? ice : rose, deep = i % 2 ? 0x2374cf : 0x9a2f9f;
            if (i % 2)
                gradient(x, mid - h, w, h, c, deep);
            else
                gradient(x, mid + 1, w, h, deep, c);
        }
        grip(2);
        grip(3, true);
        grip(4);
    }
    // Reflections against time. A bigger room spaces the first ones out, the decay sets where they end.
    void room(const float* p, int column, int columns, float loud, float high)
    {
        window(column, columns);
        const int left = column * cell + 12, w = columns * cell - 24;
        const float seconds = 12.f / (float(w) * w), start = 2 + p[size] * .1f;
        for (int second = 1; columns > 1 && second < 12; ++second)
            tint(left + int(std::sqrt(second / seconds)), base - 5, 1, 6, lilac, 150);
        tint(left - 6, base, w + 12, 1, lilac, 110);
        gradient(left - 4, base - 150, 4, 150, white, lilac);
        for (int x = int(start); x < w; x += 2)
        {
            const float left01 = 1 - x * x * seconds / p[tail];
            if (left01 <= 0)
                break;
            const uint32_t n = noise(x);
            // Dense from the start in a small room, sparse in a big one.
            if (int(n & 255) > 60 + x * 900 / (20 + int(p[size]) * 4))
                continue;
            const float chance = .5f + float((n >> 8) & 255) * (.5f / 255);
            const int h = int(146 * loud * left01 * chance);
            gradient(left + x, base - h, 2, h, blend(ice, 0x5a6cf0, int((1 - left01) * 200)), 0x2b2f8c);
            if (high > 0 && x > 8 && (n >> 20) % 3 == 0)
            {
                const int lift = int(146 * left01 * std::min(1.f, x * .02f) * high * (.45f + .55f * chance));
                gradient(left + x, base - lift, 2, lift, blend(rose, white, 70), 0x7a2c98);
            }
        }
    }
    void phaser(const float* p, bool sharp)
    {
        const int column = sharp ? 2 : 0, left = column * cell + 8, w = cell - 16, zero = top + 40;
        window(column, 1);
        tint(left, zero, w, 1, lilac, 70);
        const float fb = .78f * .009f * p[phaseFeedback], amount = .005f * p[phaseMix] * (1 + fb);
        plot(left, left + w, sharp ? rose : ice, base, 88,
             [&](float x)
             {
                 // Six first-order all-pass stages turn the phase; the feedback runs around all of them.
                 const float r = fast::exp2((x - w * .5f) * (6.2f / w)), d = 1 / (1 + r * r);
                 float re = (1 - r * r) * d, im = -2 * r * d;
                 auto square = [](float& a, float& b)
                 {
                     const float t = a * a - b * b;
                     b = 2 * a * b;
                     a = t;
                 };
                 float a = re, b = im;
                 square(a, b);
                 const float c = a * re - b * im, s = a * im + b * re;
                 a = c;
                 b = s;
                 square(a, b);
                 // wet = (1 - fb) A / (1 - fb A)
                 const float u = 1 - fb * a, v = -fb * b, scale = (1 - fb) / (u * u + v * v);
                 float wetRe = (a * u + b * v) * scale, wetIm = (b * u - a * v) * scale;
                 if (!sharp)
                 {
                     wetRe = 1 + amount * (wetRe - 1);
                     wetIm *= amount;
                 }
                 const float db = decibels(wetRe * wetRe + wetIm * wetIm + 1e-4f);
                 return zero + .5f - std::clamp(db, -27.f, 6.f) * (sharp ? 7.f : 4.6f);
             });
        grip(column);
    }

    // The columns that the changed stages of an envelope reach, each with its bead.
    static std::pair<int, int> reached(unsigned stages)
    {
        const int left = stages & 0xf ? 0 : 4 * cell, peak = left + cell, off = 3 * cell;
        const bool sweeping = left;
        if (sweeping)
            stages >>= 4;
        const int end = sweeping ? 6 * cell : 4 * cell;
        return {stages & 1 ? left : stages & 6 ? peak : off,
                stages & 12 ? end : stages & 2 ? (sweeping ? end : off) : peak + 16};
    }

    // One picture and the settings it depends on, as bits of the page's six knobs.
    struct Group
    {
        int column, width;
        unsigned uses;
    };
    static int groups(int page, const Group*& out)
    {
        static constexpr Group rolls[] = {{0, 1, 1}, {1, 1, 2}, {2, 4, 0x3d}};
        static constexpr Group stack[] = {{0, 2, 7}, {2, 1, 4}, {3, 1, 0x18}, {4, 1, 0x10}, {5, 1, 0x20}};
        static constexpr Group tone[] = {{0, 1, 1}, {1, 3, 0xf}, {4, 1, 0x10}, {5, 1, 0x20}};
        static constexpr Group stages[] = {{0, 4, 0xf}, {4, 2, 0x30}};
        static constexpr Group waves[] = {{0, 1, 1}, {1, 1, 2}, {2, 1, 5}, {3, 1, 9}, {4, 1, 0x11}, {5, 1, 0x21}};
        static constexpr Group delays[] = {{0, 1, 1}, {1, 1, 2}, {2, 3, 0x1c}, {5, 1, 0x20}};
        static constexpr Group oscillator[] = {{0, 4, 3}, {4, 1, 0x18}, {5, 1, 0x20}};
        static constexpr Group modulation[] = {{0, 1, 1}, {1, 1, 2}, {2, 1, 4}, {3, 1, 8}, {4, 1, 16}, {5, 1, 48}};
        static constexpr Group spaces[] = {{0, 1, 5}, {1, 1, 2}, {2, 1, 4}, {3, 3, 0x38}};
        auto pick = [&](const auto& set)
        {
            out = set;
            return int(std::size(set));
        };
        return page == 2           ? pick(rolls)
               : page == 5         ? pick(stack)
               : page == 6         ? pick(tone)
               : page == 7         ? pick(stages)
               : page <= 9         ? pick(waves)
               : page == 10        ? pick(delays)
               : page == shapePage ? pick(oscillator)
               : page == modPage   ? pick(modulation)
                                   : pick(spaces);
    }
    void picture(const float* p, int page, int column, int notes, int cursor)
    {
        switch (page)
        {
        case 2:
            window(2, 4);
            roll(p, notes, cursor, 255);
            grip(2, true);
            for (int i = 3; i < 6; ++i)
                grip(i);
            break;
        case shapePage:
            if (column == 0)
                oscillatorPad(0, Screen::padWidth, p, 0);
            else if (column == 4)
                layoutKeys(p);
            else
                amountView(p, page, column);
            break;
        case modPage:
            amountView(p, page, column);
            break;
        case 5:
            column == 0 ? saws(p) : column == 2 ? field(p) : column == 3 ? bass(p) : level(p);
            break;
        case 6:
            column == 1 ? curve(p) : column == 4 ? keys(p) : touchBars(p);
            break;
        case 7:
            envelopes(p, column == 4);
            break;
        case 8:
        case 9:
            motion(p, page, column);
            break;
        case 10:
            if (column == 0)
                ensemble(p);
            else if (column == 2)
                repeats(p);
            else
            {
                room(p, 5, 1, std::sqrt(p[reverb] * .01f) * 1.05f, 0);
                grip(5);
            }
            break;
        default:
            if (column < 3)
                phaser(p, column == 2);
            else
            {
                room(p, 3, 3, 1, p[shimmer] * .01f);
                for (int i = 3; i < 6; ++i)
                    grip(i);
            }
        }
    }
};
