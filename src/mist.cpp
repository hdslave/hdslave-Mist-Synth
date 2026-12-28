// CLAP ports, state streams, preset discovery and factory adapted from Reverie.
#include "engine.h"
#include "screen.h"
#include <clap/clap.h>
#include <sixteen/transpose.h>
#include <new>

namespace mist
{
namespace
{
const char* const features[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER,
                                CLAP_PLUGIN_FEATURE_STEREO, nullptr};
const clap_plugin_descriptor descriptor{
    CLAP_VERSION,
    "com.hdslave.riptide",
    "hdslave Mist",
    "hdslave",
    "",
    "",
    "",
    "0.7.0",
    "Eight-voice trance synthesizer with chord pads, step gate, arpeggiator and morphing stereo stacks",
    features};
// A sound can change oscillator or filter settings abruptly while the old
// release and effects tails still ring. Match the previous output at the
// boundary, then remove the correction over three milliseconds.
struct PresetFade
{
    void prepare(double rate)
    {
        length = static_cast<uint32_t>(rate * 0.003);
        reset();
    }

    void reset()
    {
        lastL = lastR = 0.0f;
        remaining = 0;
        starting = false;
    }

    void begin(bool choke = false)
    {
        starting = true;
        span = choke ? length / 3 : length;
    }
    bool active() const { return starting || remaining != 0; }

    void apply(float* left, float* right, uint32_t frames)
    {
        if (frames == 0)
            return;
        if (starting)
        {
            remaining = std::max(std::abs(lastL), std::abs(lastR)) > 1.0e-5f ? span : 0;
            offsetL = lastL - left[0];
            offsetR = lastR - right[0];
            starting = false;
        }
        const uint32_t n = std::min(frames, remaining);
        if (n != 0)
        {
            const float inverse = 1.0f / static_cast<float>(span);
            for (uint32_t i = 0; i < n; ++i, --remaining)
            {
                const float t = static_cast<float>(remaining) * inverse;
                const float gain = t * t * (3.0f - 2.0f * t);
                left[i] = std::clamp(left[i] + offsetL * gain, -1.0f, 1.0f);
                right[i] = std::clamp(right[i] + offsetR * gain, -1.0f, 1.0f);
            }
        }
        lastL = left[frames - 1];
        lastR = right[frames - 1];
    }

  private:
    float lastL = 0.0f, lastR = 0.0f, offsetL = 0.0f, offsetR = 0.0f;
    uint32_t length = 0, remaining = 0, span = 0;
    bool starting = false;
};

struct Plugin
{
    PresetFade fade;
    clap_plugin clap{};
    const clap_host* host = nullptr;
    const clap_host_params* params = nullptr;
    const clap_host_remote_controls* remote = nullptr;
    const clap_host_state* state = nullptr;
    const sixteen_host_screen_t* panel = nullptr;
    Engine engine;
    Screen screen;
    std::vector<float> spare;
    std::atomic<float> values[paramCount];
    // A pad drag changes at most two values. Keep pending IDs in lock-free
    // words so an edit need not exchange every parameter on the audio thread.
    static_assert(std::atomic<uint32_t>::is_always_lock_free);
    std::atomic<uint32_t> changed[(paramCount + 31) / 32]{};
    static constexpr uint32_t editBit(unsigned id) { return uint32_t{1} << (id % 32); }
    // One notification for a patch, parameter edits and live XY. Only
    // consume it when there is work, keeping idle blocks read-only here.
    enum Work : uint32_t
    {
        edit = 1,
        perform = 2,
        loadTone = 4,
        loadPreset = 8,
        loadState = 16,
        patch = loadTone | loadPreset | loadState
    };
    std::atomic<uint32_t> pending{0};
    std::atomic<bool> redraw{true}, opened{false};
    std::atomic<int> touch{-1}, tapped{-1}, cursor{0}, lamps{0}, step{0}, latest{0};
    std::atomic<uint32_t> pads{0}, heartbeat{0};
    int audition = -1;
    uint32_t lastBeat = 0, timeout = 0;
    int sending = -1, phase = 0;
    float sendingValue = 0;
    Screen::Ripple ripple;
    std::atomic<uint32_t> gesture{0};
    uint32_t playingXY = 0; // Owned by the processing thread.
    void sendXY()
    {
        if (gesture.load(std::memory_order_relaxed) != screen.xy.point)
        {
            gesture.store(screen.xy.point, std::memory_order_relaxed);
            pending.fetch_or(perform, std::memory_order_release);
            draw();
            wake();
        }
    }
    void clearXY()
    {
        screen.xy.point = 0;
        if (screen.drag == -4)
            screen.drag = -1;
        sendXY();
    }
    void setEngine(uint32_t id, float value)
    {
        engine.set(id, playingXY ? XY::value(playingXY, id, value) : value);
    }
    void updateXY(uint32_t point)
    {
        playingXY = point;
        for (auto id : XY::targets)
            setEngine(id, values[id].load(std::memory_order_relaxed));
    }
    Patch snapshot() const
    {
        Patch v;
        for (unsigned i = 0; i < paramCount; ++i)
            v[i] = values[i].load(std::memory_order_relaxed);
        return v;
    }
    void draw()
    {
        if (!redraw.exchange(true) && opened && panel && panel->request_redraw)
            panel->request_redraw(host);
    }
    void wake()
    {
        if (host->request_process)
            host->request_process(host);
    }
    void mark()
    {
        if (state && state->mark_dirty)
            state->mark_dirty(host);
    }
    void suggest()
    {
        if (remote && remote->suggest_page)
            remote->suggest_page(host, screen.page);
    }
    void remap()
    {
        if (remote && remote->changed)
            remote->changed(host);
        suggest();
    }
    bool change(uint32_t id, float value)
    {
        value = clampParam(paramTable[id], value);
        if (values[id].exchange(value) == value)
            return false;

        changed[id / 32].fetch_or(editBit(id), std::memory_order_release);
        pending.fetch_or(edit, std::memory_order_release);
        draw();
        if (id == bank)
            remap();
        return true;
    }
    // An edit made on the panel: the project changes and the host hears about it.
    void edited()
    {
        mark();
        wake();
        if (params && params->request_flush)
            params->request_flush(host);
    }
};
Plugin& of(const clap_plugin* p)
{
    return *static_cast<Plugin*>(p->plugin_data);
}
// A preset includes the gate steps between the two banks of tone parameters.
constexpr bool loadedBy(uint32_t jobs, unsigned id)
{
    return (jobs & Plugin::loadState) || ((jobs & Plugin::loadPreset) && id >= pattern) || toneParam(id);
}
void applyPatch(Plugin& p, const float* v, Plugin::Work scope)
{
    p.clearXY();
    // A finger still on a setting must not pull the new sound back to the old one. On a pad it plays on.
    if (p.screen.drag != -3)
        p.screen.drag = -1;
    const bool remap = loadedBy(scope, bank) && p.values[bank] != v[bank];
    for (unsigned i = 0; i < paramCount; ++i)
    {
        if (!loadedBy(scope, i))
            continue;
        p.values[i] = v[i];
        p.changed[i / 32].fetch_and(~Plugin::editBit(i), std::memory_order_relaxed);
    }
    p.touch = -1;
    p.tapped = -1;
    p.pending.fetch_or(scope, std::memory_order_release);
    p.draw();
    p.wake();
    if (p.params && p.params->rescan)
        p.params->rescan(p.host, CLAP_PARAM_RESCAN_VALUES);
    if (remap)
        p.remap();
}
bool pushValue(const clap_output_events* out, uint32_t time, clap_id id, double value)
{
    if (out == nullptr)
        return false;
    clap_event_param_value e{};
    e.header = {sizeof(e), time, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
    e.param_id = id;
    e.note_id = e.port_index = e.channel = e.key = -1;
    e.value = value;
    return out->try_push(out, &e.header);
}

uint32_t paramsCount(const clap_plugin*)
{
    return paramCount;
}

bool paramsInfo(const clap_plugin*, uint32_t index, clap_param_info* info)
{
    if (index >= (uint32_t)paramCount)
        return false;
    const auto& p = paramTable[index];
    *info = {};
    info->id = p.id;
    info->flags = CLAP_PARAM_IS_AUTOMATABLE | (p.kind != Kind::continuous ? (uint32_t)CLAP_PARAM_IS_STEPPED : 0u) |
                  (p.kind == Kind::choice ? (uint32_t)CLAP_PARAM_IS_ENUM : 0u);
    std::snprintf(info->name, sizeof(info->name), "%s", p.name);
    std::snprintf(info->module, sizeof(info->module), "%s", p.module);
    info->min_value = p.min;
    info->max_value = p.max;
    info->default_value = p.def;
    return true;
}

bool paramsValue(const clap_plugin* plugin, clap_id id, double* value)
{
    const int index = paramIndex(id);
    if (index < 0)
        return false;
    *value = of(plugin).values[index].load(std::memory_order_relaxed);
    return true;
}

bool paramsToText(const clap_plugin*, clap_id id, double value, char* text, uint32_t size)
{
    if (!text || !size || id >= paramCount)
        return false;
    formatParam(paramTable[id], float(value), text, size);
    return true;
}
bool paramsFromText(const clap_plugin*, clap_id id, const char* text, double* value)
{
    const int index = paramIndex(id);
    if (index < 0 || text == nullptr)
        return false;
    float v = 0.0f;
    if (!parseParam(paramTable[index], text, v))
        return false;
    *value = v;
    return true;
}
void midi(Plugin& p, const uint8_t* data)
{
    const int status = data[0] & 0xf0, channel = data[0] & 0x0f;
    const int a = data[1] & 0x7f, b = data[2] & 0x7f;
    switch (status)
    {
    case 0x90:
        if (b > 0)
        {
            p.engine.noteOn(a, (float)b / 127.0f, channel);
            break;
        }
        [[fallthrough]]; // MIDI 1.0 reserves velocity zero for a release.
    case 0x80:
        p.engine.noteOff(a, channel, -1, false, true);
        break;
    case 0xb0:
        if (a == 120)
            p.fade.begin(true);
        p.engine.controller(a, b, channel);
        break;
    case 0xe0:
        p.engine.bend = (((float)((b << 7) | a) - 8192.0f) / 8192.0f);
        break;
    default:
        break;
    }
}

void transport(Engine& engine, const clap_event_transport& t)
{
    engine.transport(t.flags & CLAP_TRANSPORT_IS_PLAYING, t.flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE,
                     (t.flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE) ? t.song_pos_beats / double(CLAP_BEATTIME_FACTOR)
                                                                   : 0.,
                     t.flags & CLAP_TRANSPORT_HAS_TEMPO ? t.tempo : engine.bpm);
}
void handle(Plugin& p, const clap_event_header* e)
{
    if (!e || e->space_id != CLAP_CORE_EVENT_SPACE_ID)
        return;
    switch (e->type)
    {
    case CLAP_EVENT_PARAM_VALUE:
    {
        const auto& v = *reinterpret_cast<const clap_event_param_value*>(e);
        if (v.param_id >= paramCount)
            break;
        float value = clampParam(paramTable[v.param_id], float(v.value));
        if (p.values[v.param_id].exchange(value) != value)
        {
            if (v.param_id == bank && p.host->request_callback)
                p.host->request_callback(p.host);
            p.draw();
        }
        p.setEngine(v.param_id, value);
        break;
    }
    case CLAP_EVENT_TRANSPORT:
        transport(p.engine, *reinterpret_cast<const clap_event_transport*>(e));
        break;
    case CLAP_EVENT_NOTE_ON:
    {
        const auto& n = *reinterpret_cast<const clap_event_note*>(e);
        if (n.port_index == 0 && n.channel >= 0 && n.channel < 16 && n.key >= 0 && n.key < 128 &&
            std::isfinite(n.velocity))
            p.engine.noteOn(n.key, (float)n.velocity, n.channel, n.note_id);
        break;
    }
    case CLAP_EVENT_NOTE_OFF:
    case CLAP_EVENT_NOTE_CHOKE:
    {
        const auto& n = *reinterpret_cast<const clap_event_note*>(e);
        if ((n.port_index != -1 && n.port_index != 0) || n.channel < -1 || n.channel >= 16 || n.key < -1 ||
            n.key >= 128 || n.note_id < -1)
            break;
        if (e->type == CLAP_EVENT_NOTE_OFF)
            p.engine.noteOff(n.key, n.channel, n.note_id);
        else
        {
            if (n.key == -1 && n.channel == -1 && n.note_id == -1)
                p.fade.begin(true);
            p.engine.noteOff(n.key, n.channel, n.note_id, true);
        }
        break;
    }
    case CLAP_EVENT_MIDI:
    {
        const auto& m = *reinterpret_cast<const clap_event_midi*>(e);
        if (m.port_index == 0)
            midi(p, m.data);
        break;
    }
    default:
        break;
    }
}
// Resume the current gesture exactly where the host ran out of room.
bool sendEdit(Plugin& p, const clap_output_events* out)
{
    while (p.phase < 3)
    {
        bool ok = false;
        if (out && p.phase == 1)
            ok = pushValue(out, 0, p.sending, p.sendingValue);
        else if (out)
        {
            clap_event_param_gesture gesture{};
            gesture.header = {
                sizeof(gesture), 0, CLAP_CORE_EVENT_SPACE_ID,
                uint16_t(p.phase == 0 ? CLAP_EVENT_PARAM_GESTURE_BEGIN : CLAP_EVENT_PARAM_GESTURE_END), 0};
            gesture.param_id = p.sending;
            ok = out->try_push(out, &gesture.header);
        }
        if (!ok)
            return false;
        ++p.phase;
    }
    p.sending = -1;
    return true;
}
void apply(Plugin& p, const clap_output_events* out)
{
    if (!p.pending.load(std::memory_order_relaxed))
        return;
    auto jobs = p.pending.exchange(0, std::memory_order_acquire);
    if (jobs & Plugin::patch)
    {
        // A full output queue can leave a panel edit mid-gesture. Drop a superseded value,
        // but still close a gesture whose BEGIN reached the host.
        if (p.sending >= 0 && loadedBy(jobs, unsigned(p.sending)))
        {
            if (p.phase == 0)
                p.sending = -1;
            else
                p.phase = 2;
        }
        p.engine.reset();
        p.audition = -1;
        p.fade.begin();
        p.engine.p = p.snapshot();
        p.playingXY = 0;
    }
    if (jobs & (Plugin::perform | Plugin::patch))
    {
        auto point = p.gesture.load(std::memory_order_relaxed);
        if (point != p.playingXY)
            p.updateXY(point);
    }
    if (!(jobs & Plugin::edit))
        return;
    bool room = p.sending < 0 || sendEdit(p, out);
    for (unsigned word = 0; word < std::size(p.changed); ++word)
    {
        auto& flags = p.changed[word];
        // Scan a snapshot once. A concurrent edit publishes its own pending
        // notification, so continuous movement cannot extend this callback.
        for (auto bits = flags.load(std::memory_order_acquire); bits; bits &= bits - 1)
        {
            const unsigned id = word * 32 + __builtin_ctz(bits);
            if (!room)
            {
                // Both axes stay audible even if the first gesture filled
                // the host queue. Leave the bit set for a later flush.
                p.setEngine(id, p.values[id]);
                continue;
            }
            const uint32_t bit = Plugin::editBit(id);
            if (!(flags.fetch_and(~bit, std::memory_order_acquire) & bit))
                continue;
            p.sending = id;
            p.sendingValue = p.values[id];
            p.setEngine(id, p.sendingValue);
            p.phase = 0;
            room = sendEdit(p, out);
        }
    }
    if (!room)
        p.pending.fetch_or(Plugin::edit, std::memory_order_release);
}
void paramsFlush(const clap_plugin* plugin, const clap_input_events* in, const clap_output_events* out)
{
    auto& p = of(plugin);
    apply(p, out);
    if (in)
        for (uint32_t i = 0, n = in->size(in); i < n; ++i)
            handle(p, in->get(in, i));
}
const clap_plugin_params paramsExtension{paramsCount,  paramsInfo,     paramsValue,
                                         paramsToText, paramsFromText, paramsFlush};
uint32_t remoteCount(const clap_plugin*)
{
    return pageCount;
}
bool remoteGet(const clap_plugin* plugin, uint32_t index, clap_remote_controls_page* page)
{
    if (!page || index >= pageCount)
        return false;
    *page = {};
    page->page_id = index;
    std::snprintf(page->section_name, sizeof(page->section_name), "Mist");
    std::snprintf(page->page_name, sizeof(page->page_name), "%s", pages[index].title);
    for (int i = 0; i < 6; ++i)
        page->param_ids[i] = control(index, i, int(of(plugin).values[bank].load()));
    page->param_ids[6] = page->param_ids[7] = CLAP_INVALID_ID;
    return true;
}
const clap_plugin_remote_controls remoteExtension{remoteCount, remoteGet};
constexpr char stateTag[4] = {'R', 'I', 'P', 'T'};
constexpr uint32_t stateVersion = 1;
bool writeAll(const clap_ostream* s, const void* data, uint64_t size)
{
    const auto* at = static_cast<const uint8_t*>(data);
    while (size > 0)
    {
        const int64_t n = s->write(s, at, size);
        if (n <= 0 || uint64_t(n) > size)
            return false;
        at += n;
        size -= (uint64_t)n;
    }
    return true;
}

bool readAll(const clap_istream* s, void* data, uint64_t size)
{
    auto* at = static_cast<uint8_t*>(data);
    while (size > 0)
    {
        const int64_t n = s->read(s, at, size);
        if (n <= 0 || uint64_t(n) > size)
            return false;
        at += n;
        size -= (uint64_t)n;
    }
    return true;
}
bool stateSave(const clap_plugin* plugin, const clap_ostream* stream)
{
    auto& p = of(plugin);
    const uint32_t header[2] = {stateVersion, (uint32_t)paramCount};
    if (!writeAll(stream, stateTag, 4) || !writeAll(stream, header, sizeof(header)))
        return false;
    for (unsigned i = 0; i < paramCount; ++i)
    {
        const struct
        {
            uint32_t id;
            float value;
        } pair{paramTable[i].id, p.values[i].load(std::memory_order_relaxed)};
        if (!writeAll(stream, &pair, sizeof(pair)))
            return false;
    }
    return true;
}

bool stateLoad(const clap_plugin* plugin, const clap_istream* stream)
{
    auto& p = of(plugin);
    char tag[4] = {};
    uint32_t header[2] = {};
    if (!readAll(stream, tag, 4) || std::memcmp(tag, stateTag, 4) != 0 || !readAll(stream, header, sizeof(header)) ||
        header[0] == 0 || header[0] > stateVersion || header[1] > 4096)
        return false;
    float loaded[paramCount];
    for (unsigned i = 0; i < paramCount; ++i)
        loaded[i] = paramTable[i].def;
    for (uint32_t i = 0; i < header[1]; ++i)
    {
        struct
        {
            uint32_t id;
            float value;
        } pair{};
        if (!readAll(stream, &pair, sizeof(pair)))
            return false;
        const int index = paramIndex(pair.id);
        if (index >= 0)
            loaded[index] = clampParam(paramTable[index], pair.value);
    }
    applyPatch(p, loaded, Plugin::loadState);
    return true;
}
const clap_plugin_state stateExtension{stateSave, stateLoad};
bool presetFromLocation(const clap_plugin* plugin, uint32_t kind, const char*, const char* key)
{
    auto& p = of(plugin);
    const Preset* preset = kind == CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN ? findPreset(key) : nullptr;
    const auto* hostPresets =
        p.host->get_extension
            ? static_cast<const clap_host_preset_load*>(p.host->get_extension(p.host, CLAP_EXT_PRESET_LOAD))
            : nullptr;
    if (preset == nullptr)
    {
        if (hostPresets != nullptr && hostPresets->on_error != nullptr)
            hostPresets->on_error(p.host, kind, nullptr, key, 0, "no such preset");
        return false;
    }
    applyPatch(p, factoryPatches[preset - presetTable].data(), Plugin::loadPreset);
    if (hostPresets && hostPresets->loaded)
        hostPresets->loaded(p.host, kind, nullptr, key);
    return true;
}
const clap_plugin_preset_load presetExtension{presetFromLocation};

// Ports: one stereo out (some hosts play a mono port on the left only), one note input (CLAP notes or MIDI).
uint32_t audioCount(const clap_plugin*, bool input)
{
    return input ? 0 : 1;
}
bool audioGet(const clap_plugin*, uint32_t index, bool input, clap_audio_port_info* info)
{
    if (input || index != 0)
        return false;
    *info = {};
    info->id = 0;
    std::snprintf(info->name, sizeof(info->name), "Out");
    info->flags = CLAP_AUDIO_PORT_IS_MAIN;
    info->channel_count = 2;
    info->port_type = CLAP_PORT_STEREO;
    info->in_place_pair = CLAP_INVALID_ID;
    return true;
}
const clap_plugin_audio_ports audioExtension{audioCount, audioGet};

uint32_t noteCount(const clap_plugin*, bool input)
{
    return input ? 1 : 0;
}
bool noteGet(const clap_plugin*, uint32_t index, bool input, clap_note_port_info* info)
{
    if (!input || index != 0)
        return false;
    *info = {};
    info->id = 0;
    info->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;
    info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
    std::snprintf(info->name, sizeof(info->name), "Notes");
    return true;
}
const clap_plugin_note_ports noteExtension{noteCount, noteGet};
bool pluginInit(const clap_plugin* plugin)
{
    auto& p = of(plugin);
    for (auto& a : paramTable)
        p.values[a.id] = p.engine.p[a.id] = a.def;
    auto get = [&](const char* name)
    { return p.host->get_extension ? p.host->get_extension(p.host, name) : nullptr; };
    p.params = static_cast<const clap_host_params*>(get(CLAP_EXT_PARAMS));
    p.state = static_cast<const clap_host_state*>(get(CLAP_EXT_STATE));
    p.remote = static_cast<const clap_host_remote_controls*>(get(CLAP_EXT_REMOTE_CONTROLS));
    if (!p.remote)
        p.remote = static_cast<const clap_host_remote_controls*>(get(CLAP_EXT_REMOTE_CONTROLS_COMPAT));
    auto* panel = static_cast<const sixteen_host_screen_t*>(get(SIXTEEN_EXT_SCREEN_HOST));
    if (panel && panel->struct_size >= sizeof(*panel) && panel->version == SIXTEEN_SCREEN_VERSION)
        p.panel = panel;
    return true;
}
void pluginDestroy(const clap_plugin* plugin)
{
    auto* p = &of(plugin);
    p->~Plugin();
    ::operator delete(p, std::align_val_t(64));
}
bool pluginActivate(const clap_plugin* plugin, double rate, uint32_t, uint32_t maxFrames)
{
    if (!std::isfinite(rate) || rate < 8000 || rate > 384000 || maxFrames > 1u << 24)
        return false;
    auto& p = of(plugin);
    p.fade.prepare(rate);
    p.engine.prepare(rate);
    p.engine.p = p.snapshot();
    p.playingXY = 0;
    if (p.gesture.load(std::memory_order_relaxed))
        p.pending.fetch_or(Plugin::perform, std::memory_order_release);
    p.spare.resize(maxFrames);
    p.audition = -1;
    return true;
}
void pluginDeactivate(const clap_plugin*)
{
}
bool pluginStart(const clap_plugin*)
{
    return true;
}
void pluginStop(const clap_plugin*)
{
}
void pluginReset(const clap_plugin* plugin)
{
    auto& p = of(plugin);
    p.fade.reset();
    p.engine.reset();
    p.audition = -1;
    p.touch = -1;
    p.tapped = -1;
    p.pads = 0;
    p.lamps = 0;
    p.draw();
}
// Denormals: flushed to zero for the block (filters, envelopes and reverb tails decay into them).
struct FlushDenormals
{
#if defined(__aarch64__)
    uint64_t saved;
    FlushDenormals()
    {
        asm volatile("mrs %0, fpcr" : "=r"(saved));
        asm volatile("msr fpcr, %0" ::"r"(saved | (1ull << 24)));
    }
    ~FlushDenormals() { asm volatile("msr fpcr, %0" ::"r"(saved)); }
#elif defined(__arm__) && defined(MIST_SP16)
    uint32_t saved;
    FlushDenormals()
    {
        asm volatile("vmrs %0, fpscr" : "=r"(saved));
        asm volatile("vmsr fpscr, %0" ::"r"(saved | (3u << 24)));
    }
    ~FlushDenormals() { asm volatile("vmsr fpscr, %0" ::"r"(saved)); }
#elif defined(__SSE__)
    unsigned saved;
    FlushDenormals()
    {
        saved = __builtin_ia32_stmxcsr();
        __builtin_ia32_ldmxcsr(saved | 0x8040);
    }
    ~FlushDenormals() { __builtin_ia32_ldmxcsr(saved); }
#endif
};

void auditionTouch(Plugin& p, uint32_t n)
{
    // A quick tap can begin and end between two callbacks. Keep the strike
    // alive for one callback and let the ordinary release path end it.
    int strike = p.tapped.exchange(-1);
    int slot = p.touch;
    if (slot < 0 && strike >= 0)
        slot = strike;
    if (slot >= 0)
    {
        uint32_t beat = p.heartbeat;
        if (p.lastBeat != beat)
        {
            p.timeout = 0;
            p.lastBeat = beat;
        }
        p.timeout += n;
        if (p.timeout > p.engine.rate * 2)
            p.touch = slot = -1;
    }
    if (slot != p.audition || strike >= 0)
    {
        if (p.audition >= 0)
            p.engine.noteOff(128 + p.audition, 0);
        if (slot >= 0)
            p.engine.noteOn(128 + slot, .91f, 0);
        p.audition = slot;
    }
}
clap_process_status pluginProcess(const clap_plugin* plugin, const clap_process* process)
{
    auto& p = of(plugin);
    FlushDenormals flush;
    if (!process->audio_outputs_count || !process->audio_outputs)
        return CLAP_PROCESS_ERROR;
    auto& out = process->audio_outputs[0];
    if (!out.data32 || !out.channel_count || !out.data32[0])
        return CLAP_PROCESS_ERROR;
    uint32_t frames = process->frames_count;
    float* l = out.data32[0];
    float* r = out.channel_count > 1 ? out.data32[1] : nullptr;
    if (!r)
    {
        if (p.spare.size() < frames)
            return CLAP_PROCESS_ERROR;
        r = p.spare.data();
    }
    out.constant_mask = 0;
    apply(p, process->out_events);
    if (process->transport)
        transport(p.engine, *process->transport);
    auto* in = process->in_events;
    uint32_t at = 0;
    auto render = [&](uint32_t end)
    {
        if (end <= at)
            return;
        if (!at)
            auditionTouch(p, frames);
        p.engine.render(l + at, r + at, int(end - at));
        p.fade.apply(l + at, r + at, end - at);
        at = end;
    };
    if (in)
        for (uint32_t i = 0, n = in->size(in); i < n; ++i)
        {
            auto* e = in->get(in, i);
            if (e)
            {
                render(std::min(frames, e->time));
                handle(p, e);
            }
        }
    render(frames);
    if (p.opened)
    {
        int lights = 0;
        for (auto& v : p.engine.voices)
            if (v.owner)
                ++lights;
        uint32_t pads = 0, newest = 0;
        int latest = p.latest.load(std::memory_order_relaxed);
        for (int i = 0; i < p.engine.heldEnd; ++i)
        {
            const auto& h = p.engine.held[i];
            if (!h.id)
                continue;
            pads |= 1u << h.slot;
            if (h.id > newest)
            {
                newest = h.id;
                latest = h.slot * 16 + h.count;
            }
        }
        bool moved = p.lamps.exchange(lights) != lights;
        moved |= p.latest.exchange(latest) != latest; // before the pad that explains it
        moved |= p.pads.exchange(pads) != pads;
        int current = p.engine.stepIndex();
        if (lights || pads)
        {
            moved |= p.step.exchange(current) != current;
            int cursor = int(uint64_t(p.engine.arpGrid.index) & 0x3fffffff);
            moved |= p.cursor.exchange(cursor) != cursor;
        }
        // A held touch only needs an occasional redraw for the lost-UP
        // watchdog. The step and note indicators still update immediately.
        if (moved || (p.audition >= 0 && p.timeout >= p.engine.rate * .5f))
            p.draw();
    }
    return !p.fade.active() && p.engine.asleep ? CLAP_PROCESS_SLEEP : CLAP_PROCESS_CONTINUE;
}
bool preferred(const void*, uint16_t* w, uint16_t* h)
{
    if (!w || !h)
        return false;
    *w = 780;
    *h = 285;
    return true;
}
Plugin& ui(const void* plugin)
{
    return of(static_cast<const clap_plugin*>(plugin));
}
void openScreen(const void* plugin, uint16_t w, uint16_t h)
{
    auto& p = ui(plugin);
    p.ripple = {};
    p.opened = true;
    p.screen.w = std::max<int>(1, w);
    p.screen.h = std::max<int>(1, h);
    p.redraw = false;
    p.draw();
    p.suggest();
}
void closeScreen(const void* plugin)
{
    auto& p = ui(plugin);
    p.ripple = {};
    p.opened = false;
    p.clearXY();
    p.screen.xy = {};
    p.tapped = -1;
    p.screen.drag = -1;
    p.screen.list = false;
    p.screen.help = false;
    if (p.touch.exchange(-1) >= 0)
        p.wake();
}
uint32_t renderScreen(const void* plugin, const sixteen_screen_surface_t* s, bool full, sixteen_screen_rect_t* d,
                      uint32_t count)
{
    if (!s || s->struct_size < sizeof(*s) || s->version != 2 || !s->pixels || !s->width || !s->height ||
        s->stride < s->width || !count || !d)
        return 0;
    auto& p = ui(plugin);
    auto& page = p.screen;
    bool redraw = p.redraw.exchange(false);
    if (!redraw && !full && !p.ripple.active())
        return 0;
    if ((redraw || full) && p.touch >= 0)
        ++p.heartbeat;
    full = full || page.w != s->width || page.h != s->height;
    page.w = s->width;
    page.h = s->height;
    // Effect-only frames reuse the clean panel without polling the synth.
    Screen::Damage changes{};
    if (redraw || full)
        changes = page.draw(p.snapshot().data(), p.step, p.lamps, p.pads, p.cursor, p.latest);
    if (p.ripple.advance(s->now_ms, changes) && p.panel && p.panel->request_redraw)
        p.panel->request_redraw(p.host);
    auto n = page.present(*s, full, d, count, changes);
    if (n && p.ripple.count)
        p.ripple.paint(page, *s);
    return n;
}
// A tone is an edit. Leave the pad and rhythm values and their pending gestures alone.
void chooseTone(Plugin& p, int index)
{
    p.screen.list = false;
    p.screen.help = false;
    const auto& tone = factoryPatches[index];
    if (!sameTone(tone.data(), p.values))
    {
        applyPatch(p, tone.data(), Plugin::loadTone);
        p.mark();
    }
    else
        p.draw();
}
bool selectorTurn(const void* plugin, int32_t delta)
{
    auto& p = ui(plugin);
    if (delta)
    {
        const int current = matchingTone(p.snapshot().data());
        const int start = current < 0 ? (delta > 0 ? -1 : 0) : current;
        chooseTone(p, (start + delta % presetCount + presetCount) % presetCount);
    }
    return true;
}
bool selectorPush(const void* plugin)
{
    auto& p = ui(plugin);
    p.clearXY();
    p.screen.help = false;
    p.screen.list = !p.screen.list;
    p.screen.drag = -1;
    if (p.touch.exchange(-1) >= 0)
        p.wake();
    p.draw();
    return true;
}
bool touchScreen(const void* plugin, int32_t phase, int32_t x, int32_t y)
{
    auto& p = ui(plugin);
    auto& s = p.screen;
    if (phase == SIXTEEN_TOUCH_UP)
    {
        p.ripple.held = false;
        if (s.drag == -4 && !s.xy.hold)
            p.clearXY();
        if (p.touch.exchange(-1) >= 0)
            p.wake();
        s.drag = -1;
        return true;
    }
    if (x < 0 || y < 0 || x >= s.w || y >= s.h)
        return false;
    x = x * 780 / s.w;
    y = y * 285 / s.h;
    bool down = phase == SIXTEEN_TOUCH_DOWN;
    if (phase == SIXTEEN_TOUCH_MOVE)
        p.ripple.move(x, y);
    if (down)
    {
        p.ripple.begin(x, y);
        p.draw();
        s.drag = -1;
        if (p.touch.exchange(-1) >= 0)
            p.wake();
        if (y < Screen::header && std::abs(x - XY::buttonX) < XY::buttonWidth / 2 + 8)
        {
            if (s.list)
                return selectorPush(plugin); // BACK
            p.clearXY();
            s.xy.open = !s.xy.open;
            s.xy.hold = false;
            s.help = false;
            p.draw();
            return true;
        }
        if (!s.list && !s.xy.open && y < Screen::header &&
            (std::abs(x - Screen::shapeX) < 65 || std::abs(x - Screen::modX) < 65))
        {
            s.page = x < (Screen::shapeX + Screen::modX) / 2 ? shapePage : modPage;
            p.suggest();
            p.draw();
            return true;
        }
        if (!s.list && y < Screen::header && std::abs(x - Screen::helpX) < Screen::helpWidth / 2 + 8)
        {
            s.help = !s.help;
            p.draw();
            return true;
        }
        if (s.help && y >= Screen::header && (s.xy.open || y < Screen::tabs))
        {
            // A dismissal must not edit the control underneath the guide.
            s.help = false;
            p.draw();
            return true;
        }
        if (y < Screen::header)
            return true; // The glass also accepts a stroke away from the controls.
        if (s.list)
        {
            // The trailing pixels belong to the bottom row.
            int index = std::min(3, (y - Screen::header) / Screen::toneRow) * 4 + x * 4 / 780;
            chooseTone(p, index);
            return true;
        }
        if (s.xy.open)
        {
            if (x < XY::left)
            {
                int row = (y - XY::top) / XY::row;
                if (row >= 4)
                {
                    s.xy.hold = !s.xy.hold;
                    if (!s.xy.hold)
                        p.clearXY();
                }
                else if (s.xy.mode != row + 1)
                {
                    p.clearXY();
                    s.xy.mode = XY::Mode(row + 1);
                }
                p.draw();
                return true;
            }
            if (y >= XY::top + XY::height)
                return true;
            s.drag = -4;
        }
        else if (y >= Screen::tabs)
        {
            s.page = x / 65;
            p.suggest();
            p.draw();
            return true;
        }
        else if (s.page == shapePage && x < Screen::padWidth)
            s.drag = -5;
        else if (s.page == shapePage && x / Screen::cell == 4)
        {
            if (p.change(layout, y < Screen::motionMiddle ? 0.f : 1.f))
                p.edited();
            return true;
        }
        else if (Screen::pictures(s.page))
        {
            const int choice = Screen::choiceAt(s.page, x, y);
            if (choice != -1)
            {
                // The key under the first touch counts, wherever the finger drifts from there.
                if (choice >= 0 && p.change(control(s.page, x / Screen::cell, 0), float(choice)))
                    p.edited();
                return true;
            }
            const auto pull = Screen::pull(s.page, x, y, 0);
            s.drag = pull.id;
            s.second = pull.second == paramCount ? -1 : int(pull.second);
            s.across = pull.across;
            s.up = pull.up;
            s.prevY = y;
            s.prevX = x;
            s.dragValue = p.values[s.drag];
            s.spots[0] = spot(pull.id, s.dragValue);
            if (s.second >= 0)
                s.spots[1] = spot(pull.second, p.values[s.second]);
            s.pulled = false;
            auto& a = paramTable[s.drag];
            // Touching a picture leaves its settings alone until the finger moves.
            if (a.kind == Kind::continuous)
                return true;
            float v = s.dragValue + (x % Screen::cell < Screen::cell / 2 ? -1 : 1);
            s.dragValue = v > a.max ? a.min : v < a.min ? a.max : v;
            p.change(s.drag, s.dragValue);
        }
        else if (s.page == 0 || s.page == 1)
        {
            s.drag = -2;
            s.prevX = -1;
        }
        else
            s.drag = -3;
    }
    if (s.drag == -5)
    {
        const bool horizontal = p.change(detune, XY::padDetune(x, Screen::padWidth));
        const bool vertical = p.change(morph, XY::padShape(y - Screen::header));
        if (horizontal || vertical)
            p.edited();
        return true;
    }
    if (s.drag == -4)
    {
        s.xy.position(x, y, down);
        p.sendXY();
        return true;
    }
    if (s.drag == -3)
    {
        int slot = std::clamp((Screen::header + 2 * Screen::padRow - 1 - y) / Screen::padRow, 0, 1) * 8 + x * 8 / 780;
        if (down)
            p.tapped = slot;
        p.touch = slot;
        ++p.heartbeat;
        p.wake();
        p.draw();
        return true;
    }
    bool moved = down && s.drag >= 0; // The tap itself has made its change.
    if (s.drag == -2)
    {
        int index = Screen::stepAt(x);
        if (index < 0)
            return true;
        int level = Screen::levelAt(y);
        if (y >= Screen::header + Screen::keyTop)
        {
            if (s.prevX == index)
                return true;
            level = grooveLevel(p.snapshot().data(), index) ? 0 : 3;
        }
        if (p.values[pattern] != 8)
        {
            auto v = p.snapshot();
            for (int i = 0; i < 16; ++i)
                p.change(step0 + i, grooveLevel(v.data(), i));
            moved = p.change(pattern, 8);
        }
        moved |= p.change(step0 + index, level);
        s.prevX = index;
    }
    else if (s.drag >= 0)
    {
        auto& a = paramTable[s.drag];
        // A stepped setting has moved at the tap, so a finger may drift 25 pixels before that turns into a drag.
        const bool stepped = a.kind != Kind::continuous;
        const int drift = stepped ? 25 : 8;
        if (!down && !s.pulled)
        {
            const int dx = x - s.prevX, dy = y - s.prevY;
            if (std::abs(dy) <= drift && (stepped || std::abs(dx) <= drift))
                return true;
            s.pulled = true;
            s.prevX += std::clamp(dx, -drift, drift);
            s.prevY += std::clamp(dy, -drift, drift);
        }
        const float dx = x - s.prevX, dy = s.prevY - y;
        if (!down && stepped)
            moved = p.change(s.drag, s.dragValue + dy * .1f);
        else if (!down)
        {
            const float right = s.across ? dx / s.across : 0, higher = s.up ? dy / s.up : 0;
            moved = p.change(s.drag, valueAt(Id(s.drag), s.spots[0] + right + (s.second < 0 ? higher : 0)));
            if (s.second >= 0)
                moved |= p.change(s.second, valueAt(Id(s.second), s.spots[1] + higher));
        }
    }
    else
        return p.ripple.held;
    if (moved)
        p.edited();
    return true;
}
const sixteen_plugin_screen_t panelExtension{sizeof(sixteen_plugin_screen_t),
                                             2,
                                             preferred,
                                             openScreen,
                                             closeScreen,
                                             renderScreen,
                                             touchScreen,
                                             selectorTurn,
                                             selectorPush};
// A key picks a chord in Chords mode, so the host passes its track transpose here and leaves it out of the keys.
void setTranspose(const clap_plugin* plugin, int32_t semitones)
{
    of(plugin).engine.trackTranspose = std::clamp<int32_t>(semitones, -127, 127);
}
const sixteen_plugin_transpose_t transposeExtension{sizeof(sixteen_plugin_transpose_t), SIXTEEN_TRANSPOSE_VERSION,
                                                    setTranspose};
const void* pluginExtension(const clap_plugin*, const char* id)
{
    if (!std::strcmp(id, SIXTEEN_EXT_SCREEN))
        return &panelExtension;
    if (!std::strcmp(id, SIXTEEN_EXT_TRANSPOSE))
        return &transposeExtension;
    if (std::strcmp(id, CLAP_EXT_REMOTE_CONTROLS) == 0 || std::strcmp(id, CLAP_EXT_REMOTE_CONTROLS_COMPAT) == 0)
        return &remoteExtension;
    if (std::strcmp(id, CLAP_EXT_PARAMS) == 0)
        return &paramsExtension;
    if (std::strcmp(id, CLAP_EXT_STATE) == 0)
        return &stateExtension;
    if (std::strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0)
        return &audioExtension;
    if (std::strcmp(id, CLAP_EXT_NOTE_PORTS) == 0)
        return &noteExtension;
    if (std::strcmp(id, CLAP_EXT_PRESET_LOAD) == 0 || std::strcmp(id, CLAP_EXT_PRESET_LOAD_COMPAT) == 0)
        return &presetExtension;
    return nullptr;
}

void pluginMainThread(const clap_plugin* plugin)
{
    of(plugin).remap();
}
// Factory -----------------------------------------------------------------------------------------------------

uint32_t factoryCount(const clap_plugin_factory*)
{
    return 1;
}
const clap_plugin_descriptor* factoryDescriptor(const clap_plugin_factory*, uint32_t index)
{
    return index == 0 ? &descriptor : nullptr;
}

const clap_plugin* factoryCreate(const clap_plugin_factory*, const clap_host* host, const char* id)
{
    if (host == nullptr || id == nullptr || !clap_version_is_compatible(host->clap_version) ||
        std::strcmp(id, descriptor.id) != 0)
        return nullptr;
    void* memory = ::operator new(sizeof(Plugin), std::align_val_t(64), std::nothrow);
    if (memory == nullptr)
        return nullptr;
    auto* p = new (memory) Plugin();
    p->host = host;
    p->clap = {&descriptor, p,          pluginInit,  pluginDestroy, pluginActivate,  pluginDeactivate,
               pluginStart, pluginStop, pluginReset, pluginProcess, pluginExtension, pluginMainThread};
    return &p->clap;
}

const clap_plugin_factory factory{factoryCount, factoryDescriptor, factoryCreate};

// Preset discovery: one provider, one location inside the plug-in, the sounds of presets.h.
const clap_preset_discovery_provider_descriptor presetProviderDescriptor{CLAP_VERSION, "com.hdslave.riptide.presets",
                                                                         "hdslave Mist sounds", "hdslave"};

bool providerInit(const clap_preset_discovery_provider* provider)
{
    const auto* indexer = static_cast<const clap_preset_discovery_indexer*>(provider->provider_data);
    const clap_preset_discovery_location location{CLAP_PRESET_DISCOVERY_IS_FACTORY_CONTENT, "Factory",
                                                  CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN, nullptr};
    return indexer->declare_location(indexer, &location);
}

void providerDestroy(const clap_preset_discovery_provider* provider)
{
    delete provider;
}

bool providerMetadata(const clap_preset_discovery_provider*, uint32_t kind, const char*,
                      const clap_preset_discovery_metadata_receiver* r)
{
    if (kind != CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN)
        return false;
    const clap_universal_plugin_id plugin{"clap", descriptor.id};
    for (const auto& preset : presetTable)
    {
        if (!r->begin_preset(r, preset.name, preset.key))
            break;
        r->add_plugin_id(r, &plugin);
        r->set_flags(r, CLAP_PRESET_DISCOVERY_IS_FACTORY_CONTENT);
        r->add_creator(r, "hdslave");
    }
    return true;
}

const void* providerExtension(const clap_preset_discovery_provider*, const char*)
{
    return nullptr;
}

uint32_t presetFactoryCount(const clap_preset_discovery_factory*)
{
    return 1;
}
const clap_preset_discovery_provider_descriptor* presetFactoryDescriptor(const clap_preset_discovery_factory*,
                                                                         uint32_t index)
{
    return index == 0 ? &presetProviderDescriptor : nullptr;
}
const clap_preset_discovery_provider* presetFactoryCreate(const clap_preset_discovery_factory*,
                                                          const clap_preset_discovery_indexer* indexer,
                                                          const char* id)
{
    if (indexer == nullptr || id == nullptr || std::strcmp(id, presetProviderDescriptor.id) != 0)
        return nullptr;
    return new (std::nothrow) clap_preset_discovery_provider{&presetProviderDescriptor,
                                                             const_cast<clap_preset_discovery_indexer*>(indexer),
                                                             providerInit,
                                                             providerDestroy,
                                                             providerMetadata,
                                                             providerExtension};
}

const clap_preset_discovery_factory presetFactory{presetFactoryCount, presetFactoryDescriptor, presetFactoryCreate};

bool entryInit(const char*)
{
    return true;
}
void entryDeinit()
{
}
const void* entryFactory(const char* id)
{
    if (std::strcmp(id, CLAP_PLUGIN_FACTORY_ID) == 0)
        return &factory;
    if (std::strcmp(id, CLAP_PRESET_DISCOVERY_FACTORY_ID) == 0 ||
        std::strcmp(id, CLAP_PRESET_DISCOVERY_FACTORY_ID_COMPAT) == 0)
        return &presetFactory;
    return nullptr;
}
} // namespace
} // namespace mist

extern "C" CLAP_EXPORT const clap_plugin_entry clap_entry{CLAP_VERSION, mist::entryInit, mist::entryDeinit,
                                                          mist::entryFactory};
