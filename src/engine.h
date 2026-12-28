#pragma once
#include "harmony.h"
#include "voice.h"

namespace mist
{
struct Grid
{
    int64_t index = 0;
    double phase = 0, inc = 0, swing = 0;
    // Shift every other attack. The next pair always starts on the original grid.
    void sync(double beat, double step, double amount, double increment)
    {
        double t = beat / step;
        auto pair = int64_t(std::floor(t * .5));
        phase = t - 2 * pair;
        index = 2 * pair;
        swing = amount * .005;
        inc = increment / step;
        normalize();
    }
    double duration() const { return index % 2 ? 1 - swing : 1 + swing; }
    void normalize()
    {
        if (phase + 1e-9 >= duration())
        {
            phase -= duration();
            ++index;
        }
        if (phase < 0)
            phase = 0;
    }
    // At most one edge per control span, even at 400 BPM and maximum swing.
    // Keep the additions in sample order so event splits cannot move the clock.
    void advance(int n)
    {
        double t = phase;
        for (int i = 0; i < n; ++i)
            t += inc;
        phase = t;
        normalize();
    }
    static int wrap(int64_t step, int length)
    {
        if ((length & (length - 1)) == 0)
            return int(uint64_t(step) & unsigned(length - 1));
        int i = int(step % length);
        return i < 0 ? i + length : i;
    }
};
struct Held
{
    uint32_t id = 0;
    int key = -1, channel = -1, noteId = -1, slot = -1;
    bool down = false;
    int count = 0;
    float notes[8]{}, levels[8]{};
};
struct Engine
{
    Patch p{}, smooth{};
    Voice voices[8]{};
    Stereo handoff{};
    float handoffDecay = .93f;
    Held held[32]{};
    // One past the last occupied slot. Keep holes so note priority and
    // wildcard releases still walk the original slot order.
    int heldEnd = 0;
    bool pedal[16]{};
    float rate = 44100, gate = 0, pan = 0, bend = 0, wheel = 0, amp = 1;
    double bpm = 138, beat = 0, beatStep = 0;
    uint32_t seq = 0, age = 0, seed = 31;
    // The host's track transpose in semitones. Every voice takes it as it starts, so sounding notes and
    // scheduled strums keep their pitch. reset() keeps it because loading a sound also resets the engine.
    int trackTranspose = 0;
    Grid gateGrid{}, arpGrid{};
    int64_t lastArp = -1;
    uint32_t arpOwner = 0;
    bool playing = false, clockDirty = true, primed = false, arpOpen = false;
    int untilTick = 0;
    // Pack both sound ranges into one mask, skipping the 16 gate steps.
    static constexpr unsigned oldControls = step0 - detune;
    static_assert(oldControls + paramCount - morph <= 64);
    static constexpr uint64_t shapeMask =
        ((uint64_t(1) << (subWave - detune + 1)) - 1) | (uint64_t(3) << oldControls);
    uint32_t fmPhase = 0;
    bool shapeMoving = false;
    uint64_t smoothing = 0;
    bool asleep = true;
    unsigned quietFrames = 0;
    float tickPeak = 0;
    Modulation mod{};
    Phaser phaser;
    Ensemble ensemble;
    PingPong delay;
    Reverb hall;
    void prepare(float sr)
    {
        rate = sr;
        handoffDecay = std::exp(-3200.f / sr);
        phaser.prepare(sr);
        ensemble.prepare(sr);
        delay.prepare(sr);
        hall.prepare(sr);
        reset();
    }
    void reset()
    {
        for (auto& v : voices)
            v = {};
        for (auto& h : held)
            h = {};
        heldEnd = 0;
        for (auto& s : pedal)
            s = false;
        seed = 31;
        seq = age = arpOwner = 0;
        gate = pan = bend = wheel = 0;
        amp = 1;
        handoff = Stereo{};
        playing = primed = arpOpen = false;
        clockDirty = true;
        asleep = true;
        quietFrames = 0;
        tickPeak = 0;
        beat = 0;
        untilTick = 0;
        shapeMoving = false;
        fmPhase = 0;
        lastArp = -1;
        mod = {};
        phaser.reset();
        ensemble.reset();
        delay.reset();
        hall.reset();
    }
    void transport(bool run, bool timeline, double position, double tempo)
    {
        if (std::isfinite(tempo) && tempo >= 20 && tempo <= 400 && tempo != bpm)
        {
            bpm = tempo;
            clockDirty = true;
        }
        if (run && (!playing || (timeline && std::abs(beat - position) > 1e-7)))
        {
            if (arpOwner)
                releaseGroup(arpOwner);
            beat = timeline ? position : 0;
            clockDirty = true;
            arpOwner = 0;
        }
        playing = run;
    }
    void sync()
    {
        beatStep = bpm / (60 * rate);
        gateGrid.sync(beat, beats[int(p[division])], p[swing], beatStep);
        arpGrid.sync(beat, beats[int(p[arpDiv])], p[arpSwing], beatStep);
        clockDirty = false;
    }
    // Keep a single copy of the release and allocation scans across
    // note events, arp steps, pedal changes and transport jumps.
    __attribute__((noinline)) void releaseGroup(uint32_t id, bool cut = false)
    {
        for (auto& v : voices)
            if (v.owner == id)
            {
                if (cut || v.delay > 0)
                {
                    handoff = add(handoff, v.last);
                    v.owner = 0;
                    v.last = Stereo{};
                }
                else
                {
                    if (!v.envelope && v.attacking)
                        v.envelope =
                            std::min(1.f, (1000.f * tickSize / rate) / (primed ? smooth[attack] : p[attack]));
                    v.released = true;
                }
            }
    }
    void drop(Held& h, bool cut = false)
    {
        releaseGroup(h.id, cut);
        h = {};
        while (heldEnd && !held[heldEnd - 1].id)
            --heldEnd;
    }
    // Keep one copy of the latch and arp transitions for XY, automation and UI edits.
    __attribute__((noinline)) void set(uint32_t id, float value)
    {
        if (p[id] == value)
            return;
        p[id] = value;
        if (id >= morph)
            smoothing |= uint64_t(1) << (oldControls + id - morph);
        else if (id >= detune && id < step0)
            smoothing |= uint64_t(1) << (id - detune);
        if (id == division || id == swing || id == arpDiv || id == arpSwing)
            clockDirty = true;
        if (id == latch && !value)
        {
            for (auto& h : held)
                if (h.id && !h.down && !pedal[h.channel])
                    drop(h);
        }
        if (id == arp)
        {
            for (auto& v : voices)
                if (v.owner)
                {
                    if (v.delay)
                        v.owner = 0;
                    else
                        v.released = true;
                }
            arpOwner = 0;
            // Turning off the arp can restore at most eight sounding notes.
            // Take the newest held groups, independent of their slot order.
            if (!value)
            {
                Held* queue[8];
                int count = 0, free = 8;
                uint32_t before = 0;
                while (free > 0)
                {
                    Held* h = nullptr;
                    for (auto& candidate : held)
                        if (candidate.id && candidate.count && (!before || candidate.id < before) &&
                            (!h || candidate.id > h->id))
                            h = &candidate;
                    if (!h)
                        break;
                    queue[count++] = h;
                    before = h->id;
                    free -= h->count;
                }
                while (count)
                {
                    strike(*queue[--count], std::max(0, -free));
                    free = 0;
                }
            }
        }
    }
    Held* latest()
    {
        Held* out = nullptr;
        for (int i = 0; i < heldEnd; ++i)
            if (held[i].id && (!out || held[i].id > out->id))
                out = &held[i];
        return out;
    }
    float random()
    {
        seed = 1664525 * seed + 1013904223;
        return float(seed >> 8) * 0x1p-24f;
    }
    __attribute__((noinline)) void voice(Held& h, int i, int transpose, float gain, int offset = 0, float slide = 0)
    {
        Voice* best = nullptr;
        for (auto& v : voices)
        {
            if (!v.owner && !slide)
            {
                best = &v;
                break;
            }
            if (!v.owner || (slide && v.released))
                continue;
            if (!best || (v.released != best->released ? v.released : v.age < best->age))
                best = &v;
        }
        if (!best)
            best = voices;
        best->start(std::clamp(h.notes[i] + (transpose + trackTranspose), 0.f, 127.f), h.levels[i] * gain, h.id,
                    ++age, offset, slide, seed, handoff);
        if (!offset && untilTick)
            best->control(smooth.data(), mod, rate, untilTick);
    }
    void strike(Held& h, int first = 0)
    {
        int old = 0;
        for (auto& v : voices)
            if (v.owner && !v.released)
                ++old;
        float slide = p[glide] * .001f * rate;
        for (int i = first; i < h.count; ++i)
        {
            int offset = int(rate * (p[strum] * .001f * i + random() * p[human] * .0002f));
            voice(h, i, 0, 1, offset, i < old ? slide : 0);
        }
    }
    void noteOn(int k, float vel, int ch, int nid = -1)
    {
        if (ch < 0 || ch > 15 || k < 0 || k >= noteKeyCount || !std::isfinite(vel))
            return;
        asleep = false;
        quietFrames = 0;
        if (!playing && !latest())
        {
            beat = 0;
            clockDirty = true;
            arpOwner = 0;
        }
        if (p[latch])
            for (auto& h : held)
                if (h.id)
                    drop(h);
        Held* slot = held;
        for (auto& h : held)
        {
            if (!h.id)
            {
                slot = &h;
                break;
            }
            if (h.id < slot->id)
                slot = &h;
        }
        auto& h = *slot;
        if (h.id)
            drop(h, true);
        if (++seq == 0)
            ++seq;
        heldEnd = std::max(heldEnd, int(slot - held) + 1);
        h.id = seq;
        h.key = k;
        h.channel = ch;
        h.noteId = nid;
        h.down = true;
        PadKey pad = padOf(k);
        h.slot = pad.slot;
        float gain = 1 - (1 - std::clamp(vel, 0.f, 1.f)) * p[velocity] * .01f;
        if (p[mode])
        {
            h.count = 1;
            h.notes[0] = (k >= 128 ? 60 + pad.slot : k) + 12 * p[octave];
            h.levels[0] = gain * 1.55f;
        }
        else
        {
            ChordNotes c = chord(p.data(), pad.slot);
            for (int i = 0; i < c.count; ++i)
            {
                float weight = i == 0 && c.hasBass ? p[bass] * .01f : 1;
                if (weight <= 0)
                    continue;
                h.notes[h.count] = c.note[i] + pad.shift + 12 * p[octave];
                h.levels[h.count++] = gain * weight * (1 - (1 - random()) * p[human] * .002f);
            }
        }
        if (!p[arp])
            strike(h);
    }
    void noteOff(int k, int ch, int nid = -1, bool cut = false, bool midi = false)
    {
        if (k < 0 && ch < 0 && nid < 0)
        {
            if (cut)
                panic();
            else
                for (int i = 0; i < heldEnd; ++i)
                    if (held[i].id)
                        drop(held[i]);
            return;
        }
        Held* first = nullptr;
        for (int i = 0; i < heldEnd; ++i)
        {
            auto& h = held[i];
            if (!h.id || (k >= 0 && k != h.key) || (ch >= 0 && ch != h.channel) || (nid >= 0 && nid != h.noteId))
                continue;
            if (cut)
            {
                drop(h, true);
                continue;
            }
            if (!h.down)
                continue;
            if (midi && nid < 0 && k >= 0 && ch >= 0)
            {
                if (!first || h.id < first->id)
                    first = &h;
            }
            else
            {
                h.down = false;
                if (!p[latch] && !pedal[h.channel])
                    drop(h);
            }
        }
        if (first)
        {
            first->down = false;
            if (!p[latch] && !pedal[first->channel])
                drop(*first);
        }
    }
    void panic()
    {
        for (auto& v : voices)
            v = {};
        for (auto& h : held)
            h = {};
        heldEnd = 0;
        for (auto& s : pedal)
            s = false;
        asleep = true;
        primed = false;
        gate = pan = tickPeak = 0;
        amp = 1;
        handoff = Stereo{};
        quietFrames = 0;
        arpOwner = 0;
        arpOpen = false;
        phaser.reset();
        ensemble.reset();
        delay.reset();
        hall.reset();
        untilTick = 0;
        shapeMoving = false;
        fmPhase = 0;
    }
    void controller(int cc, int v, int ch)
    {
        if (cc == 120 || cc == 123)
        {
            noteOff(-1, -1, -1, cc == 120);
            return;
        }
        if (cc == 1)
            wheel = v / 127.f;
        if (cc == 121)
        {
            bend = wheel = 0;
            v = 0;
        }
        if (cc == 64 || cc == 121)
        {
            pedal[ch] = v >= 64;
            if (!pedal[ch] && !p[latch])
                for (auto& h : held)
                    if (h.id && h.channel == ch && !h.down)
                        drop(h);
        }
    }
    void arpeggiate(Held* h)
    {
        if (!h || !h->count)
        {
            arpOwner = 0;
            return;
        }
        const auto tick = arpGrid.index;
        if (tick != lastArp || h->id != arpOwner)
        {
            if (arpOwner)
                releaseGroup(arpOwner);
            lastArp = tick;
            arpOwner = h->id;
            arpOpen = true;
            float gain = tick % 4 ? 1 - p[accent] * .005f : 1;
            if (p[arp] == 7)
            {
                const int transpose = 12 * Grid::wrap(tick, int(p[arpRange]));
                for (int j = 0; j < h->count; ++j)
                    voice(*h, j, transpose, gain);
                return;
            }
            int n = h->count * int(p[arpRange]), i = Grid::wrap(tick, n);
            // Match a plucked single tone to the perceived level of a held stack.
            if (!p[mode] && p[arp] < 7)
                gain *= p[arp] == 6 ? 1.75f : 2.15f;
            switch (int(p[arp]))
            {
            case 2:
                i = n - 1 - i;
                break;
            case 3:
                if (n > 1)
                {
                    i = Grid::wrap(tick, 2 * n - 2);
                    if (i >= n)
                        i = 2 * n - 2 - i;
                }
                break;
            case 4:
                i = i % 2 ? n - 1 - i / 2 : i / 2;
                break;
            case 5:
                i = int(random() * n);
                break;
            }
            voice(*h, i % h->count, 12 * (i / h->count), gain);
            if (p[arp] == 6)
                voice(*h, i % h->count, 12 * (1 + i / h->count), gain * .8f);
        }
        else if (arpOpen && arpGrid.phase >= arpGrid.duration() * p[arpWidth] * .01)
        {
            releaseGroup(arpOwner);
            arpOpen = false;
        }
    }
    float lfo(int id) const
    {
        double t = beat / beats[int(p[id + 1])];
        double whole = fast::floorPhase(t);
        float f = float(t - whole);
        switch (int(p[id]))
        {
        case 0:
            return 1 - 4 * std::abs(f - .5f);
        case 1:
            return f * 2 - 1;
        case 2:
            return f < .5f ? 1 : -1;
        default:
        {
            uint32_t x = uint32_t(int64_t(whole)) * 2654435769u + id;
            x = (x ^ (x >> 16)) * 2246822519u;
            return int32_t(x ^ (x >> 13)) * 0x1p-31f;
        }
        }
    }
    void controlTick()
    {
        const float factor = std::min(1.f, 2000.f / rate);
        const bool updateShape = !primed || (smoothing & shapeMask);
        if (!primed)
        {
            smooth = p;
            primed = true;
            smoothing = 0;
        }
        // Preserve the original ramp arithmetic for the released controls.
        // Crossfade the two stereo layouts instead of jumping between their gains.
        for (auto mask = smoothing; mask; mask &= mask - 1)
        {
            const unsigned bit = __builtin_ctzll(mask);
            const unsigned i = bit < oldControls ? detune + bit : morph + bit - oldControls;
            const float old = smooth[i];
            smooth[i] = (paramTable[i].kind == Kind::continuous || i == layout) ? old + (p[i] - old) * factor : p[i];
            // Settle new controls to exact bypass, including a return from a held XY point.
            if (i >= morph && (old == smooth[i] || std::abs(smooth[i] - p[i]) < .0001f))
                smooth[i] = p[i];
            if (old == smooth[i] || (i >= morph && smooth[i] == p[i]))
                smoothing &= ~(mask & -mask);
        }
        auto& s = smooth;
        mod.tone = mod.pan = 0;
        mod.gain = 1;
        float detuneMotion = 0, morphMotion = 0;
#if defined(__arm__) && defined(__ARM_NEON)
        mod.envelopes(s.data(), rate);
#endif
        mod.pitch = bend * 2 + s[fine] * .01f;
        for (int i : {shape1, shape2})
        {
            float v = lfo(i);
            mod.pitch += v * (s[i + 2] * .01f + (i == shape2 ? wheel * .35f : 0));
            mod.tone += v * s[i + 3] * .05f;
            mod.gain *= 1 - (1 - v) * s[i + 4] * .005f;
            mod.pan += v * s[i + 5] * .01f;
            const Id route = i == shape1 ? detune1 : detune2;
            detuneMotion += v * s[route];
            morphMotion += v * s[route + 1];
        }
        const bool moving = detuneMotion != 0 || morphMotion != 0;
        if (updateShape || moving || shapeMoving)
            mod.shape.update(s.data(), detuneMotion, morphMotion);
        shapeMoving = moving;
        if (p[target] != 0)
            mod.tone -= (1 - gate) * p[depth] * .075f;
        for (auto& v : voices)
            if (v.owner && !v.delay)
                v.control(s.data(), mod, rate, tickSize);
        const float hz = float(bpm / 60.);
        phaser.control(s[phaseMix] * .01f, hz / beats[int(s[phaseRate])], s[phaseFeedback] * .009f, 0, 0);
        ensemble.control(s[chorus] * .01f, .64f, hz / beats[int(s[chorusRate])]);
        delay.control(s[echo] * .01f, beats[int(s[echoTime])] / hz, s[feedback] * .01f);
        hall.control(s[reverb] * .01f, s[size] * .01f, s[tail], 6200, 18, s[shimmer] * .01f);
        untilTick = tickSize;
    }
    int stepIndex() const { return Grid::wrap(gateGrid.index + int(p[rotate]), int(p[steps])); }
    void render(float* l, float* r, int frames)
    {
        if (asleep)
        {
            std::fill_n(l, frames, 0.f);
            std::fill_n(r, frames, 0.f);
            if (playing)
                beat += frames * (bpm / (60 * rate));
            clockDirty = true;
            return;
        }
        if (clockDirty)
            sync();
        Held* source = p[arp] ? latest() : nullptr;
        const float slew = std::min(1.f, 4500.f / (p[edge] * rate));
        while (frames > 0)
        {
            if (!untilTick)
                controlTick();
            if (p[arp])
                arpeggiate(source);
            int n = std::min(frames, untilTick);
            // Split precisely at the next arp note or release, even inside a host block.
            if (source)
            {
                double stop = arpGrid.duration() * (arpOpen ? p[arpWidth] * .01 : 1.);
                const double left = stop - arpGrid.phase;
                if (left < n * arpGrid.inc)
                    n = std::max(1, int(std::ceil(left / arpGrid.inc - 1e-8)));
            }
            // One sine for the whole instrument. Advance only the samples
            // actually rendered, even when note events split a control tick.
            uint32_t offsets[tickSize];
            const uint32_t* fm = nullptr;
            if (smooth[fmDepth] > 0)
            {
                const float units = 4294967296.f / rate;
                const uint32_t step = uint32_t(smooth[fmRate] * units);
                const float amount = smooth[fmDepth] * units;
                for (int j = 0; j < n; ++j)
                {
                    const float phase = float(fmPhase) * 0x1p-32f;
                    offsets[j] = uint32_t(int32_t(amount * fast::sin<true>(phase * 6.2831853f)));
                    fmPhase += step;
                }
                fm = offsets;
            }
            Stereo bus[tickSize];
            // Sum old-voice corrections once. A further replacement before
            // the next sample cannot restart a stale tail.
            auto fade = handoff;
            for (int i = 0; i < n; ++i)
            {
                bus[i] = fade;
                fade = scale(fade, handoffDecay);
            }
            handoff = fade;
            for (int k = 0; k < 8; ++k)
            {
                auto& v = voices[k];
                if (v.owner)
                {
#if defined(__arm__) && defined(__ARM_NEON)
                    if (k + 1 < 8 && !v.delay && voices[k + 1].owner && !voices[k + 1].delay &&
                        v.filterCoeffs.type <= 1 && v.filterCoeffs.type == voices[k + 1].filterCoeffs.type)
                    {
                        v.renderPair(voices[k + 1], bus, n, mod.shape, fm);
                        ++k;
                        continue;
                    }
#endif
                    int offset = std::min(n, v.delay);
                    v.delay -= offset;
                    if (offset && v.delay == 0 && untilTick > offset)
                        v.control(smooth.data(), mod, rate, untilTick - offset);
                    if (n > offset)
                        v.render(bus + offset, n - offset, mod.shape, fm ? fm + offset : nullptr);
                }
            }
            arpGrid.advance(n);
            double whole = fast::floorPhase(beat);
            int i = 0;
            while (i < n)
            {
                const float open = grooveLevel(p.data(), stepIndex()) * (1.f / 3);
                const double duration = gateGrid.duration();
                const double close = duration * p[width] * .01;
                const float position =
                    std::clamp(mod.pan + (gateGrid.index % 2 ? 1 : -1) * p[bounce] * .01f, -1.f, 1.f);
                const float ampSlew = std::min(1.f, 2200.f / rate);
                const float cut = p[target] == 1 ? 0.f : p[depth];
                do
                {
                    float goal = gateGrid.phase < close ? open : 0;
                    gate += (goal - gate) * slew;
                    if (beat >= whole + 1)
                        ++whole;
                    const float pulse = std::min(1.f, float(beat - whole) * 100 / p[rise]);
                    float gain = 1 - p[pump] * .01f * (1 - pulse) * (1 - pulse);
                    gain *= 1 - (1 - gate) * cut * .01f;
                    pan += (position - pan) * slew;
                    amp += (mod.gain - amp) * ampSlew;
                    gain *= amp * .091f;
                    l[i] = bus[i][0] * (gain * (1 - pan));
                    r[i] = bus[i][1] * (gain * (1 + pan));
                    beat += beatStep;
                    gateGrid.phase += gateGrid.inc;
                    ++i;
                } while (i < n && gateGrid.phase + 1e-9 < duration);
                gateGrid.normalize();
            }
            phaser.process(l, r, n);
            ensemble.process(l, r, n);
            delay.process(l, r, n);
            hall.process(l, r, n);
            for (int i = 0; i < n; ++i)
            {
                float gain = smooth[volume] * .015f;
                l[i] = fast::tanh(l[i] * gain);
                r[i] = fast::tanh(r[i] * gain);
                tickPeak = std::max(tickPeak, std::max(std::abs(l[i]), std::abs(r[i])));
            }
            untilTick -= n;
            l += n;
            r += n;
            frames -= n;
            if (!untilTick)
            {
                if (tickPeak > 1e-6f)
                    quietFrames = 0;
                else
                    quietFrames += tickSize;
                tickPeak = 0;
                // Allow a whole echo gap to pass before retiring the effect rings.
                if (quietFrames > rate * 3.5f)
                {
                    bool active = latest() != nullptr;
                    for (auto& v : voices)
                        active |= v.owner != 0;
                    if (active)
                        quietFrames = 0;
                    else
                    {
                        panic();
                        std::fill_n(l, frames, 0.f);
                        std::fill_n(r, frames, 0.f);
                        if (playing)
                            beat += frames * beatStep;
                        clockDirty = true;
                        return;
                    }
                }
            }
        }
    }
};
} // namespace mist
