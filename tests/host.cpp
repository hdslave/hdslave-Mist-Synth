// Exercise the public CLAP boundary, plus the voicing and clock primitives.
#include "engine.h"
#include "../tools/expand.h"
#include "presets.h"
#include "png.h"
#include "wav.h"
#include "xy.h"
#include <clap/clap.h>
#include <clap/factory/preset-discovery.h>
#include <sixteen/screen.h>
#include <sixteen/transpose.h>
#include <cassert>
#include <dlfcn.h>
#include <string>
#include <tuple>

using namespace mist;
extern "C" __attribute__((noinline)) void startCount()
{
    asm volatile("nop" ::: "memory");
}
extern "C" __attribute__((noinline)) void endCount()
{
    asm volatile("nop" ::: "memory");
}

struct Host
{
    clap_host host{};
    const clap_plugin* plug;
    const clap_plugin_params* params;
    const clap_plugin_state* state;
    const sixteen_plugin_screen_t* screen;
    const sixteen_plugin_transpose_t* transpose;
    const clap_plugin_preset_load* load;
    std::vector<clap_event_note> notes;
    clap_input_events in{};
    clap_output_events out{};
    int changed = 0;
    static inline int marks = 0; // How often the plug-in called the project edited.
    static inline int rescans = 0;
    static inline int presets = 0; // How often it reported a preset as loaded.
    int64_t now = 0;
    double tempo = 138;
    std::vector<float> l, r;
    void* handle;
    const clap_plugin_entry* entry;
    Host(const char* path)
    {
        handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!handle)
            std::fprintf(stderr, "%s\n", dlerror());
        assert(handle);
        entry = static_cast<const clap_plugin_entry*>(dlsym(handle, "clap_entry"));
        assert(entry && entry->init(path));
        auto* factory = static_cast<const clap_plugin_factory*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
        assert(factory && factory->get_plugin_count(factory) == 1);
        const auto* desc = factory->get_plugin_descriptor(factory, 0);
        assert(desc && !std::strcmp(desc->id, "com.hdslave.mist"));
        auto* discovery = static_cast<const clap_preset_discovery_factory*>(
            entry->get_factory(CLAP_PRESET_DISCOVERY_FACTORY_ID));
        assert(discovery && discovery->count(discovery) == 1);
        const auto* provider = discovery->get_descriptor(discovery, 0);
        assert(provider && !std::strcmp(provider->id, "com.hdslave.mist.presets"));
        host.clap_version = CLAP_VERSION;
        host.name = "Panel test";
        host.get_extension = [](const clap_host*, const char* id) -> const void*
        {
            static const clap_host_state edits{[](const clap_host*) { ++marks; }};
            static const clap_host_preset_load named{
                [](const clap_host*, uint32_t, const char*, const char*, int32_t, const char*) {},
                [](const clap_host*, uint32_t, const char*, const char*) { ++presets; }};
            static const clap_host_params params{
                [](const clap_host*, clap_param_rescan_flags flags)
                {
                    assert(flags == CLAP_PARAM_RESCAN_VALUES);
                    ++rescans;
                },
                nullptr, nullptr};
            if (!std::strcmp(id, CLAP_EXT_STATE))
                return &edits;
            if (!std::strcmp(id, CLAP_EXT_PRESET_LOAD))
                return &named;
            return !std::strcmp(id, CLAP_EXT_PARAMS) ? &params : nullptr;
        };
        plug = factory->create_plugin(factory, &host, "com.hdslave.mist");
        assert(plug && plug->init(plug));
        screen = static_cast<const sixteen_plugin_screen_t*>(plug->get_extension(plug, SIXTEEN_EXT_SCREEN));
        transpose = static_cast<const sixteen_plugin_transpose_t*>(plug->get_extension(plug, SIXTEEN_EXT_TRANSPOSE));
        assert(transpose && transpose->struct_size == sizeof(*transpose));
        assert(transpose->version == SIXTEEN_TRANSPOSE_VERSION && transpose->set_transpose);
        params = static_cast<const clap_plugin_params*>(plug->get_extension(plug, CLAP_EXT_PARAMS));
        load = static_cast<const clap_plugin_preset_load*>(plug->get_extension(plug, CLAP_EXT_PRESET_LOAD));
        state = static_cast<const clap_plugin_state*>(plug->get_extension(plug, CLAP_EXT_STATE));
        assert(screen && params && load && state && params->count(plug) == paramCount);
        assert(plug->activate(plug, 44100, 1, 4096) && plug->start_processing(plug));
        in.ctx = this;
        in.size = [](const clap_input_events* e) { return uint32_t(static_cast<Host*>(e->ctx)->notes.size()); };
        in.get = [](const clap_input_events* e, uint32_t i) -> const clap_event_header*
        { return &static_cast<Host*>(e->ctx)->notes.at(i).header; };
        out.ctx = this;
        out.try_push = [](const clap_output_events* e, const clap_event_header* h)
        {
            if (h->type == CLAP_EVENT_PARAM_VALUE)
                ++static_cast<Host*>(e->ctx)->changed;
            return true;
        };
    }
    ~Host()
    {
        plug->stop_processing(plug);
        plug->deactivate(plug);
        plug->destroy(plug);
        entry->deinit();
        dlclose(handle);
    }
    void sound(int index)
    {
        assert(load->from_location(plug, CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN, nullptr, presetTable[index].key));
    }
    double value(Id id)
    {
        double v = 0;
        assert(params->get_value(plug, id, &v));
        return v;
    }
    void set(Id id, float value)
    {
        clap_event_param_value v{};
        v.header = {sizeof(v), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
        v.param_id = id;
        v.value = value;
        v.key = v.channel = v.port_index = v.note_id = -1;
        clap_input_events a{&v, [](const clap_input_events*) { return 1u; },
                            [](const clap_input_events* e, uint32_t) -> const clap_event_header*
                            { return &static_cast<clap_event_param_value*>(e->ctx)->header; }};
        params->flush(plug, &a, &out);
    }
    void event(uint16_t type, int key, int id = 1, uint32_t delay = 0)
    {
        clap_event_note n{};
        n.header = {sizeof(n), delay, CLAP_CORE_EVENT_SPACE_ID, type, 0};
        n.key = key;
        n.note_id = id;
        n.velocity = .94;
        n.port_index = n.channel = key < 0 ? -1 : 0;
        notes.push_back(n);
    }
    void reset()
    {
        plug->reset(plug);
        now = 0;
        l.clear();
        r.clear();
        notes.clear();
    }
    void play(int total, int block = 64, bool bench = false)
    {
        size_t old = l.size();
        l.resize(old + total);
        r.resize(old + total);
        for (int j = 0; j < total; j += block)
        {
            int n = std::min(total - j, block);
            clap_audio_buffer audio{};
            float* channels[] = {l.data() + old + j, r.data() + old + j};
            audio.data32 = channels;
            audio.channel_count = 2;
            clap_event_transport t{};
            t.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | CLAP_TRANSPORT_IS_PLAYING;
            t.tempo = tempo;
            t.song_pos_beats = std::llround(now * tempo / (44100 * 60) * CLAP_BEATTIME_FACTOR);
            clap_process b{};
            b.audio_outputs = &audio;
            b.audio_outputs_count = 1;
            b.frames_count = n;
            b.in_events = &in;
            b.out_events = &out;
            b.transport = &t;
            b.steady_time = now;
            if (bench)
                startCount();
            auto status = plug->process(plug, &b);
            if (bench)
                endCount();
            assert(status != CLAP_PROCESS_ERROR);
            notes.clear();
            now += n;
        }
    }
    std::vector<uint32_t> picture(const char* name = nullptr)
    {
        std::vector<uint32_t> pixels(790 * 285, 0xfeedbeef);
        sixteen_screen_surface_t s{sizeof(s), 2, pixels.data(), 780, 285, 790, 0, 100};
        sixteen_screen_rect_t d{};
        assert(screen->render(plug, &s, true, &d, 1) == 1 && d.width == 780 && d.height == 285);
        for (int y = 0; y < 285; ++y)
            for (int x = 780; x < 790; ++x)
                assert(pixels[y * 790 + x] == 0xfeedbeef);
        if (name)
            assert(writePng(("build/" + std::string(name) + ".png").c_str(), pixels.data(), 780, 285, 790));
        return pixels;
    }
    // Replay only the reported rectangles onto a host's previous copy.
    // A fresh destination must recover the identical frame on force_full.
    unsigned update(std::vector<uint32_t>& pixels, unsigned capacity, bool partial = false)
    {
        auto shown = pixels;
        sixteen_screen_surface_t s{sizeof(s), 2, pixels.data(), 780, 285, 790, 0, 100};
        sixteen_screen_rect_t d[SIXTEEN_SCREEN_MAX_DIRTY]{};
        auto n = screen->render(plug, &s, false, d, capacity);
        assert(n <= capacity);
        unsigned area = 0;
        for (unsigned i = 0; i < n; ++i)
        {
            auto a = d[i];
            assert(a.x >= 0 && a.y >= 0 && a.width && a.height && a.x + a.width <= 780 && a.y + a.height <= 285);
            area += a.width * a.height;
            for (int y = a.y; y < a.y + a.height; ++y)
            {
                auto start = y * 790 + a.x;
                std::copy_n(pixels.data() + start, a.width, shown.data() + start);
            }
        }
        if (partial)
            assert(area > 0 && area < 780 * 285 / 2);
        assert(shown == pixels && shown == picture());
        return area;
    }
    void tap(int x, int y)
    {
        assert(screen->touch(plug, 0, x, y));
        assert(screen->touch(plug, 2, x, y));
    }
    void wakeTest(const std::vector<uint32_t>& base)
    {
        // Draw across the glass from the title, without editing a control.
        auto next = base, presented = base;
        sixteen_screen_surface_t s{sizeof(s), 2, next.data(), 780, 285, 790, 0, UINT32_MAX - 110};
        auto render = [&](unsigned capacity)
        {
            sixteen_screen_rect_t d[SIXTEEN_SCREEN_MAX_DIRTY]{};
            auto n = screen->render(plug, &s, false, d, capacity);
            assert(n <= capacity);
            for (unsigned i = 0; i < n; ++i)
            {
                auto a = d[i];
                assert(a.x >= 0 && a.y >= 0 && a.width && a.height && a.x + a.width <= 780 && a.y + a.height <= 285);
                if (capacity > 1)
                    assert(a.width * a.height < 780 * 285 / 4);
                for (int y = a.y; y < a.y + a.height; ++y)
                    std::copy_n(next.data() + y * 790 + a.x, a.width, presented.data() + y * 790 + a.x);
            }
            assert(next == presented);
            auto full = base;
            s.pixels = full.data();
            assert(screen->render(plug, &s, true, d, 1) == 1 && full == next);
            s.pixels = next.data();
            return n;
        };
        auto visible = [&](int x, int y)
        {
            for (int j = std::max(0, y - 12); j <= std::min(284, y + 12); ++j)
                for (int i = std::max(0, x - 12); i <= std::min(779, x + 12); ++i)
                    if (base[j * 790 + i] != next[j * 790 + i])
                        return true;
            return false;
        };
        assert(screen->touch(plug, SIXTEEN_TOUCH_DOWN, 70, 31));
        for (int j = 0; j < 16; ++j)
        {
            // Many input packets per render. The leading edge must arrive
            // on this frame, even when the host throttles the display.
            for (int k = 0; k < 20; ++k)
                assert(screen->touch(plug, SIXTEEN_TOUCH_MOVE, 116 + j * 20 + k, 120));
            s.now_ms += j < 12 ? 33 : 100;
            assert(render(j % 2 ? 16 : 1) && visible(135 + j * 20, 120));
            if (j == 11)
                assert(visible(310, 100) && !visible(135, 120));
        }
        for (int k = 0; k < 8; ++k)
        {
            int x = k & 1 ? 779 : 0, y = k & 2 ? 284 : 0;
            assert(screen->touch(plug, SIXTEEN_TOUCH_MOVE, x, y));
            s.now_ms += 33;
            assert(render(16) && visible(x, y));
        }
        // A stationary finger settles even with a little sensor noise.
        assert(screen->touch(plug, SIXTEEN_TOUCH_MOVE, 778, 283));
        s.now_ms += 500;
        assert(render(16) && next == base);
        assert(render(16) == 0);
        assert(screen->touch(plug, SIXTEEN_TOUCH_MOVE, 552, 118));
        assert(screen->touch(plug, SIXTEEN_TOUCH_UP, 552, 118));
        s.now_ms += 33;
        assert(render(16) && visible(552, 118));
        assert(!screen->touch(plug, SIXTEEN_TOUCH_MOVE, 72, 140));
        s.now_ms += 400;
        assert(render(16) && next == base);
        assert(render(16) == 0);
        puts("PASSED drag wake, coalescing, boundaries, clock wrap, held rest, release and redraw parity");
    }
    void rippleTest()
    {
        tap(747, 265); // The lower-right corner reselects SPACE without changing the preset.
        auto base = picture(), next = base;
        sixteen_screen_surface_t s{sizeof(s), 2, next.data(), 780, 285, 790, 0, 0};
        sixteen_screen_rect_t d[16]{};
        // Touch the pool, then exercise wraparound, rapid retriggers and
        // the upper corners. UP is independent of the animation lifetime.
        uint32_t now = UINT32_MAX - 60;
        for (int x : {390, 0, 779, 390})
        {
            int y = x == 390 ? 125 : x == 779 ? 284 : 0;
            screen->touch(plug, SIXTEEN_TOUCH_DOWN, x, y);
            screen->touch(plug, SIXTEEN_TOUCH_UP, x, y);
            s.now_ms = now;
            screen->render(plug, &s, false, d, 16);
            assert(next == base);
            for (int j = 1; j <= (x == 390 ? 14 : 4); ++j)
            {
                auto prev = next;
                s.now_ms = now += 33;
                assert(screen->render(plug, &s, false, d, 1) == 1);
                auto a = d[0];
                assert(a.x >= 0 && a.y >= 0 && a.width <= 113 && a.height <= 113 && a.x + a.width <= 780 &&
                       a.y + a.height <= 285);
                for (int i = a.y; i < a.y + a.height; ++i)
                    std::copy_n(next.data() + 790 * i + a.x, a.width, prev.data() + 790 * i + a.x);
                assert(prev == next);
                if (j == 3)
                    assert(next != base);
            }
        }
        s.now_ms = now + 100;
        assert(screen->render(plug, &s, false, d, 1) == 1 && next == base);
        assert(screen->render(plug, &s, false, d, 1) == 0);
        wakeTest(base);
        tap(32, 265);
        puts("PASSED ripple clipping, retrigger, time wrap, rectangle coverage and idle restore");
    }
    // The pictures of the sound pages: keys set their choice, drags follow the finger from where it landed.
    template <class F> void gestures(F page)
    {
        auto drag = [&](int x, int y, std::initializer_list<std::pair<int, int>> path)
        {
            assert(screen->touch(plug, SIXTEEN_TOUCH_DOWN, x, y));
            for (auto [dx, dy] : path)
                assert(screen->touch(plug, SIXTEEN_TOUCH_MOVE, x + dx, y + dy));
            assert(screen->touch(plug, SIXTEEN_TOUCH_UP, x, y));
        };
        // Everything but the named settings must stay where it was.
        auto all = [&]
        {
            std::vector<double> v(paramCount);
            for (int i = 0; i < int(paramCount); ++i)
                v[i] = value(Id(i));
            return v;
        };
        auto near = [](double a, double b) { return std::abs(a - b) < .01; };
        struct Keys
        {
            int page, column, across, down, count;
        };
        for (auto [i, column, across, down, count] :
             {Keys{2, 0, 2, 4, 8}, Keys{2, 1, 3, 3, 9}, Keys{5, 4, 1, 3, 3}, Keys{6, 0, 1, 4, 4}, Keys{8, 0, 1, 4, 4},
              Keys{8, 1, 3, 5, 14}, Keys{9, 0, 1, 4, 4}, Keys{9, 1, 3, 5, 14}, Keys{10, 1, 3, 5, 14},
              Keys{11, 1, 3, 5, 14}})
        {
            page(i);
            const Id id = control(i, column, 0);
            const double first = value(id);
            for (int k = 0; k < across * down; ++k)
            {
                const int x = column * 130 + 130 * (2 * (k % across) + 1) / (2 * across);
                const int y = 53 + 187 * (2 * (k / across) + 1) / (2 * down);
                auto before = all();
                tap(x, y);
                if (k < count)
                    before[id] = k;
                assert(before == all());
                const int edits = marks;
                tap(x, y); // The lit key changes nothing.
                assert(before == all() && marks == edits);
                // The finger may slide onto another key before it lifts.
                drag(x, y, {{12, 9}, {-30, 40}, {60, -20}});
                assert(before == all());
            }
            set(id, first);
        }
        struct Pull
        {
            int page, x, y, dx, dy; // past the first eight pixels
            Id id;
            double change;
            Id second = paramCount;
            double other = 0;
        };
        const Pull pulls[] = {
            {5, 65, 123, 23, -30, detune, 10, mix, 20},
            {5, 200, 180, -46, 15, detune, -20, mix, -10},
            {5, 325, 150, 20, -30, spread, 100 / 3.}, // up and right both add
            {5, 455, 150, 0, 15, sub, -10},
            {5, 715, 150, 0, -15, volume, 10},
            {6, 200, 170, 37, -13, cutoff, 10, resonance, 10},
            {6, 300, 65, 53, 40, contour, 25},
            {6, 585, 150, 0, -30, tracking, 20},
            {6, 715, 150, 0, -30, sensitivity, 20},
            {7, 325, 120, 60, 30, sustain, -20},
            {8, 325, 150, 40, -36, Id(shape1 + 2), 50},
            {8, 455, 150, 0, 36, Id(shape1 + 3), -50},
            {8, 585, 150, 0, -36, Id(shape1 + 4), 50},
            {8, 715, 150, 24, 0, Id(shape1 + 5), 50},
            {9, 715, 150, 0, -36, Id(shape2 + 5), 50},
            {10, 65, 150, 0, -30, chorus, 20},
            {10, 325, 150, 0, -30, echo, 20},
            {10, 585, 150, 0, 15, feedback, -9.3},
            {10, 715, 150, 0, -30, reverb, 18},
            {11, 65, 150, 0, -30, phaseMix, 20},
            {11, 325, 150, 0, -30, phaseFeedback, 20},
            {11, 455, 150, 0, -30, size, 20},
            {11, 715, 150, 30, 0, shimmer, 20},
        };
        for (const auto& g : pulls)
        {
            page(g.page);
            const double was = value(g.id), other = g.second == paramCount ? 0 : value(g.second);
            const auto& a = paramTable[g.id];
            set(g.id, (a.min + a.max) / 2);
            if (g.second != paramCount)
                set(g.second, 50);
            auto start = all();
            const int ex = g.dx > 0 ? 8 : g.dx < 0 ? -8 : 0, ey = g.dy > 0 ? 8 : g.dy < 0 ? -8 : 0;
            tap(g.x, g.y);
            drag(g.x, g.y, {{ex, ey}, {ex / 2, ey / 2}});
            assert(start == all());
            // The first eight pixels steady a tap. The drag starts from there.
            drag(g.x, g.y, {{ex, ey}, {ex * 2, ey * 2}, {g.dx + ex, g.dy + ey}});
            auto end = all();
            assert(near(end[g.id], start[g.id] + g.change));
            if (g.second != paramCount)
                assert(near(end[g.second], start[g.second] + g.other));
            end[g.id] = start[g.id];
            if (g.second != paramCount)
                end[g.second] = start[g.second];
            assert(start == end);
            // Beyond the end the value holds, and the project does not count as edited.
            const float limit = g.change > 0 ? a.max : a.min;
            set(g.id, limit);
            if (g.second != paramCount)
                set(g.second, g.other > 0 ? paramTable[g.second].max : paramTable[g.second].min);
            const int edits = marks;
            const int far = std::min(g.dx * 2 + ex, 779 - g.x);
            drag(g.x, g.y, {{ex * 2, ey * 2}, {g.dx + ex, g.dy + ey}, {far, g.dy * 2 + ey}});
            assert(value(g.id) == limit && marks == edits);
            set(g.id, was);
            if (g.second != paramCount)
                set(g.second, other);
        }
        // Times follow the bead: a third root spreads the short ones. Attacks grow away from their peak.
        for (auto [id, x, way] : {std::tuple{attack, 65, -1}, std::tuple{decay, 195, 1}, std::tuple{release, 455, 1},
                                  std::tuple{sweep, 585, -1}, std::tuple{fall, 715, 1}, std::tuple{tail, 585, 1}})
        {
            page(id == tail ? 11 : 7);
            const auto& a = paramTable[id];
            const double was = value(id), held = value(sustain);
            const int span = id == tail ? 150 : 110;
            set(id, a.min);
            drag(x, 150, {{way * 20, 0}, {way * (8 + span / 2), 0}});
            assert(near(value(id), a.min + (a.max - a.min) * .125));
            drag(x, 150, {{way * 20, 0}, {way * (8 + span / 2), 0}});
            assert(std::abs(value(id) - a.max) < .01 * a.max);
            assert(value(sustain) == held);
            set(id, was);
        }
        // A new sound ends the drag, so the finger cannot pull it back to the old one.
        page(5);
        sound(1);
        assert(screen->touch(plug, SIXTEEN_TOUCH_DOWN, 65, 150));
        assert(screen->touch(plug, SIXTEEN_TOUCH_MOVE, 90, 120));
        assert(screen->selector_turn(plug, 1));
        const auto fresh = all();
        const int edits = marks;
        screen->touch(plug, SIXTEEN_TOUCH_MOVE, 100, 110);
        screen->touch(plug, SIXTEEN_TOUCH_UP, 100, 110);
        assert(fresh == all() && marks == edits);
        sound(0);
        // The middle of a setting that runs both ways is easy to find again.
        page(8);
        const Id both = Id(shape1 + 3);
        const double was = value(both);
        set(both, 50);
        drag(455, 150, {{0, 20}, {0, 8 + 37}});
        assert(value(both) == 0);
        set(both, was);
        // A finger that drifts during a tap on a stepped setting steps it once; further on it drags, from there.
        page(2);
        const double octaves = value(arpRange);
        set(arpRange, 1);
        for (int y : {80, 230})
            for (int dy : {-25, -6, 12, 18})
            {
                drag(360, y, {{3, dy / 2}, {3, dy}, {3, dy / 2}});
                assert(value(arpRange) == 2);
                drag(290, y, {{3, dy / 2}, {3, dy}, {3, dy / 2}});
                assert(value(arpRange) == 1);
            }
        tap(290, 150); // Below the first choice comes the last.
        assert(value(arpRange) == 3);
        tap(360, 150);
        assert(value(arpRange) == 1);
        drag(360, 200, {{0, -10}, {0, -26}, {0, -35}}); // ten pixels past the drift: one more
        assert(value(arpRange) == 3);
        set(arpRange, octaves);
        page(10);
        const double gap = value(echoTime);
        set(echoTime, 4);
        tap(500, 150);
        assert(value(echoTime) == 5);
        tap(410, 230);
        assert(value(echoTime) == 4);
        set(echoTime, gap);
        page(5);
        tap(585, 80);
        assert(value(subWave) == 0);
    }
    void panel()
    {
        reset();
        sound(0);
        screen->on_open(plug, 780, 285);
        event(CLAP_EVENT_NOTE_ON, 60);
        play(17400);
        const char* names[] = {"gate", "pulse", "arp",  "pads", "play",  "saw",   "filter",
                               "env",  "lfo1",  "lfo2", "echo", "space", "shape", "mod"};
        static_assert(std::size(names) == pageCount);
        auto page = [&](int i)
        {
            if (i < tabCount)
                tap(65 * i + 32, 265);
            else
                tap(i == shapePage ? 364 : 502, 25);
        };
        for (int i = 0; i < pageCount; ++i)
        {
            page(i);
            picture(names[i]);
        }
        tap(740, 25);
        for (int i = 0; i < pageCount; ++i)
        {
            page(i);
            picture(("guide-" + std::string(names[i])).c_str());
        }
        page(0);
        tap(25, 219);
        assert(value(pattern) == 0);
        const auto gate = picture();
        assert(screen->selector_push(plug));
        picture("sounds");
        assert(screen->selector_push(plug) && picture() == gate);
        assert(screen->selector_push(plug));
        tap(740, 25); // There is no guide to the list.
        tap(640, 25); // BACK
        assert(picture() == gate);
        // The host names the preset above the panel and shows the six values below it. The panel repeats neither.
        for (Id id : {swing, edge, depth})
        {
            const float was = value(id);
            set(id, was > 50 ? 20 : 40);
            assert(picture() == gate);
            set(id, was);
        }
        page(3);
        const auto pads = picture();
        sound(2);
        assert(picture() == pads);
        sound(0);
        // The logo and voice lights remain safe places to start a ripple.
        page(0);
        for (int x = 4; x < 290; x += 20)
            tap(x, 25);
        assert(picture() == gate);
        page(shapePage);
        const int beforeShape = changed;
        assert(screen->touch(plug, 0, 0, 243));
        assert(value(detune) == 0 && value(morph) == 0);
        assert(screen->touch(plug, 1, 519, 50));
        assert(screen->touch(plug, 2, 519, 50));
        assert(value(detune) == 100 && value(morph) == 100);
        play(64);
        assert(changed == beforeShape + 2);
        tap(585, 194);
        assert(value(layout) == 1);
        tap(585, 91);
        assert(value(layout) == 0);
        tap(348, 175);
        assert(std::abs(value(detune) - 68) < .1 && std::abs(value(morph) - 27) < .3);
        sound(13);
        assert(value(detune) == 68 && value(morph) == 27 && value(layout) == 1);
        picture("shape-glass");
        sound(0);
        page(modPage);
        for (int i = 0; i < 6; ++i)
        {
            auto id = control(modPage, i, 0);
            auto was = value(id);
            assert(screen->touch(plug, 0, 65 + i * 130, 186));
            assert(screen->touch(plug, 1, 65 + i * 130, 106));
            assert(screen->touch(plug, 2, 65 + i * 130, 106));
            assert(value(id) > was);
        }
        picture("mod-active");
        sound(0);
        gestures(page);
        // Repeat at half size, including the column boundaries and last preset.
        screen->on_close(plug);
        screen->on_open(plug, 390, 142);
        tap(178, 132);
        tap(292, 104);
        assert(value(subWave) == 2);
        assert(screen->selector_push(plug));
        tap(389, 141);
        assert(value(detune) == 53 && value(spread) == 99 && value(morph) == 78);
        screen->on_close(plug);
        screen->on_open(plug, 780, 285);
        // The last row of sounds also owns the three trailing lines of pixels.
        for (int i = 0; i < 4; ++i)
        {
            assert(screen->selector_push(plug));
            tap(97 + i * 195, 284);
            Patch chosen, now;
            for (int k = 0; k < int(paramCount); ++k)
                chosen[k] = now[k] = value(Id(k));
            toneOf(presetTable[12 + i], chosen.data());
            assert(chosen == now);
            for (int k = 0; k < i; ++k)
            {
                toneOf(presetTable[12 + k], chosen.data());
                assert(chosen != now);
            }
        }
        // Every edit repaints its pictures and nothing else goes stale.
        for (int i : {2, 5, 6, 7, 8, 9, 10, 11, shapePage, modPage})
        {
            sound(1);
            page(i);
            auto shown = picture();
            for (int k = 0; k < 6; ++k)
            {
                const Id id = control(i, k, 0);
                const auto& a = paramTable[id];
                for (float v : {a.min, a.max, std::round((a.min + a.max) / 2), a.def})
                    if (value(id) != v)
                    {
                        set(id, v);
                        update(shown, SIXTEEN_SCREEN_MAX_DIRTY);
                        tap(740, 25);
                        picture();
                        tap(740, 25);
                        auto fresh = picture();
                        if (shown != fresh)
                            fprintf(stderr, "Page %d column %d value %f first stale pixel %td\n", i, k, v,
                                    std::mismatch(shown.begin(), shown.end(), fresh.begin()).first - shown.begin());
                        assert(shown == fresh);
                    }
            }
        }
        // ECHO draws the reverb with the size and decay that belong to SPACE.
        page(10);
        auto echoes = picture();
        for (Id id : {size, tail})
            for (float v : {paramTable[id].min, paramTable[id].max})
            {
                set(id, v);
                update(echoes, SIXTEEN_SCREEN_MAX_DIRTY);
                page(4);
                picture();
                page(10);
                assert(echoes == picture());
            }
        sound(0);
        // Several settings may move between two frames, by automation or by a bead that holds a pair.
        unsigned dice = 1;
        auto roll = [&](int n) { return int((dice = dice * 1103515245u + 12345u) >> 16) % n; };
        for (int i : {2, 5, 6, 7, 8, 9, 10, 11, shapePage, modPage})
        {
            const int column = roll(6);
            page(i);
            auto shown = picture();
            for (int n = 0; n < 12; ++n)
            {
                for (int k : {(column + n) % 6, roll(6), roll(6)})
                {
                    const auto& a = paramTable[control(i, k, 0)];
                    set(Id(a.id), a.min + (a.max - a.min) * roll(101) / 100.);
                }
                update(shown, SIXTEEN_SCREEN_MAX_DIRTY);
                page(4);
                picture();
                page(i);
                assert(shown == picture());
            }
            sound(0);
        }
        // The arp's light crosses into the next sixteen steps.
        sound(1);
        page(2);
        event(CLAP_EVENT_NOTE_ON, 60, 5);
        play(1200);
        auto rolling = picture();
        for (int i = 0; i < 20; ++i)
        {
            play(5200);
            update(rolling, SIXTEEN_SCREEN_MAX_DIRTY);
        }
        page(5);
        picture();
        page(2);
        assert(rolling == picture("arp-playing"));
        event(CLAP_EVENT_NOTE_CHOKE, -1, -1);
        play(64);
        // The steps show the chord the arp plays: the newest pad's, without a bass at 0, held or released.
        sound(1);
        const float chords[] = {float(value(bank)), float(value(voicing)), float(value(bass))};
        set(bank, 0);
        set(voicing, 0);
        page(2);
        auto held = [&](std::initializer_list<int> pads, float low)
        {
            set(bass, low);
            for (int k : pads)
                event(CLAP_EVENT_NOTE_ON, 59 + k, k);
            play(64);
            auto shown = picture();
            event(CLAP_EVENT_NOTE_OFF, -1, -1);
            play(64);
            assert(shown == picture());
            shown.erase(shown.begin(), shown.begin() + 53 * 790); // The lamps in the header count voices.
            return shown;
        };
        assert(held({1}, 100) != held({12}, 100)); // five notes and six
        assert(held({1, 12}, 100) == held({12}, 100) && held({12, 1}, 100) == held({1}, 100));
        assert(held({12}, 0) != held({12}, 100));
        assert(held({12}, 0) == held({1}, 100)); // five without the bass
        // A sound leaves the chords alone, and the audio references play them.
        set(bank, chords[0]);
        set(voicing, chords[1]);
        set(bass, chords[2]);
        sound(0);
        // Compare incremental playback redraws with a freshly painted page.
        for (int i : {0, 1, 2, 3})
        {
            sound(i == 2 ? 1 : 0);
            event(CLAP_EVENT_NOTE_ON, 60, 5);
            play(1200);
            page(i);
            auto moved = picture();
            if (i == 3)
                event(CLAP_EVENT_NOTE_ON, 64, 6);
            play(5200);
            update(moved, SIXTEEN_SCREEN_MAX_DIRTY, true);
            page(5);
            picture();
            page(i);
            assert(moved == picture());
            event(CLAP_EVENT_NOTE_CHOKE, -1, -1);
            play(64);
        }
        sound(0);
        assert(screen->selector_turn(plug, 1) && value(cutoff) == 44);
        assert(screen->selector_turn(plug, -1) && value(cutoff) == 73);
        page(0);
        tap(390, 125);
        assert(value(pattern) == 0);
        rippleTest();
        // Sweep the numbered keys across both banks. The pool is inert.
        for (int i = 0; i < 16; ++i)
        {
            int x = (i < 8 ? 25 : 461) + (i % 8) * 42;
            auto id = Id(step0 + i);
            for (int y : {51, 105, 106, 149, 150, 193})
            {
                tap(x, y);
                assert(value(id) == (y < 106 ? 3 : y < 150 ? 2 : 1));
            }
            tap(x, 194);
            assert(value(id) == 0);
            tap(x, 242);
            assert(value(id) == 3);
            tap(x, 219);
            assert(value(id) == 0);
        }
        sound(0);
        auto retained = picture();
        page(5);
        update(retained, 1);
        set(detune, 44);
        update(retained, SIXTEEN_SCREEN_MAX_DIRTY, true);
        set(detune, 36);
        update(retained, 1, true);
        tap(740, 25);
        update(retained, 1);
        page(4);
        update(retained, SIXTEEN_SCREEN_MAX_DIRTY);
        tap(740, 25);
        update(retained, 1);
        assert(screen->selector_push(plug));
        update(retained, 1);
        assert(screen->selector_push(plug));
        page(0);
        sound(0);
        update(retained, 1);
        puts("PASSED retained surface, partial rectangles, single-region fallback and full refresh");
        puts("PASSED fourteen pages, selector, scaled touches, picture gestures, both gate banks and playback "
             "redraws");
        tap(29, 217);
        play(64);
        assert(value(pattern) == 8 && value(step0) == 0 && changed >= 2);
        tap(226, 265);
        assert(screen->touch(plug, 0, 22, 140));
        play(64);
        screen->on_close(plug);
        event(CLAP_EVENT_NOTE_CHOKE, -1, -1);
        play(64);
        assert(l.back() == 0 && r.back() == 0);
    }
    std::vector<uint8_t> saved()
    {
        std::vector<uint8_t> bytes;
        clap_ostream os{&bytes, [](const clap_ostream* o, const void* data, uint64_t size) -> int64_t
                        {
                            auto* p = static_cast<const uint8_t*>(data);
                            auto& v = *static_cast<std::vector<uint8_t>*>(o->ctx);
                            size = std::min<uint64_t>(3, size);
                            v.insert(v.end(), p, p + size);
                            return size;
                        }};
        assert(state->save(plug, &os));
        return bytes;
    }
    // The selector and the sound list swap the tone alone, and the host hears of an edit. A preset from the host brings
    // its gate, pulse and arp along and is reported as one.
    void tones()
    {
        auto all = [&]
        {
            Patch v;
            for (int i = 0; i < int(paramCount); ++i)
                v[i] = value(Id(i));
            return v;
        };
        screen->on_open(plug, 780, 285);
        sound(0);
        // Selecting the active tone should just dismiss the list, leaving the project clean.
        const int initialMarks = marks, initialScans = rescans, initialLoads = presets;
        assert(screen->selector_push(plug));
        tap(97, 90);
        assert(marks == initialMarks && rescans == initialScans && presets == initialLoads);
        // Let the touch ripple clear before measuring the highlight alone.
        screen->on_close(plug);
        screen->on_open(plug, 780, 285);
        assert(screen->selector_push(plug));
        auto lit = picture();
        auto shown = lit;
        constexpr unsigned tile = 195 * 58;
        set(cutoff, 51);
        assert(update(shown, SIXTEEN_SCREEN_MAX_DIRTY, true) <= tile && shown != lit);
        set(cutoff, 52);
        assert(update(shown, SIXTEEN_SCREEN_MAX_DIRTY) == 0);
        set(cutoff, 73);
        assert(update(shown, SIXTEEN_SCREEN_MAX_DIRTY, true) <= tile && shown == lit);
        // Compare two-tile updates to a complete repaint, including the translucent edges.
        for (int i = 1; i <= presetCount; ++i)
        {
            sound(i % presetCount);
            assert(update(shown, SIXTEEN_SCREEN_MAX_DIRTY, true) <= 2 * tile);
            assert(screen->selector_push(plug));
            picture();
            assert(screen->selector_push(plug));
            assert(shown == picture());
        }
        assert(shown == lit && screen->selector_push(plug));
        // A step entered just before a turn still reaches the host on its next block.
        tap(30, 265);
        tap(29, 217);
        const int events = changed;
        assert(screen->selector_turn(plug, 1));
        play(64);
        assert(value(pattern) == 8 && value(step0) == 0 && changed >= events + 2);
        sound(0);
        for (int i = 0; i < int(paramCount); ++i) // Every setting outside the tone away from its default.
            if (i < int(detune) || (i >= int(step0) && i < int(morph)))
                set(Id(i), paramTable[i].def == paramTable[i].max ? paramTable[i].min : paramTable[i].max);
        const Patch setup = all();
        for (int i = 1; i <= presetCount; ++i)
        {
            const int index = i % presetCount, edits = marks, named = presets, scans = rescans;
            if (i % 2)
                assert(screen->selector_turn(plug, 1));
            else
            {
                assert(screen->selector_push(plug));
                tap(97 + index % 4 * 195, 79 + index / 4 * 58);
            }
            Patch expected = setup, factory{};
            presetValuesOf(presetTable[index], factory.data());
            std::copy(factory.begin() + detune, factory.begin() + shimmer + 1, expected.begin() + detune);
            std::copy(factory.begin() + morph, factory.end(), expected.begin() + morph);
            assert(all() == expected && marks == edits + 1 && rescans == scans + 1 && presets == named);
        }
        // A project opens on its tone, whatever its pads and gate, so the selector goes on from there.
        assert(screen->selector_turn(plug, 4));
        const auto stored = saved();
        sound(0);
        assert(restore(stored));
        assert(screen->selector_turn(plug, 1));
        Patch expected = setup;
        toneOf(presetTable[5], expected.data());
        assert(all() == expected);
        // From a custom tone that no longer matches a tile, begin at the first or last tone.
        set(cutoff, 51);
        const auto custom = saved();
        assert(screen->selector_turn(plug, 1) && value(cutoff) == 73);
        set(cutoff, 51);
        assert(screen->selector_turn(plug, -1) && value(cutoff) == 76);
        assert(restore(custom) && screen->selector_turn(plug, 1) && value(cutoff) == 73);
        assert(restore(custom) && screen->selector_turn(plug, -1) && value(cutoff) == 76);
        // Host edits can also bring back an exact tone without ever selecting its tile.
        for (unsigned i = detune; i < paramCount; ++i)
            if (toneParam(i))
                set(Id(i), paramTable[i].def);
        assert(screen->selector_turn(plug, 1) && value(cutoff) == 44);
        const int named = presets;
        sound(1);
        expected = setup;
        presetValuesOf(presetTable[1], expected.data());
        assert(all() == expected && value(arp) == 3 && value(depth) == 0 && presets == named + 1);
        for (int i = 0; i < int(pattern); ++i)
            set(Id(i), paramTable[i].def);
        sound(0);
        screen->on_close(plug);
        puts("PASSED tones under the same pads, gate and arp, and presets that bring their own");
    }
    // Exhaust the host queue before each part of a panel gesture. A load can replace its
    // parameter while the host is making room, but must always balance BEGIN and END.
    void blockedEdits()
    {
        struct Queue
        {
            int room;
            Id id;
            int begins = 0, values = 0, ends = 0;
        } queue{};
        clap_output_events limited{&queue, [](const clap_output_events* out, const clap_event_header* event)
        {
            auto& q = *static_cast<Queue*>(out->ctx);
            if (q.room-- <= 0)
                return false;
            if (event->type == CLAP_EVENT_PARAM_VALUE)
            {
                assert(reinterpret_cast<const clap_event_param_value*>(event)->param_id == q.id);
                assert(q.begins == 1 && !q.ends);
                ++q.values;
            }
            else
            {
                assert(reinterpret_cast<const clap_event_param_gesture*>(event)->param_id == q.id);
                if (event->type == CLAP_EVENT_PARAM_GESTURE_BEGIN)
                    ++q.begins;
                else
                {
                    assert(event->type == CLAP_EVENT_PARAM_GESTURE_END && q.begins == 1);
                    ++q.ends;
                }
            }
            return true;
        }};
        auto flush = [&] { params->flush(plug, &in, &limited); };
        screen->on_open(plug, 780, 285);
        for (int room : {0, 1, 2})
        {
            sound(0);
            tap(356, 265);
            tap(585, 208);
            assert(value(subWave) == 2);
            queue = {room, subWave};
            flush();
            assert(screen->selector_turn(plug, 1) && value(subWave) == 0);
            queue.room = 10;
            flush();
            assert(queue.begins == (room > 0) && queue.ends == queue.begins && queue.values == (room == 2));
        }
        enum Load { toneOnly, presetThenTone, stateThenTone };
        for (Load loadKind : {toneOnly, presetThenTone, stateThenTone})
        {
            sound(0);
            const auto bytes = saved();
            tap(162, 265);
            tap(100, 75);
            assert(value(arp) == 1);
            queue = {1, arp};
            flush();
            if (loadKind == presetThenTone)
                sound(0);
            if (loadKind == stateThenTone)
                assert(restore(bytes));
            assert(screen->selector_turn(plug, 1));
            queue.room = 10;
            flush();
            // A tone keeps the arp edit. A preceding preset or state load replaces it.
            assert(queue.begins == 1 && queue.ends == 1 && queue.values == (loadKind == toneOnly));
            assert(value(arp) == (loadKind == toneOnly));
        }
        sound(0);
        screen->on_close(plug);
        puts("PASSED interrupted gestures across tone, preset and project loads");
    }
    // A full host output queue can split a two-axis edit anywhere, including
    // between the first and last words of the edit mask.
    void blockedShape(const char* path)
    {
        Host direct(path);
        screen->on_open(plug, 780, 285);
        tap(364, 25);
        for (int room = 0; room <= 6; ++room)
        {
            for (auto* h : {this, &direct})
            {
                h->reset();
                h->sound(0);
                h->event(CLAP_EVENT_NOTE_ON, 60);
                h->play(128);
            }
            struct Output
            {
                int room, used;
                Id ids[2];
                double values[2];
            } q{room, 0, {detune, morph}, {100, 100}};
            const auto normal = out;
            out = {&q, [](const clap_output_events* stream, const clap_event_header* e)
            {
                auto& q = *static_cast<Output*>(stream->ctx);
                if (!q.room)
                    return false;
                assert(q.used < 6);
                const int axis = q.used / 3, part = q.used % 3;
                if (part == 1)
                {
                    assert(e->type == CLAP_EVENT_PARAM_VALUE);
                    const auto& v = *reinterpret_cast<const clap_event_param_value*>(e);
                    assert(v.param_id == q.ids[axis] && v.value == q.values[axis]);
                }
                else
                {
                    assert(e->type == (part ? CLAP_EVENT_PARAM_GESTURE_END : CLAP_EVENT_PARAM_GESTURE_BEGIN));
                    assert(reinterpret_cast<const clap_event_param_gesture*>(e)->param_id == q.ids[axis]);
                }
                --q.room;
                ++q.used;
                return true;
            }};
            tap(505, 84);
            direct.set(detune, 100);
            direct.set(morph, 100);
            play(1024);
            direct.play(1024);
            assert(l == direct.l && r == direct.r && q.used == room);
            // Give the host only one event per flush until both gestures end.
            for (int i = 0; i < 7; ++i)
            {
                q.room = 1;
                params->flush(plug, &in, &out);
            }
            assert(q.used == 6);
            out = normal;
        }
        sound(0);
        screen->on_close(plug);
        puts("PASSED two-axis sound and ordered gestures at every host queue boundary");
    }
    bool restore(const std::vector<uint8_t>& bytes)
    {
        struct Reader
        {
            const std::vector<uint8_t>& b;
            size_t i = 0;
        } reader{bytes};
        clap_istream is{&reader, [](const clap_istream* i, void* out, uint64_t n) -> int64_t
                        {
                            auto& x = *static_cast<Reader*>(i->ctx);
                            n = std::min<uint64_t>({2, n, x.b.size() - x.i});
                            std::memcpy(out, x.b.data() + x.i, n);
                            x.i += n;
                            return n;
                        }};
        return state->load(plug, &is);
    }
    void roundTrip()
    {
        auto bytes = saved();
        sound(1);
        assert(value(pattern) == 0);
        assert(restore(bytes));
        assert(value(pattern) == 8 && value(step0) == 0);
        auto legacy = bytes;
        const uint32_t count = 92;
        legacy.resize(12 + count * 8);
        std::memcpy(legacy.data() + 8, &count, sizeof(count));
        sound(14);
        set(fine, -34);
        const auto fmPatch = saved();
        assert(restore(legacy) && value(pattern) == 8 && value(step0) == 0);
        for (unsigned id = morph; id < paramCount; ++id)
            assert(value(Id(id)) == paramTable[id].def);
        assert(restore(fmPatch) && saved() == fmPatch && value(fine) == -34 && value(fmDepth) == 93);
        assert(restore(bytes));
        bytes.pop_back();
        assert(!restore(bytes));
        puts("PASSED 92-parameter legacy recall, default bypass and extended state round trip");
        set(bank, 0);
        set(original, 14);
        sound(0);
        assert(value(bank) == 0 && value(original) == 14);
        set(bank, 2);
        set(mood, 0);
    }
    uint64_t passage(int index, int block)
    {
        reset();
        sound(index);
        event(CLAP_EVENT_NOTE_ON, 60);
        play(16873, block);
        event(CLAP_EVENT_NOTE_ON, 61, 2);
        event(CLAP_EVENT_NOTE_OFF, 60);
        play(8451, block);
        event(CLAP_EVENT_NOTE_OFF, 61, 2);
        play(2631, block);
        return checksum();
    }
    uint64_t checksum()
    {
        uint64_t hash = 1469598103934665603ull;
        float peak = 0;
        for (auto* side : {&l, &r})
            for (float x : *side)
            {
                assert(std::isfinite(x) && std::abs(x) <= 1.0001f);
                peak = std::max(peak, std::abs(x));
                uint32_t bits;
                std::memcpy(&bits, &x, 4);
                hash = (hash ^ bits) * 1099511628211ull;
            }
        assert(peak > .01f);
        return hash;
    }
    void stack()
    {
        reset();
        sound(0);
        set(arp, 7);
        set(arpDiv, 0);
        set(arpSwing, 17);
        set(arpWidth, 79);
        set(release, 620);
        set(filter, 1);
        set(target, 2);
        set(pattern, 4);
        set(swing, 9);
        set(pump, 46);
        set(pitch2, 8);
        set(tone2, 10);
        set(amp1, 12);
        set(phaseMix, 35);
        set(chorus, 42);
        set(echo, 42);
        set(feedback, 65);
        set(reverb, 34);
        set(tail, 6);
        set(shimmer, 39);
        event(CLAP_EVENT_NOTE_ON, 60);
    }
    void bench(const std::string& scene)
    {
        screen->on_open(plug, 780, 285);
        stack();
        bool cache = scene == "cache";
        const bool fmHit = scene == "xyfmhit";
        const bool xyHit = scene == "xyhit" || fmHit;
        const bool xy =
            scene == "xy" || scene == "xyarp" || scene == "xytone" || scene == "xyshape" || scene == "xyfm";
        if (xy || xyHit)
        {
            tap(640, 25);
            if (scene == "xyarp" || scene == "xytone")
                tap(60, scene == "xyarp" ? 120 : 167);
            if (scene == "xyshape" || scene == "xyfm" || fmHit)
            {
                tap(60, 214);
                set(layout, 1);
                set(morph1, 38);
                set(detune2, -22);
                if (scene == "xyfm" || fmHit)
                    set(fmDepth, 142);
            }
        }
        const bool editor = scene == "shapepage";
        if (editor)
            tap(364, 25);
        const int spacing = scene == "shapefm1" ? 1 : scene == "shapefm2" ? 2 : 0;
        if (spacing)
            for (Id id : {morph, layout, fmDepth})
                set(id, factoryPatches[14][id]);
        bool split = scene == "split";
        if (scene == "pad")
            set(arp, 0);
        if (scene == "reset")
        {
            play(64 * 280, 64);
            stack(); // The previous room, delay, chorus and pitch shifter all contain audio.
        }
        else if (!cache)
            play(64 * 2500, 256);
        // The same automation value splits a block without changing the patch.
        // Skip note replacements while the fixture supplies these events.
        const auto originalInput = in;
        struct Automation
        {
            std::array<clap_event_param_value, 64> events{};
            uint32_t count = 0;
        } automation;
        if (spacing)
        {
            automation.count = 64 / spacing;
            for (uint32_t j = 0; j < automation.count; ++j)
            {
                auto& e = automation.events[j];
                e.header = {sizeof(e), uint32_t(j * spacing), CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
                e.param_id = morph;
                e.value = value(morph);
                e.note_id = e.port_index = e.channel = e.key = -1;
            }
            in = {&automation,
                  [](const clap_input_events* e) { return static_cast<const Automation*>(e->ctx)->count; },
                  [](const clap_input_events* e, uint32_t i)
                  { return &static_cast<const Automation*>(e->ctx)->events[i].header; }};
        }
        const int warm = scene == "reset" ? 0 : 48;
        for (int i = 0; i < (cache || xyHit ? 129 : warm + 480); ++i)
        {
            auto replace = [&](int at, int pad)
            {
                event(CLAP_EVENT_NOTE_OFF, -1, -1, at);
                event(CLAP_EVENT_NOTE_ON, 60 + pad % 16, i * 64 + at + 2, at);
            };
            if (!spacing && (split || (i && i % 80 == 48) || (scene == "reset" && i == 1)))
            {
                int offset = split ? 1 + i % 15 : 7;
                replace(offset, i / 8 + 1);
                if (scene == "burst" || cache || xyHit)
                    replace(offset + 12, i / 8 + 2);
            }
            // Move the pad on callback 128, just before chord replacements
            // at samples 7 and 19. Cross a rate boundary in Both or change
            // detune and shape under FM. Keep the FX tails hot.
            if (xyHit && i % 23 == 13)
                assert(screen->touch(plug, i == 13 ? 0 : 1, 164 + i / 23 * 60, 230 - i / 23 * 28));
            if (editor && i % 23 == 0)
                assert(screen->touch(plug, i ? 1 : 0, 15 + i / 23 * 22, 150 + int(66 * std::sin(.018 * i))));
            if (xy && i % 23 == 0)
                assert(screen->touch(plug, i ? 1 : 0, 152 + i / 23 * 27, 150 + int(66 * std::sin(.018 * i))));
            play(64, 64, i >= warm);
        }
        in = originalInput;
        printf("%s stereo %016llx\n", scene.c_str(), (unsigned long long)checksum());
        screen->on_close(plug);
    }
    uint64_t stress(int block, const std::string& path = "")
    {
        stack();
        for (int i = 0; i < 14; i++)
        {
            play(i % 3 == 1 ? 12 : 19483, block);
            event(CLAP_EVENT_NOTE_OFF, -1, -1);
            event(CLAP_EVENT_NOTE_ON, 60 + (3 * i + 1) % 16, i + 2);
        }
        play(65817, block);
        event(CLAP_EVENT_NOTE_OFF, -1, -1);
        play(19517, block);
        if (!path.empty())
            assert(writeWav(path.c_str(), l, r, 44100));
        return checksum();
    }
    // Dry tones isolate oscillator and filter changes from the synced effects.
    void probe(const std::string& dir)
    {
        auto clean = [&]()
        {
            reset();
            sound(0);
            for (Id id : {depth, pump, bounce, tone1, pan2, chorus, echo, reverb, phaseMix, contour, tracking,
                          sensitivity, resonance})
                set(id, 0);
            set(cutoff, 100);
            set(sustain, 100);
            set(volume, 55);
        };
        auto save = [&](const char* name)
        {
            checksum();
            assert(writeWav((dir + "/" + name + ".wav").c_str(), l, r, 44100));
        };
        clean();
        set(mode, 1);
        set(detune, 0);
        set(mix, 0);
        set(sub, 0);
        set(spread, 0);
        event(CLAP_EVENT_NOTE_ON, 93);
        play(66150);
        save("high");
        clean();
        set(mode, 1);
        set(detune, 76);
        set(sub, 0);
        event(CLAP_EVENT_NOTE_ON, 69);
        play(110250);
        save("lead");
        clean();
        set(mode, 0);
        set(cutoff, 82);
        for (int k : {60, 61, 63, 62})
        {
            event(CLAP_EVENT_NOTE_OFF, -1, -1);
            event(CLAP_EVENT_NOTE_ON, k, k);
            play(38348);
        }
        event(CLAP_EVENT_NOTE_OFF, -1, -1);
        play(22050);
        save("open");

        // Four bars of natural beating with gate, sub, modulation and effects off.
        auto hold = [&](bool chord, const char* file)
        {
            clean();
            set(mode, chord ? 0 : 1);
            set(detune, 57);
            set(sub, 0);
            set(cutoff, 82);
            event(CLAP_EVENT_NOTE_ON, chord ? 60 : 69);
            play(int(std::llround(16 * 44100 * 60 / tempo)));
            event(CLAP_EVENT_NOTE_OFF, -1, -1);
            play(11025);
            save(file);
        };
        hold(false, "held-a");
        hold(true, "held-dawn");
    }
    void demos()
    {
        for (int index = 0; index < presetCount; ++index)
        {
            reset();
            sound(index);
            int id = 0;
            for (int k : {60, 61, 63, 62})
            {
                if (id)
                    event(CLAP_EVENT_NOTE_OFF, -1, -1);
                event(CLAP_EVENT_NOTE_ON, k, ++id);
                play(int(std::llround(id * 4 * 44100 * 60 / tempo) - now));
            }
            event(CLAP_EVENT_NOTE_OFF, -1, -1);
            play(66150);
            double sum = 0, cor = 0, peak = 0;
            for (size_t i = 0; i < l.size(); ++i)
            {
                for (double x : {l[i], r[i]})
                {
                    assert(std::isfinite(x));
                    peak = std::max(peak, std::abs(x));
                    sum += x * x;
                }
                cor += l[i] * r[i];
            }
            printf("%-16s peak %+.2f dBFS RMS %+.2f dBFS stereo %.2f\n", presetTable[index].name, 20 * log10(peak),
                   10 * log10(sum / (l.size() * 2)), 2 * cor / sum);
            assert(writeWav(("build/" + std::string(presetTable[index].key) + ".wav").c_str(), l, r, 44100));
        }
    }
};
void harmony()
{
    Patch p{};
    for (auto& a : paramTable)
        p[a.id] = a.def;
    int count = 0;
    for (int b = 0; b < 3; ++b)
    {
        p[bank] = b;
        for (int j = 0; j <= paramTable[original + b].max; ++j)
        {
            p[original + b] = j;
            for (int k = 0; k < (b == 2 ? 25 : 12); ++k)
            {
                if (b == 2)
                    p[shift] = k - 12;
                else
                    p[key] = k;
                for (int i = 0; i < 16; ++i)
                {
                    auto c = chord(p.data(), i);
                    assert(c.count == 8);
                    auto src = performanceChord(progression(p.data()), Voicing::open, int(p[key]), i,
                                                b == 2 ? j + 1 : 0, int(p[shift]));
                    assert((src.note[0] - c.note[0]) % 12 == 0);
                    for (int t = 0; t < src.count; ++t)
                        assert(std::find(c.note, c.note + 8, src.note[t]) != c.note + 8);
                    expand(src);
                    assert(src.hasBass == c.hasBass && !std::memcmp(src.note, c.note, 8));
                    if (!i && b == 2 && !j && k == 12)
                    {
                        printf("Dawn 1 MIDI pitches");
                        for (auto pitch : c.note)
                            printf(" %d", pitch);
                        puts("");
                    }
                    for (int a = 1; a < 8; ++a)
                        assert(c.note[a] > c.note[a - 1]);
                    ++count;
                }
            }
        }
    }
    printf("Checked %d Trance 8 voicings\n", count);
}
void rhythmsTest()
{
    Engine engine;
    engine.prepare(44100);
    for (auto& a : paramTable)
        engine.p[a.id] = a.def;
    float l[64], r[64];
    engine.noteOn(60, 1, 0);
    auto voices = [&]()
    {
        int n = 0;
        for (auto& v : engine.voices)
            if (v.owner)
                ++n;
        return n;
    };
    engine.render(l, r, 64);
    assert(voices() == 8);
    for (int i = 0; i < 120; ++i)
    {
        engine.noteOn(60 + i % 16, 1, 0, i);
        engine.render(l, r, 64);
        assert(voices() == 8);
        for (auto& v : engine.voices)
            assert(v.owner == engine.seq);
        for (int j = 0; j < 64; ++j)
            assert(std::isfinite(l[j]) && std::isfinite(r[j]));
    }
    engine.noteOff(-1, -1, -1, true);
    assert(!voices());
    engine.set(arp, 1);
    engine.transport(true, true, 0, 120);
    engine.noteOn(60, 1, 0);
    engine.render(l, r, 1);
    assert(engine.age == 120 * 8 + 8 + 1);
    assert(engine.lastArp == 0 && engine.stepIndex() == 0);
    // 120 BPM sixteenth notes fall every 5512.5 samples. The second starts
    // on frame 5513 and the third lands exactly at 11025, even across splits.
    auto run = [&](int n)
    {
        while (n > 0)
        {
            int part = std::min(n, 37);
            engine.render(l, r, part);
            n -= part;
        }
    };
    run(5512);
    assert(engine.lastArp == 0);
    run(1);
    assert(engine.lastArp == 1);
    run(5511);
    assert(engine.lastArp == 1);
    run(1);
    assert(engine.lastArp == 2);
    engine.transport(true, true, 3.5, 147);
    run(1);
    assert(engine.stepIndex() == 14 && engine.lastArp == 14);
    engine.transport(true, true, 0, 147);
    run(1);
    assert(!engine.stepIndex() && !engine.lastArp);
    engine.set(arpSwing, 50);
    engine.set(swing, 50);
    engine.set(arpDiv, 3);
    engine.set(division, 3);
    engine.transport(true, true, 0, 147);
    run(7500);
    assert(!engine.lastArp);
    run(1);
    assert(engine.lastArp == 1);
    engine.controller(120, 0, 0);
    assert(engine.asleep);
    engine.set(arp, 0);
    engine.set(mode, 1);
    for (int key = 60; key < 69; ++key)
        engine.noteOn(key, 1, 0);
    run(64);
    assert(voices() == 8);
    engine.controller(123, 0, 0);
    for (auto& v : engine.voices)
        assert(v.released);
    puts("PASSED eight-voice stealing, arp timing, swing, tempo and locate");
}
// The shared signal correction must not wait for a delayed voice or restart
// when that voice is stolen again. Legato must leave phase and filter intact.
void transitionTests()
{
    Engine e;
    e.prepare(44100);
    for (auto& param : paramTable)
        e.p[param.id] = param.def;
    for (Id id : {depth, pump, bounce, tone1, pan2, echo, chorus, reverb, phaseMix})
        e.set(id, 0);
    float l[64], r[64];
    e.noteOn(60, 1, 0);
    for (int i = 0; i < 90; ++i)
        e.render(l, r, 64);
    auto old = e.voices[0];
    e.set(glide, 240);
    e.noteOn(61, 1, 0);
    assert(old.level == e.voices[0].level && old.note == e.voices[0].note);
    assert(!std::memcmp(old.saw.phase, e.voices[0].saw.phase, sizeof(old.saw.phase)));
    e.render(l, r, 64);
    const auto prevL = l[63], prevR = r[63];
    e.set(glide, 0);
    e.set(strum, 12);
    e.noteOn(62, 1, 0);
    e.noteOn(63, 1, 0);
    e.render(l, r, 64);
    assert(std::abs(prevL - l[0]) < .009f && std::abs(prevR - r[0]) < .009f);
    assert(e.voices[1].delay > 0);
    e.set(arp, 7);
    for (int i = 0; i < 32; ++i)
        e.noteOn(60 + i % 16, 1, 0, i + 10);
    e.set(strum, 0);
    auto age = e.age;
    e.set(arp, 0);
    assert(e.age == age + 8);
    for (auto& v : e.voices)
        assert(v.owner == e.seq && !v.delay);
    e.reset();
    e.set(pump, 100);
    e.set(arp, 7);
    e.set(arpDiv, 0);
    e.set(arpSwing, 17);
    e.set(arpWidth, 79);
    e.set(release, 620);
    e.set(phaseMix, 35);
    e.set(chorus, 42);
    e.set(echo, 42);
    e.set(reverb, 34);
    e.set(shimmer, 39);
    e.set(depth, 95);
    e.set(target, 2);
    e.set(filter, 1);
    e.set(pitch2, 8);
    e.set(tone2, 10);
    e.transport(true, true, 0, 138);
    e.noteOn(60, 1, 0);
    bool open = false, closed = false;
    int attacks = 0;
    for (int i = 0; i < 1800; ++i)
    {
        if (i == 700)
            e.transport(true, true, 0, 173);
        if (i == 1100)
            e.transport(true, true, -.5, 119);
        if (i % 211 == 27)
            e.noteOn(60 + i % 16, 1, 0, i);
        auto age = e.age;
        e.render(l, r, 64);
        for (auto& v : e.voices)
            assert(v.owner == e.seq && v.level > 0);
        for (int j = 0; j < 64; ++j)
            assert(std::isfinite(l[j]) && std::isfinite(r[j]) && std::abs(l[j]) <= 1 && std::abs(r[j]) <= 1);
        open |= e.gate > .95f;
        closed |= e.gate < .05f;
        if (e.age != age)
            ++attacks;
    }
    assert(open && closed && attacks > 40);
    printf("PASSED phase continuity, strum handoffs, arp restore, %d stacked attacks and eight voices through gates "
           "and seeks\n",
           attacks);
}

// A reused delay must emit the same interpolation results as a clean one,
// including over the ring seam, automation and one-frame render fragments.
void staleTest()
{
    DelayLine d;
    d.allocate(128);
    for (unsigned at : {0u, 1u, 57u, 127u})
        for (unsigned fill : {0u, 9u, 47u, 88u, 122u, 128u})
            for (float step : {-.75f, -.5f, -.006f, 0.f, .23f, .5f, .61f})
                for (unsigned push : {0u, 1u})
                    for (unsigned n : {1u, 2u, 7u, 16u})
                    {
                        d.at = at;
                        d.fill = fill;
                        std::fill_n(d.data(), 128, -1.f);
                        for (unsigned j = 0; j < fill; ++j)
                            d.data()[(at - 1 - j) & 127] = 1;
                        for (float delay : {32.25f, 67.98f, 104.2f})
                        {
                            d.silenceStaleMoving(delay, step, push, n);
                            for (unsigned i = 0; i < n; ++i, delay += step)
                                for (unsigned tap : {unsigned(delay), unsigned(delay) + 1})
                                {
                                    int age = int(tap) - int(i + push);
                                    assert(d.data()[(at - 1 - age) & 127] == (age < int(fill) ? 1.f : 0.f));
                                }
                        }
                    }
    puts("PASSED effect ring reset and interpolation");
}

// Compare sparse ramps with the full per-tick scan, including the upper
// 32-bit word, overlapping moves, changes after settling and re-priming.
static void rampTest()
{
    Engine engine;
    engine.prepare(44100);
    for (const auto& p : paramTable)
        engine.p[p.id] = p.def;
    Patch reference = engine.p;
    const float factor = 2000.f / engine.rate;
    for (int tick = 0; tick < 1600; ++tick)
    {
        if (tick == 1 || tick == 501)
            for (unsigned id = detune; id < step0; ++id)
                engine.set(id, tick == 1 ? paramTable[id].max : paramTable[id].def);
        if (tick == 80 || tick == 520)
            engine.set(cutoff, tick == 80 ? 21 : 64);
        if (tick == 525)
            engine.panic();
        if (tick == 900)
        {
            engine.set(detune, 63);
            engine.set(shimmer, 51);
        }
        if (!engine.primed)
            reference = engine.p;
        else
            for (unsigned i = detune; i < step0; ++i)
            {
                const float old = reference[i], target = engine.p[i];
                reference[i] = paramTable[i].kind == Kind::continuous ? old + (target - old) * factor : target;
            }
        engine.controlTick();
        assert(engine.smooth == reference);
        SawShape shape;
        shape.update(reference.data());
        const auto& current = engine.mod.shape;
        assert(current.waveform == shape.waveform && current.low == shape.low && current.center == shape.center);
        assert(current.side == shape.side && current.stereo == shape.stereo);
        assert(std::equal(std::begin(shape.ratio), std::end(shape.ratio), current.ratio));
    }
    assert(!engine.smoothing);
    puts("PASSED control ramps and Super Saw shape against a full scan");
}

void stackTest()
{
    Patch patch{};
    for (const auto& a : paramTable)
        patch[a.id] = a.def;
    // Default Mix 77 and Stereo 80 from the original instrument.
    SawShape shape;
    shape.update(patch.data());
    assert(std::abs(shape.center - .5715318f) < 1e-6f);
    assert(std::abs(shape.side - .59578224f) < 1e-6f);
    assert(std::abs(shape.stereo - .38130064f) < 1e-6f);

    Saw a;
    uint32_t seed = 17;
    a.restart(seed);
    uint32_t expected = 17;
    for (auto phase : a.phase)
    {
        expected = expected * 1664525u + 1013904223u;
        assert(phase == expected);
    }
    a.tune(440, 44100, shape);
    const auto center = a.delta[3];
    assert(center == uint32_t(440 * (4294967296.f / 44100)) && 2 * a.delta[7] == center);
    assert(a.delta[0] < a.delta[5] && a.delta[5] < a.delta[2] && a.delta[2] < center);
    assert(a.delta[4] > a.delta[1] && a.delta[1] > a.delta[6] && a.delta[6] > center);

    // Force all seven ramps across the signed phase boundary together.
    // The hard edge is part of the original sound, including on high notes.
    Saw edgeSaw;
    SawShape edgeShape;
    edgeShape.center = 1;
    for (auto& phase : edgeSaw.phase)
        phase = 0x7e000000u;
    for (auto& delta : edgeSaw.delta)
        delta = 0x01000000u;
    Stereo edgeSamples[tickSize];
    edgeSaw.generate(edgeSamples, 2, edgeShape);
    for (int channel : {0, 1})
    {
        assert(edgeSamples[0][channel] == 127.f / 128);
        assert(edgeSamples[1][channel] == -1);
    }

    for (int det : {0, 57, 100})
        for (int wave : {0, 1, 2})
        {
            patch[detune] = det;
            patch[subWave] = wave;
            auto b = a;
            for (int i = 0; i < 16; ++i)
            {
                Stereo wide[tickSize], mono[tickSize];
                patch[spread] = 100;
                shape.update(patch.data());
                a.tune(440, 44100, shape);
                a.generate(wide, tickSize, shape);
                patch[spread] = 0;
                shape.update(patch.data());
                b.tune(440, 44100, shape);
                b.generate(mono, tickSize, shape);
                for (int j = 0; j < tickSize; ++j)
                {
                    assert(mono[j][0] == mono[j][1]);
                    assert(std::abs(.5f * (wide[j][0] + wide[j][1]) - mono[j][0]) < 1e-6f);
                }
            }
        }
    // An event can cut any of the four-sample groups short. Compare the
    // samples and phase accumulators after every possible split of a tick.
    for (int wave : {0, 1, 2})
    {
        patch[subWave] = wave;
        shape.update(patch.data());
        a.tune(8613, 44100, shape);
        Saw whole = a;
        Stereo reference[tickSize];
        whole.generate(reference, tickSize, shape);
        for (int n = 1; n < tickSize; ++n)
        {
            Saw split = a;
            Stereo first[tickSize], rest[tickSize];
            split.generate(first, n, shape);
            split.generate(rest, tickSize - n, shape);
            assert(!std::memcmp(first, reference, n * sizeof(Stereo)));
            assert(!std::memcmp(rest, reference + n, (tickSize - n) * sizeof(Stereo)));
            assert(!std::memcmp(split.phase, whole.phase, sizeof(whole.phase)));
        }
    }
    puts("PASSED all oscillator split points for saw, square and triangle subs");
    puts("PASSED original saw mix, raw wraps, independent phases, tuning and mono fold");
}

static void morphTest()
{
    auto patch = factoryPatches[0];
    uint32_t seed = 17;
    Saw original;
    original.restart(seed);
    uint32_t offsets[tickSize];
    for (int i = 0; i < tickSize; ++i)
        offsets[i] = uint32_t((i - 7) * 320001);
    for (float amount : {0.f, 27.f, 100.f})
        for (int subType : {0, 1, 2})
        {
            patch[morph] = amount;
            patch[subWave] = subType;
            patch[sub] = 55;
            Stereo ref[tickSize], wide[tickSize];
            for (int distributed : {0, 1})
            {
                patch[layout] = distributed;
                SawShape s;
                s.update(patch.data());
                Saw a = original;
                a.tune(440, 44100, s);
                auto& samples = distributed ? wide : ref;
                a.generate(samples, tickSize, s, offsets);
                // Independent raw phase and stereo reference, including negative FM.
                auto phases = original;
                for (int j = 0; j < tickSize; ++j)
                {
                    float mid = 0, side = 0;
                    for (int i = 0; i < 8; ++i)
                    {
                        phases.phase[i] += a.delta[i] + (i == 7 ? 0 : offsets[j]);
                        float v = int32_t(phases.phase[i]) * 0x1p-31f;
                        if (i == 7)
                        {
                            if (subType == 1)
                                v = std::copysign(.72f, v);
                            if (subType == 2)
                                v = 1 - 2 * std::abs(v);
                            mid += v * s.low;
                            continue;
                        }
                        const float m = amount * .01f;
                        v = ((1 - m) * v + std::copysign(.5f * m, v)) / std::sqrt(1 - .5f * m + .25f * m * m);
                        mid += v * (i == 3 ? s.center : s.side);
                        if (i != 3)
                            side += v * s.stereo * (i < 3 ? 1 : -1) * (distributed ? (3 - i % 4) / 3.f : 1);
                    }
                    assert(std::abs(samples[j][0] - mid - side) < 2e-6f &&
                           std::abs(samples[j][1] - mid + side) < 2e-6f);
                    if (distributed)
                        assert(std::abs(wide[j][0] + wide[j][1] - ref[j][0] - ref[j][1]) < 2e-6f);
                }
                assert(!std::memcmp(a.phase, phases.phase, sizeof(a.phase)));
                // Include the short tail of a delayed voice, unaligned FM
                // input, and every possible event boundary in a tick.
                for (const uint32_t* fm : {static_cast<const uint32_t*>(offsets), static_cast<const uint32_t*>(nullptr)})
                {
                    Saw whole = original;
                    whole.tune(440, 44100, s);
                    const Saw start = whole;
                    Stereo expected[tickSize];
                    whole.generate(expected, tickSize, s, fm);
                    for (int cut = 1; cut < tickSize; ++cut)
                    {
                        Saw split = start;
                        Stereo first[tickSize], rest[tickSize];
                        split.generate(first, cut, s, fm);
                        split.generate(rest, tickSize - cut, s, fm ? fm + cut : nullptr);
                        assert(!std::memcmp(first, expected, cut * sizeof(Stereo)));
                        assert(!std::memcmp(rest, expected + cut, (tickSize - cut) * sizeof(Stereo)));
                        assert(!std::memcmp(split.phase, whole.phase, sizeof(whole.phase)));
                    }
                }
            }
            assert(std::memcmp(wide, ref, sizeof(wide)));
        }
    Engine e;
    e.prepare(44100);
    e.p = factoryPatches[0];
    e.p[shape1] = 2;
    e.p[shape2] = 0; // +1 and -1 at beat zero
    e.p[morph] = 55;
    e.p[detune] = 40;
    e.p[fine] = 75;
    e.p[morph1] = 10;
    e.p[morph2] = -15;
    e.p[detune1] = -11;
    e.p[detune2] = 6;
    e.controlTick();
    auto expected = e.p;
    expected[morph] = 80;
    expected[detune] = 23;
    SawShape s;
    s.update(expected.data());
    assert(std::abs(e.mod.pitch - .75f) < 1e-6f);
    assert(e.mod.shape.square == s.square && e.mod.shape.ratio[0] == s.ratio[0]);
    for (unsigned id = morph; id < paramCount; ++id)
        e.set(id, paramTable[id].max);
    for (int j = 0; j < 480; ++j)
        e.controlTick();
    assert(e.mod.shape.shaped && e.mod.shape.middle == 1 - 1.f / 3 && e.mod.shape.inner == 1 - 2.f / 3 &&
           !e.smoothing);
    for (unsigned id = morph; id < paramCount; ++id)
        e.set(id, paramTable[id].def);
    for (int j = 0; j < 480; ++j)
        e.controlTick();
    assert(!e.smoothing && !e.mod.shape.shaped && e.mod.shape.middle == 1 && e.mod.shape.inner == 1 &&
           !e.shapeMoving && !e.smooth[fmDepth] && !e.mod.pitch);
    puts("PASSED seven morphing waves, both layouts, mono, FM, isolated sub, fine tune and bipolar routes");
}

// Removing the last live slot must keep earlier notes reachable, even
// after a hole is reused or the oldest group is stolen at capacity.
void heldTest()
{
    Engine e;
    e.prepare(44100);
    for (const auto& param : paramTable)
        e.p[param.id] = param.def;
    e.set(arp, 7);
    for (int i = 0; i < 33; ++i)
        e.noteOn(60, 1, 0, i);
    assert(e.heldEnd == 32 && e.latest()->noteId == 32);
    e.noteOff(60, 0, 12);
    e.noteOff(60, 0, 31);
    assert(e.heldEnd == 31 && e.latest()->noteId == 32);
    e.noteOn(61, 1, 0, 33);
    assert(e.latest() == e.held + 12);
    e.controller(64, 127, 0);
    e.noteOff(-1, 0, -1);
    assert(e.latest() && e.latest()->noteId == 33);
    e.controller(64, 0, 0);
    assert(!e.latest() && e.heldEnd == 0);
    e.noteOn(60, 1, 0);
    e.noteOff(-1, -1, -1);
    assert(!e.latest() && e.heldEnd == 0);
    e.noteOn(60, 1, 0);
    e.panic();
    assert(!e.latest() && e.heldEnd == 0);
    puts("PASSED held note priority, capacity, slot reuse, sustain and panic");
}

// Compare performance gestures to independent edits of the advertised
// targets, including restoration to a parameter edited under a held point.
static void xyTest(const char* path)
{
    XY pad;
    pad.mode = XY::shape;
    for (int x : {134, 765})
        for (int y : {84, 209})
        {
            pad.position(x, y, true);
            const auto corner = pad.point;
            pad.position(x == 134 ? 120 : 779, y == 84 ? 50 : 243, false);
            assert(pad.point == corner);
            assert(XY::value(pad.point, detune, 57) == (x == 134 ? 0 : 100));
            assert(XY::value(pad.point, morph, 50) == (y == 84 ? 100 : 0));
        }
    Host touch(path), manual(path);
    touch.screen->on_open(touch.plug, 780, 285);
    touch.sound(0);
    touch.tap(640, 25);
    touch.picture("xy");
    touch.tap(740, 25);
    touch.picture("guide-xy");
    touch.tap(342, 218);
    touch.tap(59, 120);
    touch.picture("xy-arp");
    touch.tap(59, 167);
    touch.picture("xy-tone");
    touch.tap(59, 214);
    touch.picture("xy-shape");
    touch.tap(59, 260);
    touch.picture("xy-hold");
    const auto initial = touch.saved();
    touch.tap(563, 175);
    assert(touch.saved() == initial);
    touch.picture("xy-glass");
    touch.tap(59, 260);
    assert(touch.saved() == initial);
    auto gesture = [&](int phase, int x, int y) { assert(touch.screen->touch(touch.plug, phase, x, y)); };
    auto compare = [&](int n)
    {
        touch.play(n);
        manual.play(n);
        assert(touch.l == manual.l && touch.r == manual.r);
    };
    for (int mode = 0; mode < 4; ++mode)
    {
        for (auto* h : {&touch, &manual})
        {
            h->reset();
            h->sound(mode == 1 ? 1 : 0);
            h->event(CLAP_EVENT_NOTE_ON, 60);
        }
        compare(2000);
        touch.tap(60, 73 + mode * 47);
        if (mode == 1)
            touch.tap(60, 260);
        auto image = touch.picture();
        const int rates[] = {8, 5, 3, 2, 1, 0};
        for (int i = 0; i < 6; ++i)
        {
            int x = 175 + i * 110, y = 243 - i * 38;
            gesture(i ? 1 : 0, x, y);
            float up = float(243 - y) / 193;
            if (mode < 2)
            {
                manual.set(arp, 3);
                manual.set(arpDiv, rates[i]);
            }
            else if (mode == 3)
                manual.set(detune, 100.f * (x - 134) / 631);
            else
                manual.set(detune, 100.f * (x - 120) / 659);
            if (mode == 1)
                manual.set(arpWidth, 8 + 92 * up);
            else if (mode == 3)
                manual.set(morph, 100.f * std::clamp(209 - y, 0, 125) / 125);
            else
                manual.set(cutoff, 18 + 82 * up);
            compare(5003);
            touch.update(image, i % 2 ? 16 : 1);
            if (mode == 3 && i == 4)
                touch.picture("xy-sweep");
            if (!i && !mode)
            {
                gesture(1, 232, y); // Stay on 1/4 when wavering at the border.
                compare(11000);
            }
        }
        assert(touch.value(arp) == (mode == 1 ? 3 : 0) && touch.value(arpDiv) == 2);
        if (mode != 1)
            touch.set(mode == 3 ? morph : cutoff, 41);
        gesture(2, 725, 73);
        if (mode == 1)
        {
            compare(12000); // HOLD keeps both axes after lift.
            touch.tap(60, 260);
        }
        for (Id id : {arp, arpDiv, arpWidth, cutoff, detune, morph})
            manual.set(id, touch.value(id));
        compare(15000);
        assert(!touch.changed);
    }
    // A held Shape sweep masks both parameters, but later automation is
    // still saved and must become audible on release or editor close.
    for (bool close : {false, true})
    {
        touch.tap(59, 260);
        touch.tap(765, 84);
        manual.set(detune, 100);
        manual.set(morph, 100);
        compare(1701);
        touch.set(detune, 13);
        touch.set(morph, 87);
        assert(touch.value(detune) == 13 && touch.value(morph) == 87);
        compare(1213);
        if (close)
            touch.screen->on_close(touch.plug);
        else
            touch.tap(59, 260);
        manual.set(detune, 13);
        manual.set(morph, 87);
        compare(3501);
        assert(touch.saved() == manual.saved());
    }
    puts("PASSED XY shape, rate lanes, detune, cutoff, arp length, hysteresis, release, Hold and automation restore");
}
// Key 60 is chord 1 and key 61 chord 2. The host's track transpose has to move the chord itself, for every
// voice that starts after the call and none that started before it.
static void transposeTest(const char* path)
{
    Engine e;
    e.prepare(44100);
    for (auto& a : paramTable)
        e.p[a.id] = a.def;
    e.set(strum, 0);
    e.set(human, 0);
    float l[64], r[64];
    auto sounding = [&]()
    {
        std::vector<float> notes;
        for (auto& v : e.voices)
            if (v.owner && !v.released)
                notes.push_back(v.note);
        std::sort(notes.begin(), notes.end());
        return notes;
    };
    auto moved = [](std::vector<float> notes, int semitones)
    {
        for (auto& n : notes)
            n += semitones;
        return notes;
    };
    auto play = [&](int k)
    {
        e.noteOff(-1, -1, -1, true);
        e.noteOn(k, 1, 0);
        e.render(l, r, 64);
        return sounding();
    };
    for (int chords : {1, 0})
    {
        e.set(mode, !chords);
        for (int k : {60, 61, 75, 40})
        {
            e.trackTranspose = 0;
            const auto plain = play(k);
            const int slot = e.latest()->slot;
            assert(plain.size() == (chords ? 8u : 1u));
            for (int semitones : {3, -5, 12, -24, 24})
            {
                e.trackTranspose = semitones;
                assert(play(k) == moved(plain, semitones));
                assert(e.latest()->slot == slot && e.latest()->key == k);
            }
        }
    }
    // A change leaves the chord that sounds where it is, and its key still releases it.
    e.set(mode, 0);
    e.trackTranspose = 0;
    const auto dawn = play(60);
    e.trackTranspose = 7;
    e.render(l, r, 64);
    assert(sounding() == dawn);
    e.noteOff(60, 0);
    assert(sounding().empty() && !e.latest());
    // A strum already under way finishes in the key it started in.
    e.trackTranspose = 0;
    e.set(strum, 12);
    e.noteOff(-1, -1, -1, true);
    e.noteOn(60, 1, 0);
    e.render(l, r, 64);
    e.trackTranspose = 7;
    for (int i = 0; i < 120; ++i)
        e.render(l, r, 64);
    assert(sounding() == dawn);
    e.set(strum, 0);
    // The arpeggiator starts a note of its own on every step, so a held chord follows from the next one.
    e.trackTranspose = 0;
    e.noteOff(-1, -1, -1, true);
    e.set(arp, 7);
    e.transport(true, true, 0, 120);
    e.noteOn(60, 1, 0);
    e.render(l, r, 64);
    const auto first = sounding();
    assert(first == dawn);
    e.trackTranspose = -4;
    e.render(l, r, 64);
    assert(sounding() == first);
    while (e.lastArp == 0)
        e.render(l, r, 64);
    assert(sounding() == moved(first, -4));
    // Loading a sound resets the engine. The host does not call again, so the value stays.
    e.reset();
    e.set(arp, 0);
    assert(play(60) == moved(dawn, -4));

    // The same rule at the CLAP boundary, on the samples: Keys mode at +5 is the key five higher, and a chord at
    // +12 is the chord with Octave one up, whichever sound is loaded in between.
    auto pass = [&](Host& h, int k, int semitones, int octaves, bool keys, int later)
    {
        h.reset();
        h.sound(3);
        h.transpose->set_transpose(h.plug, semitones);
        h.sound(0);
        h.set(mode, keys);
        h.set(octave, octaves);
        h.play(64);
        h.event(CLAP_EVENT_NOTE_ON, k);
        h.play(6400);
        h.transpose->set_transpose(h.plug, later);
        h.play(6400);
        h.event(CLAP_EVENT_NOTE_OFF, k);
        h.play(6400);
        h.checksum();
        return std::pair(h.l, h.r);
    };
    Host a(path), b(path);
    const auto before = a.saved();
    assert(pass(a, 60, 5, 0, true, 5) == pass(b, 65, 0, 0, true, 0));
    assert(pass(a, 60, 5, 0, true, -9) == pass(b, 65, 0, 0, true, 0));
    assert(pass(a, 60, 12, 0, false, 12) == pass(b, 60, 0, 1, false, 0));
    assert(pass(a, 62, 12, 0, false, 0) == pass(b, 62, 0, 1, false, 0));
    assert(pass(a, 60, 0, 0, false, 0) == pass(b, 60, 0, 0, false, 0));
    assert(pass(a, 60, 1, 0, false, 1) != pass(b, 60, 0, 0, false, 0));
    // Not a parameter: no edit reaches the host and the project bytes stay as they were.
    a.reset();
    a.sound(0);
    a.set(octave, 0);
    a.set(mode, 0);
    a.play(64);
    const int edits = a.changed;
    const auto zero = a.saved();
    a.transpose->set_transpose(a.plug, 11);
    a.play(64);
    assert(a.saved() == zero && zero == before && a.changed == edits);
    // A value no host should send stays finite and in range.
    for (int32_t wild : {INT32_MIN, INT32_MAX})
    {
        a.reset();
        a.transpose->set_transpose(a.plug, wild);
        a.event(CLAP_EVENT_NOTE_ON, 60);
        a.play(6400);
        for (auto* side : {&a.l, &a.r})
            for (float x : *side)
                assert(std::isfinite(x) && std::abs(x) <= 1.0001f);
    }
    puts("PASSED track transpose on chords, keys, strums and arp, kept over a sound load and out of the state");
}
int main(int argc, char** argv)
{
    assert(argc >= 2);
    Host h(argv[1]);
    if (argc > 3 && std::string(argv[2]) == "bench")
    {
        h.bench(argv[3]);
        return 0;
    }
    if (argc > 2 && std::string(argv[2]) == "stress")
    {
        auto hash = h.stress(64, argc > 3 ? argv[3] : "");
        printf("stress %016llx\n", (unsigned long long)hash);
        for (int block : {37, 128, 4096})
            assert(h.stress(block) == hash);
        return 0;
    }
    if (argc > 2 && std::string(argv[2]) == "bench")
    {
        for (int i = 0; i < 500; ++i)
        {
            if (i % 50 == 0)
            {
                h.event(CLAP_EVENT_NOTE_OFF, -1, -1);
                h.event(CLAP_EVENT_NOTE_ON, 60 + i / 50, i, 7);
            }
            h.play(64, 64, i > 0);
        }
        return 0;
    }
    if (argc > 3 && std::string(argv[2]) == "probe")
    {
        h.probe(argv[3]);
        return 0;
    }
    if (argc > 2 && std::string(argv[2]) == "demos")
    {
        h.demos();
        return 0;
    }
    heldTest();
    transposeTest(argv[1]);
    stackTest();
    morphTest();
    rampTest();
    rhythmsTest();
    transitionTests();
    staleTest();
    h.panel();
    h.roundTrip();
    h.tones();
    h.blockedEdits();
    h.blockedShape(argv[1]);
    xyTest(argv[1]);
#ifndef __arm__
    harmony();
#endif
    for (int i = 0; i < presetCount; ++i)
    {
        uint64_t h64 = h.passage(i, 64);
        printf("audio %-16s %016llx\n", presetTable[i].key, (unsigned long long)h64);
        auto base = h.l;
        for (int n : {37, 128, 4096})
            if (h.passage(i, n) != h64)
            {
                double err = 0;
                int first = -1;
                for (size_t k = 0; k < base.size(); ++k)
                    if (base[k] != h.l[k])
                    {
                        if (first < 0)
                            first = int(k);
                        err = std::max(err, std::abs(double(base[k]) - h.l[k]));
                    }
                printf("Mismatch block %d first %d max %g\n", n, first, err);
                assert(false);
            }
        if (i == 1 || i == 0 || i >= 12)
            assert(h.passage(i, 1) == h64);
    }
    h.reset();
    h.sound(0);
    h.event(CLAP_EVENT_NOTE_ON, 60);
    h.play(3123);
    h.event(CLAP_EVENT_NOTE_CHOKE, -1, -1, 13);
    h.play(64);
    for (auto* side : {&h.l, &h.r})
    {
        assert(std::abs((*side)[3123 + 13] - (*side)[3123 + 12]) < 1e-6f);
        assert(side->back() == 0);
    }
    printf("PASSED panel, state, audio and block-size checks\n");
}
