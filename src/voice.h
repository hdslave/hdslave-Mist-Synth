#pragma once
#include "params.h"
#include "fx.h"
#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif
namespace mist
{
// Measured relative offsets and detune breakpoints from Szabo (2010), tables 1-2.
// Accumulators wrap modulo 2^32. The eighth lane runs one octave below the centre.
inline float detuning(float x)
{
    static constexpr float offsets[] = {0,         .00967268f, .0220363f, .0339636f, .0467636f, .0591273f,
                                        .0714909f, .0838545f,  .0967273f, .121527f,  .147127f,  .193455f,
                                        .243418f,  .2933815f,  .343345f,  .3928f,    1};
    float midi = x * 127;
    float pos = midi < 7 ? midi / 7 : (midi + 1) * .125f;
    int i = std::min(15, int(pos));
    return offsets[i] + (pos - i) * (offsets[i + 1] - offsets[i]);
}
// Keep a pair of channels together from the oscillator mixer through both
// filter stages. The time recurrence stays serial, the channels do not.
#if defined(__ARM_NEON)
using Stereo = float32x2_t;
inline Stereo add(Stereo a, Stereo b)
{
    return vadd_f32(a, b);
}
inline Stereo subtract(Stereo a, Stereo b)
{
    return vsub_f32(a, b);
}
inline Stereo scale(Stereo a, float f)
{
    return vmul_f32(a, vdup_n_f32(f));
}
inline Stereo both(float f)
{
    return vdup_n_f32(f);
}
#else
struct Stereo
{
    float values[2];
    float operator[](int i) const { return values[i]; }
};
inline Stereo add(Stereo a, Stereo b)
{
    return {a[0] + b[0], a[1] + b[1]};
}
inline Stereo subtract(Stereo a, Stereo b)
{
    return {a[0] - b[0], a[1] - b[1]};
}
inline Stereo scale(Stereo a, float f)
{
    return {a[0] * f, a[1] * f};
}
inline Stereo both(float f)
{
    return {f, f};
}
#endif

struct SawShape
{
    float ratio[8]{};
    float center = 0, side = 0, stereo = 0, low = 0;
    int waveform = 0;
    float ramp = 1, square = 0, middle = 1, inner = 1;
    bool shaped = false;
    static constexpr float shift[] = {-.11002313f, .06216538f,  -.01952356f, 0,
                                      .10745242f,  -.06288439f, .01991221f,  0};
    void update(const float* p, float pitchMotion = 0, float shapeMotion = 0)
    {
        const float det = detuning(std::clamp(p[detune] + pitchMotion, 0.f, 100.f) * .01f);
        const float m = p[mix] * .01f;
        for (int i = 0; i < 7; ++i)
            ratio[i] = 1 + det * shift[i];
        ratio[7] = .5f;
        center = .99785f - .55366f * m;
        side = .044372f + m * (1.2841f - .73764f * m);
        stereo = side * p[spread] * .008f;
        low = p[sub] * .01f;
        waveform = int(p[subWave]);
        // A square of amplitude 1/2 is the odd part of the unit ramp.
        // Reduce the even partials and compensate the single-wave RMS.
        const float t = std::clamp(p[morph] + shapeMotion, 0.f, 100.f) * .01f;
        const float even = 1 - t;
        const float level = t == 0 ? 1.f : 1.f / std::sqrt(.75f + .25f * even * even);
        ramp = even * level;
        square = .5f * t * level;
        // All voices share the same stereo weights for the control tick.
        middle = 1 - p[layout] / 3;
        inner = 1 - p[layout] * (2.f / 3);
        shaped = square != 0 || p[layout] != 0;
    }
};
struct Saw
{
    alignas(16) uint32_t phase[8]{}, delta[8]{};
    void restart(uint32_t& seed)
    {
        // Independent starts for all seven saws and the octave sub.
        for (auto& a : phase)
        {
            seed = seed * 1664525u + 1013904223u;
            a = seed;
        }
    }
    void tune(float freq, float sr, const SawShape& shape)
    {
        const float increment = freq * (4294967296.f / sr);
#if defined(__ARM_NEON)
        for (int i : {0, 4})
            vst1q_u32(delta + i, vcvtq_u32_f32(vmulq_n_f32(vld1q_f32(shape.ratio + i), increment)));
#else
        for (int i = 0; i < 8; ++i)
            delta[i] = uint32_t(increment * shape.ratio[i]);
#endif
    }
#if defined(__arm__) && defined(__ARM_NEON)
    __attribute__((noinline)) void shapedFour(Stereo (&out)[tickSize], int n, const SawShape& shape,
                                              const uint32_t* fm)
    {
        auto pa = vld1q_u32(phase), pb = vld1q_u32(phase + 4);
        const auto da = vld1q_u32(delta), db = vld1q_u32(delta + 4);
        static_assert(tickSize % 4 == 0);
        // Transpose four consecutive frames. Each register then contains
        // one oscillator, so the stereo mix never has to extract a lane.
        auto wave = [&](uint32x4_t p)
        {
            const auto base = vcvtq_n_f32_s32(vreinterpretq_s32_u32(p), 31);
            const auto pulse = vbslq_f32(vdupq_n_u32(0x80000000u), base, vdupq_n_f32(shape.square));
            return vmlaq_n_f32(pulse, base, shape.ramp);
        };
        const float32x2_t mix = {shape.center, shape.side};
        const float32x2_t width = {shape.low, shape.stereo};
        const float32x2_t weights = {shape.inner, shape.middle};
        for (int j = 0; j < n; j += 4)
        {
            auto advance = [&](int i)
            {
                pa = vaddq_u32(pa, da);
                pb = vaddq_u32(pb, db);
                if (fm && i < n)
                {
                    const auto offset = vld1q_dup_u32(fm + i);
                    pa = vaddq_u32(pa, offset);
                    pb = vaddq_u32(pb, vsetq_lane_u32(0, offset, 3));
                }
            };
            advance(j);
            const auto a0 = pa, b0 = pb;
            advance(j + 1);
            const auto a1 = pa, b1 = pb;
            advance(j + 2);
            const auto a2 = pa, b2 = pb;
            advance(j + 3);
            const auto a01 = vuzpq_u32(a0, a1), a23 = vuzpq_u32(a2, pa);
            const auto b01 = vuzpq_u32(b0, b1), b23 = vuzpq_u32(b2, pb);
            const auto ae = vuzpq_u32(a01.val[0], a23.val[0]), ao = vuzpq_u32(a01.val[1], a23.val[1]);
            const auto be = vuzpq_u32(b01.val[0], b23.val[0]), bo = vuzpq_u32(b01.val[1], b23.val[1]);
            const auto l0 = wave(ae.val[0]), l1 = wave(ao.val[0]), l2 = wave(ae.val[1]);
            const auto r0 = wave(be.val[0]), r1 = wave(bo.val[0]), r2 = wave(be.val[1]);
            auto bass = vcvtq_n_f32_s32(vreinterpretq_s32_u32(bo.val[1]), 31);
            if (shape.waveform == 1)
                bass = vbslq_f32(vcgeq_s32(vreinterpretq_s32_u32(bo.val[1]), vdupq_n_s32(0)), vdupq_n_f32(.72f),
                                 vdupq_n_f32(-.72f));
            if (shape.waveform == 2)
                bass = vmlsq_n_f32(vdupq_n_f32(1), vabsq_f32(bass), 2);
            const auto l = vaddq_f32(vaddq_f32(l0, l1), l2);
            const auto r = vaddq_f32(vaddq_f32(r0, r1), r2);
            const auto stack = vmlaq_lane_f32(vmulq_lane_f32(wave(ao.val[1]), mix, 0), vaddq_f32(l, r), mix, 1);
            const auto mono = vmlaq_lane_f32(stack, bass, width, 0);
            const auto d = vmlaq_lane_f32(vsubq_f32(l0, r0), vsubq_f32(l2, r2), weights, 0);
            const auto side = vmlaq_lane_f32(d, vsubq_f32(l1, r1), weights, 1);
            const float32x4x2_t stereo = {
                {vmlaq_lane_f32(mono, side, width, 1), vmlsq_lane_f32(mono, side, width, 1)}};
            vst2q_f32(reinterpret_cast<float*>(out + j), stereo);
        }
        // FM was applied to real frames only. Rewind padded base increments.
        const unsigned extra = (0u - unsigned(n)) & 3u;
        pa = vmlsq_n_u32(pa, da, extra);
        pb = vmlsq_n_u32(pb, db, extra);
        vst1q_u32(phase, pa);
        vst1q_u32(phase + 4, pb);
    }
#endif
    // New tones reuse the seven running phases, never a second oscillator
    // bank. FM is a signed increment shared across voices. The sub has
    // its own phase, waveform and tuning and stays out of both operations.
    __attribute__((noinline)) void shaped(Stereo* out, int n, const SawShape& shape, const uint32_t* fm)
    {
#if defined(__ARM_NEON)
        auto pa = vld1q_u32(phase), pb = vld1q_u32(phase + 4);
        const auto da = vld1q_u32(delta), db = vld1q_u32(delta + 4);
        const float32x4_t weights = {1, shape.middle, shape.inner, 0};
        const float32x2_t stereo = {shape.stereo, -shape.stereo};
        const auto square = vreinterpretq_u32_f32(vdupq_n_f32(shape.square));
        const auto sign = vdupq_n_u32(0x80000000u);
        auto wave = [&](uint32x4_t phase)
        {
            const auto base = vcvtq_n_f32_s32(vreinterpretq_s32_u32(phase), 31);
            const auto pulse = vreinterpretq_f32_u32(vorrq_u32(square, vandq_u32(phase, sign)));
            return vmlaq_n_f32(pulse, base, shape.ramp);
        };
        for (int j = 0; j < n; ++j)
        {
            pa = vaddq_u32(pa, da);
            pb = vaddq_u32(pb, db);
            if (fm)
            {
                const auto offset = vdupq_n_u32(fm[j]);
                pa = vaddq_u32(pa, offset);
                pb = vaddq_u32(pb, vsetq_lane_u32(0, offset, 3));
            }
            const auto a = wave(pa), b = wave(pb);
            const auto pair = vadd_f32(vpadd_f32(vget_low_f32(a), vget_low_f32(b)),
                                       vzip_f32(vget_high_f32(a), vget_high_f32(b)).val[0]);
            const auto main = vdup_lane_f32(vget_high_f32(a), 1);
            auto bass = vcvt_n_f32_s32(vreinterpret_s32_u32(vdup_lane_u32(vget_high_u32(pb), 1)), 31);
            if (shape.waveform == 1)
                bass = vbsl_f32(vcge_f32(bass, both(0)), both(.72f), both(-.72f));
            if (shape.waveform == 2)
                bass = subtract(both(1), scale(vabs_f32(bass), 2));
            const auto mono =
                add(add(scale(main, shape.center), scale(vpadd_f32(pair, pair), shape.side)), scale(bass, shape.low));
            // Symmetric weights retain the mono sum for every stereo width.
            const auto d = vmulq_f32(vsubq_f32(a, b), weights);
            const auto sum = vadd_f32(vget_low_f32(d), vget_high_f32(d));
            out[j] = add(mono, vmul_f32(vpadd_f32(sum, sum), stereo));
        }
        vst1q_u32(phase, pa);
        vst1q_u32(phase + 4, pb);
#else
        for (int j = 0; j < n; ++j)
        {
            float a[7];
            for (int i = 0; i < 7; ++i)
            {
                phase[i] += delta[i] + (fm ? fm[j] : 0);
                const float v = int32_t(phase[i]) * 0x1p-31f;
                a[i] = shape.ramp * v + std::copysign(shape.square, v);
            }
            phase[7] += delta[7];
            float s = int32_t(phase[7]) * 0x1p-31f;
            if (shape.waveform == 1)
                s = s >= 0 ? .72f : -.72f;
            if (shape.waveform == 2)
                s = 1 - 2 * std::abs(s);
            const float x = a[0] + a[1] + a[2], y = a[4] + a[5] + a[6];
            const float mono = a[3] * shape.center + shape.side * (x + y) + shape.low * s;
            const float diff = shape.stereo * ((a[0] - a[4]) + shape.inner * (a[2] - a[6]) + shape.middle * (a[1] - a[5]));
            out[j] = {mono + diff, mono - diff};
        }
#endif
    }
    // Keep the original hard ramp resets and the two three-saw sums
    // in their original order. The fourth lanes carry centre and sub.
#if defined(__arm__) && defined(__ARM_NEON)
    __attribute__((noinline))
#endif
    void
    generate(Stereo (&buffer)[tickSize], int n, const SawShape& shape, const uint32_t* fm = nullptr)
    {
        if (shape.shaped || fm)
        {
#if defined(__arm__) && defined(__ARM_NEON)
            if (n >= 4)
                return shapedFour(buffer, n, shape, fm);
#endif
            return shaped(buffer, n, shape, fm);
        }
#if defined(__ARM_NEON)
        auto pa = vld1q_u32(phase), pb = vld1q_u32(phase + 4);
        const auto da = vld1q_u32(delta), db = vld1q_u32(delta + 4);
#if defined(__arm__)
        // Unzip four successive phase rows into one vector per oscillator.
        // Each lane is a sample. Sum saws 0, 1 and 2 in order and keep
        // the centre or sub separate. Phase additions wrap modulo 2^32.
        auto group = [](uint32x4_t& p, uint32x4_t d, float32x4_t& single)
        {
            const auto p1 = vaddq_u32(p, d), p2 = vaddq_u32(p1, d);
            const auto p3 = vaddq_u32(p2, d);
            p = vaddq_u32(p3, d);
            auto convert = [](uint32x4_t x) { return vcvtq_n_f32_s32(vreinterpretq_s32_u32(x), 31); };
            const auto a = vuzpq_f32(convert(p1), convert(p2));
            const auto b = vuzpq_f32(convert(p3), convert(p));
            const auto even = vuzpq_f32(a.val[0], b.val[0]);
            const auto odd = vuzpq_f32(a.val[1], b.val[1]);
            single = odd.val[1];
            return vaddq_f32(vaddq_f32(even.val[0], odd.val[0]), even.val[1]);
        };
        static_assert(tickSize % 4 == 0);
        const float32x2_t mix = {shape.center, shape.side};
        const float32x2_t width = {shape.low, shape.stereo};
        for (int j = 0; j < n; j += 4)
        {
            float32x4_t main, bass;
            const auto x = group(pa, da, main);
            const auto y = group(pb, db, bass);
            // The sign bit matches the phase sign, including phase zero.
            // An integer comparison avoids scalar lane transfers on ARMv7.
            if (shape.waveform == 1)
                bass = vbslq_f32(vcgeq_s32(vreinterpretq_s32_f32(bass), vdupq_n_s32(0)), vdupq_n_f32(.72f),
                                 vdupq_n_f32(-.72f));
            if (shape.waveform == 2)
                bass = vmlsq_n_f32(vdupq_n_f32(1), vabsq_f32(bass), 2);
            const auto stack = vmlaq_lane_f32(vmulq_lane_f32(main, mix, 0), vaddq_f32(x, y), mix, 1);
            const auto mono = vmlaq_lane_f32(stack, bass, width, 0);
            const float32x4x2_t stereo = {
                {vmlaq_lane_f32(mono, vsubq_f32(x, y), width, 1), vmlaq_lane_f32(mono, vsubq_f32(y, x), width, 1)}};
            vst2q_f32(reinterpret_cast<float*>(buffer + j), stereo);
        }
        // Raw scratch spans are rounded up to four. Discard padded samples
        // and rewind their phases before the next event or control tick.
        const unsigned extra = (0u - unsigned(n)) & 3u;
        pa = vmlsq_n_u32(pa, da, extra);
        pb = vmlsq_n_u32(pb, db, extra);
#else
        for (int j = 0; j < n; ++j)
        {
            pa = vaddq_u32(pa, da);
            pb = vaddq_u32(pb, db);
            const auto a = vcvtq_n_f32_s32(vreinterpretq_s32_u32(pa), 31);
            const auto b = vcvtq_n_f32_s32(vreinterpretq_s32_u32(pb), 31);
            auto pair = vpadd_f32(vget_low_f32(a), vget_low_f32(b));
            pair = add(pair, vzip_f32(vget_high_f32(a), vget_high_f32(b)).val[0]);
            auto main = vdup_lane_f32(vget_high_f32(a), 1);
            auto bass = vdup_lane_f32(vget_high_f32(b), 1);
            if (shape.waveform == 1)
                bass = vbsl_f32(vcge_f32(bass, both(0)), both(.72f), both(-.72f));
            if (shape.waveform == 2)
                bass = subtract(both(1), scale(vabs_f32(bass), 2));
            const auto stack = add(scale(main, shape.center), scale(vpadd_f32(pair, pair), shape.side));
            const auto mono = add(stack, scale(bass, shape.low));
            buffer[j] = add(mono, scale(subtract(pair, vrev64_f32(pair)), shape.stereo));
        }
#endif
        vst1q_u32(phase, pa);
        vst1q_u32(phase + 4, pb);
#else
        for (int j = 0; j < n; ++j)
        {
            float a[8];
            for (int i = 0; i < 8; ++i)
            {
                phase[i] += delta[i];
                a[i] = int32_t(phase[i]) * 0x1p-31f;
            }
            const float x = a[0] + a[1] + a[2], y = a[4] + a[5] + a[6];
            float main = a[3], s = a[7];
            if (shape.waveform == 1)
                s = s >= 0 ? .72f : -.72f;
            if (shape.waveform == 2)
                s = 1 - 2 * std::abs(s);
            float mono = main * shape.center + shape.side * (x + y) + shape.low * s;
            float diff = shape.stereo * (x - y);
            buffer[j] = {mono + diff, mono - diff};
        }
#endif
    }
};
struct FilterCoeff
{
    float a, b, c, k;
    int type;
    void tune(float hz, float rate, float q, int mode)
    {
        float g = fast::tan(3.14159265f * std::clamp(hz / rate, .0005f, .425f));
        k = 1.8f - 1.68f * q;
        a = 1 / (1 + g * (g + k));
        b = g * a;
        c = g * b;
        type = mode;
    }
};
struct StereoFilter
{
    Stereo hp{}, integrator[2]{}, memory[2]{};
    Stereo run(Stereo x, float h, const FilterCoeff& f)
    {
        hp = add(hp, scale(subtract(x, hp), h));
        x = subtract(x, hp);
        for (int i = 0; i < (f.type == 1 ? 2 : 1); ++i)
        {
            const Stereo d = subtract(x, memory[i]);
            const Stereo band = add(scale(integrator[i], f.a), scale(d, f.b));
            const Stereo lp = add(add(memory[i], scale(integrator[i], f.b)), scale(d, f.c));
            integrator[i] = subtract(add(band, band), integrator[i]);
            memory[i] = subtract(add(lp, lp), memory[i]);
            if (f.type == 2)
                return band;
            if (f.type == 3)
                return subtract(subtract(x, scale(band, f.k)), lp);
            x = lp;
        }
        return x;
    }
};
struct Modulation
{
    float pitch = 0, tone = 0, gain = 1, pan = 0;
    // Align the phase ratios here so the extra stereo weights fit in the
    // padding at the end of this block, ahead of the effects buffers.
    alignas(16) SawShape shape{};
    // Most controls cover a full tick. Reuse these divisions across voices.
    // A note starting inside the tick still uses its exact remaining length.
    float attackStep = 0, decayRate = 0, sustainLevel = 0, releaseRate = 0, sweepStep = 0, fallRate = 0;
    void envelopes(const float* p, float sr)
    {
        const float dt = 1000.f * tickSize / sr;
        attackStep = dt / p[attack];
        decayRate = std::min(1.f, 4 * dt / p[decay]);
        sustainLevel = p[sustain] * .01f;
        releaseRate = std::max(0.f, 1.f - 5 * dt / p[release]);
        sweepStep = dt / p[sweep];
        fallRate = std::max(0.f, 1 - 4 * dt / p[fall]);
    }
};
struct Voice
{
    Saw saw{};
    FilterCoeff filterCoeffs{};
    // Occupy the alignment gap ahead of the stereo filter history.
    bool released = false, attacking = true, sweeping = true;
    StereoFilter filterState{};
    uint32_t owner = 0, age = 0;
    int delay = 0;
    float note = 0, dest = 0, glideStep = 0, vel = 0, level = 0, envelope = 0, vcf = 0, gainDelta = 0, hp = 0;
    Stereo last{}, residual{};
    void start(float pitch, float gain, uint32_t group, uint32_t when, int offset, float slide, uint32_t& seed,
               Stereo& handoff)
    {
        const bool glideFrom = owner && slide > 0 && !released;
        if (!glideFrom)
            note = pitch;
        glideStep = glideFrom ? std::abs(pitch - note) * tickSize / slide : 0;
        // Keep the original per-voice fade for immediate retriggers. A
        // delayed strum hands its tail to the bus so the fade starts now.
        if (!glideFrom || delay || offset)
        {
            if (offset)
            {
                handoff = add(handoff, last);
                last = Stereo{};
            }
            residual = last;
            level = envelope = vcf = 0;
            attacking = sweeping = true;
            filterState = {};
            saw.restart(seed);
        }
        released = false;
        dest = pitch;
        vel = gain;
        delay = offset;
        owner = group;
        age = when;
    }
    void control(const float* p, const Modulation& m, float sr, int n)
    {
        const float dt = 1000.f * n / sr;
#if defined(__arm__) && defined(__ARM_NEON)
        const bool fullTick = n == tickSize;
#else
        // Other targets can fuse the sustain subtraction and subsequent
        // envelope updates. Keep their original expression boundaries.
        constexpr bool fullTick = false;
#endif
        if (glideStep > 0)
        {
            float step = glideStep * (float(n) / tickSize);
            note += std::clamp(dest - note, -step, step);
        }
        if (released)
        {
            envelope *= (fullTick ? m.releaseRate : std::max(0.f, 1.f - 5 * dt / p[release]));
            if (envelope < .0001f && level < .0001f)
            {
                owner = 0;
                last = Stereo{};
                return;
            }
        }
        else if (attacking)
        {
            envelope = std::min(1.f, envelope + (fullTick ? m.attackStep : dt / p[attack]));
            attacking = envelope < 1;
        }
        else
        {
#if defined(__arm__) && defined(__ARM_NEON)
            const float sustainTarget = m.sustainLevel;
#else
            const float sustainTarget = p[sustain] * .01f;
#endif
            envelope += (sustainTarget - envelope) * (fullTick ? m.decayRate : std::min(1.f, 4 * dt / p[decay]));
        }
        if (sweeping)
        {
            vcf = std::min(1.f, vcf + (fullTick ? m.sweepStep : dt / p[sweep]));
            sweeping = vcf < 1;
        }
        else
            vcf *= (fullTick ? m.fallRate : std::max(0.f, 1 - 4 * dt / p[fall]));
        float oct = p[cutoff] * .096f + vcf * p[contour] * .055f + (note - 60) * p[tracking] * (.01f / 12) +
                    (vel - 1) * p[sensitivity] * .04f + m.tone;
        const float pitch = (note - 69 + m.pitch) * (1.f / 12);
        float ratio, cutoffRatio;
#if defined(__arm__) && defined(__ARM_NEON)
        // Evaluate oscillator pitch and cutoff together only when the
        // vector and scalar polynomial operations round identically.
        if (fast::neonMatchesScalar())
        {
            auto ratios = fast::exp2(Stereo{pitch, oct});
            ratio = ratios[0];
            cutoffRatio = ratios[1];
        }
        else
#endif
        {
            ratio = fast::exp2(pitch);
            cutoffRatio = fast::exp2(oct);
        }
        const float freq = std::min(sr * .42f, 440 * ratio);
        saw.tune(freq, sr, m.shape);
        const float h = 5.1f * freq / sr;
        hp = h / (1 + h);
        filterCoeffs.tune(24 * cutoffRatio, sr, p[resonance] * .01f, int(p[filter]));
        gainDelta = (vel * envelope - level) / n;
    }
#if defined(__arm__) && defined(__ARM_NEON)
    // The two halves of each Q register are consecutive stereo voices.
    // Each filter remains serial in time and the bus sums in voice order.
    // ARMv7 VMLA rounds the product before adding, as in StereoFilter.
    __attribute__((noinline)) void renderPair(Voice& other, Stereo* __restrict out, int n, const SawShape& shape,
                                              const uint32_t* fm = nullptr)
    {
        alignas(16) Stereo raw[2][tickSize];
        saw.generate(raw[0], n, shape, fm);
        other.saw.generate(raw[1], n, shape, fm);
        auto pair = [](float x, float y) { return vcombine_f32(both(x), both(y)); };
        auto& u = filterState;
        auto& v = other.filterState;
        auto low = vcombine_f32(u.hp, v.hp);
        auto band1 = vcombine_f32(u.integrator[0], v.integrator[0]);
        auto mem1 = vcombine_f32(u.memory[0], v.memory[0]);
        auto band2 = vcombine_f32(u.integrator[1], v.integrator[1]);
        auto mem2 = vcombine_f32(u.memory[1], v.memory[1]);
        const auto h = pair(hp, other.hp);
        const auto a = pair(filterCoeffs.a, other.filterCoeffs.a);
        const auto b = pair(filterCoeffs.b, other.filterCoeffs.b);
        const auto c = pair(filterCoeffs.c, other.filterCoeffs.c);
        auto gain = pair(level, other.level);
        const auto step = pair(gainDelta, other.gainDelta);
        auto tail = vcombine_f32(residual, other.residual);
        float32x4_t result{};
        auto stage = [&](float32x4_t x, float32x4_t& integrator, float32x4_t& memory)
        {
            const auto d = vsubq_f32(x, memory);
            const auto band = vmlaq_f32(vmulq_f32(integrator, a), d, b);
            const auto lp = vmlaq_f32(vmlaq_f32(memory, integrator, b), d, c);
            integrator = vsubq_f32(vaddq_f32(band, band), integrator);
            memory = vsubq_f32(vaddq_f32(lp, lp), memory);
            return lp;
        };
        const int mode = filterCoeffs.type;
        for (int i = 0; i < n; ++i)
        {
            auto x = vcombine_f32(raw[0][i], raw[1][i]);
            low = vmlaq_f32(low, vsubq_f32(x, low), h);
            gain = vaddq_f32(gain, step);
            x = stage(vsubq_f32(x, low), band1, mem1);
            if (mode == 1)
                x = stage(x, band2, mem2);
            result = vmlaq_f32(tail, x, gain);
            // A vector multiply avoids reloading a scalar lane on Cortex-A9.
            tail = vmulq_f32(tail, vdupq_n_f32(.93f));
            out[i] = add(add(out[i], vget_low_f32(result)), vget_high_f32(result));
        }
        auto store = [](float32x4_t x, Stereo& left, Stereo& right)
        {
            left = vget_low_f32(x);
            right = vget_high_f32(x);
        };
        store(low, u.hp, v.hp);
        store(band1, u.integrator[0], v.integrator[0]);
        store(mem1, u.memory[0], v.memory[0]);
        store(band2, u.integrator[1], v.integrator[1]);
        store(mem2, u.memory[1], v.memory[1]);
        store(result, last, other.last);
        store(tail, residual, other.residual);
        level = vgetq_lane_f32(gain, 0);
        other.level = vgetq_lane_f32(gain, 2);
    }
#endif
    // Separate spans free the NEON registers holding the saw bank for the
    // recursive filters. The scratch buffer is at most one control tick.
    __attribute__((noinline)) void render(Stereo* __restrict out, int n, const SawShape& shape,
                                          const uint32_t* fm = nullptr)
    {
        alignas(16) Stereo raw[tickSize];
        saw.generate(raw, n, shape, fm);
        StereoFilter state = filterState;
        Stereo gain = both(level);
        const Stereo step = both(gainDelta);
        for (int i = 0; i < n; ++i)
        {
            gain = add(gain, step);
            auto filtered = state.run(raw[i], hp, filterCoeffs);
#if defined(__ARM_NEON)
            last = vmul_f32(filtered, gain);
#else
            last = scale(filtered, gain[0]);
#endif
            last = add(last, residual);
            residual = scale(residual, .93f);
            out[i] = add(out[i], last);
        }
        level = gain[0];
        filterState = state;
    }
};
} // namespace mist
