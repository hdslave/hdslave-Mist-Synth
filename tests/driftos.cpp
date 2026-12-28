// Optional integration test linked with DriftOS's Linux headless host libraries.
#include "base/rt/RealtimeContract.h"
#include "engine/BlockContext.h"
#include "plugin/clap/DsoRegistry.h"
#include "plugin/clap/Instance.h"
#include "plugin/clap/PluginScreen.h"
#include "plugin/clap/RemoteControls.h"
#include "png.h"
#include "../src/params.h"
#include <clap/factory/preset-discovery.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
int main()
{
    using namespace plugin::clap;
    DsoRegistry reg;
    auto made = Instance::create(reg, "/work/build/Mist-preview.clap", "com.hdslave.riptide", Role::Instrument);
    assert(made);
    auto& i = *made.value();
    assert(i.activate(44100.0));
    PluginScreen screen(i);
    RemoteControls rc(i);
    assert(screen.open() && screen.version() == 2);
    assert(rc.pageCount() == mist::pageCount && i.canLoadPresets());
    engine::BlockContext ctx{};
    ctx.playing = true;
    ctx.bpm = 138;
    float peak = 0;
    int id = 0;
    auto block = [&](bool strike = false)
    {
        base::rt::ScopedRealtimeThread rt;
        if (strike)
        {
            engine::notes::NoteEvent e;
            if (id)
            {
                e.kind = engine::notes::NoteKind::AllOff;
                i.pushNote(e);
                e.frame = 7;
            }
            e.kind = engine::notes::NoteKind::On;
            e.key = 60 + (id % 16);
            e.velocity = 110;
            e.noteId = ++id;
            i.pushNote(e);
        }
        float l[64]{}, r[64]{};
        ctx.ppqEnd = ctx.ppqStart + 64 * ctx.bpm / 44100 / 60;
        i.process(ctx, nullptr, nullptr, l, r);
        for (auto* side : {l, r})
            for (int j = 0; j < 64; ++j)
            {
                assert(std::isfinite(side[j]) && std::abs(side[j]) <= 1.0001f);
                peak = std::max(peak, std::abs(side[j]));
            }
        ++ctx.blockIndex;
        ctx.ppqStart = ctx.ppqEnd;
    };
    for (int b = 0; b < 280; ++b)
        block(b == 0);
    i.idle(400);
    rc.idle(400);
    assert(peak > .05f);
    assert(!screen.frame(400).empty());
    assert(writePng("build/driftos.png", screen.pixels(), screen.width(), screen.height(), screen.stride()));
    // Land on a different page first. A repeat tap on the current
    // page is allowed to leave the retained surface untouched.
    assert(screen.touch(0, 11 * 65 + 32, 260));
    screen.releaseTouch();
    i.idle(450);
    rc.idle(450);
    assert(!screen.frame(450).empty());
    for (int page = 0; page < mist::pageCount; ++page)
    {
        int now = 500 + 90 * page;
        if (page < mist::tabCount)
            assert(screen.touch(0, page * 65 + 32, 260));
        else
            assert(screen.touch(0, page == mist::shapePage ? 364 : 502, 25));
        screen.releaseTouch();
        i.idle(now);
        rc.idle(now);
        assert(rc.pageIndex() == page);
        for (int k = 0; k < 6; ++k)
            assert(rc.paramFor(k, false));
        assert(!screen.frame(now).empty());
    }
    // A touch on SHAPE edits the stored sound, unlike a live XY sweep.
    assert(screen.touch(0, 364, 25));
    screen.releaseTouch();
    assert(screen.touch(0, 14, 209));
    assert(screen.touch(1, 505, 84));
    screen.releaseTouch();
    block();
    i.idle(1700);
    rc.idle(1700);
    assert(rc.pageIndex() == mist::shapePage);
    assert(i.value(mist::morph) == 100 && i.value(mist::detune) == 100 && i.stateDirty());
    assert(screen.touch(0, 502, 25));
    screen.releaseTouch();
    i.idle(1750);
    rc.idle(1750);
    assert(rc.pageIndex() == mist::modPage);
    assert(i.value(mist::detune1) == 0);
    assert(rc.turn(0, false, 3, 1800));
    block();
    i.idle(1850);
    rc.endGestures();
    block();
    assert(i.value(mist::detune1) > 0);
    assert(i.loadPreset(CLAP_PRESET_DISCOVERY_LOCATION_PLUGIN, {}, "ion-trail"));
    assert(i.takePresetLoaded() && i.value(mist::arp) == 3 && i.value(mist::cutoff) == 44);
    assert(i.setValue(mist::key, 5));
    assert(i.setValue(mist::arpDiv, 1));
    assert(i.setValue(mist::depth, 37));
    block();
    i.idle(1880);
    const auto checkSetup = [&]
    {
        assert(i.value(mist::key) == 5 && i.value(mist::arp) == 3);
        assert(i.value(mist::arpDiv) == 1 && i.value(mist::depth) == 37);
    };
    i.clearDirty();
    // The panel's rotary and touch paths must update the host's parameter cache without reporting a preset load.
    assert(screen.selectorTurn(1));
    block();
    i.idle(1900);
    assert(!i.takePresetLoaded() && i.stateDirty() && i.value(mist::cutoff) == 57);
    checkSetup();
    i.clearDirty();
    assert(screen.selectorPush() && screen.touch(0, 97, 90));
    screen.releaseTouch();
    block();
    i.idle(1950);
    assert(!i.takePresetLoaded() && i.stateDirty() && i.value(mist::cutoff) == 73);
    checkSetup();
    // A host knob can move the sound off every tile. Start from the first tone on the next clockwise click.
    assert(i.setValue(mist::cutoff, 51));
    block();
    i.idle(1960);
    assert(i.value(mist::cutoff) == 51);
    i.clearDirty();
    assert(screen.selectorTurn(1));
    block();
    i.idle(1980);
    assert(!i.takePresetLoaded() && i.stateDirty() && i.value(mist::cutoff) == 73);
    checkSetup();
    puts("DriftOS kept the key, arp and gate and received each tone as an edit");
    auto state = i.saveState();
    assert(state && !state.value().empty());
    std::printf("DriftOS opened screen v%d %dx%d, %d pages, %zu params, %zu state bytes, peak %.4f\n",
                screen.version(), screen.width(), screen.height(), rc.pageCount(), i.params().size(),
                state.value().size(), peak);
    // Apply edits through the actual DriftOS queue, then keep the screen
    // open through changes of tempo, filter tracking and room size.
    assert(i.setValue(mist::arp, 7));
    assert(i.setValue(mist::arpDiv, 0));
    assert(i.setValue(mist::depth, 92));
    assert(i.setValue(mist::target, 2));
    assert(i.setValue(mist::phaseMix, 34));
    assert(i.setValue(mist::chorus, 41));
    assert(i.setValue(mist::echo, 38));
    assert(i.setValue(mist::reverb, 34));
    assert(i.setValue(mist::shimmer, 40));
    assert(i.setValue(mist::release, 640));
    assert(i.setValue(mist::morph, 27));
    assert(i.setValue(mist::layout, 1));
    assert(i.setValue(mist::detune1, -23));
    assert(i.setValue(mist::morph2, 42));
    assert(i.setValue(mist::fmDepth, 89));
    assert(i.setValue(mist::filter, 1));
    peak = 0;
    for (int b = 0; b < 8400; ++b)
    {
        if (b % 417 == 0)
        {
            ctx.bpm = 120 + b % 47;
            assert(i.setValue(mist::size, 45 + b % 46));
            assert(i.setValue(mist::tracking, b % 50));
        }
        block(b % 131 == 0);
        if (b % 23 == 0)
        {
            int now = 2000 + b * 64 * 1000 / 44100;
            i.idle(now);
            rc.idle(now);
            // Keep the screen active over the full effects stack. Start on
            // the title so the gesture never changes a synth control.
            if (b == 0)
                assert(screen.touch(0, 67, 40));
            else
                assert(screen.touch(1, 40 + (b / 23 * 17) % 700, 125 + (b / 23 * 7) % 50));
            screen.frame(now);
        }
    }
    screen.releaseTouch();
    assert(peak > .05f && i.value(mist::arp) == 7 && i.hostThreadViolations() == 0);
    // A held XY point is performance input. Check all four modes in
    // DriftOS while notes and the full effects stack continue.
    assert(screen.touch(0, 640, 25));
    screen.releaseTouch();
    assert(screen.touch(0, 59, 260));
    screen.releaseTouch();
    auto beforeXY = i.saveState();
    assert(beforeXY);
    for (int mode = 0; mode < 4; ++mode)
    {
        assert(screen.touch(0, 59, 73 + 47 * mode));
        screen.releaseTouch();
        for (int frame = 0; frame < 48; ++frame)
        {
            assert(screen.touch(frame == 0 ? 0 : 1, 125 + frame * 13, 163 + int(67 * std::cos(.27 * frame))));
            for (int k = 0; k < 23; ++k)
                block(frame % 13 == 0 && k == 0);
            int at = 14500 + 33 * (mode * 48 + frame);
            i.idle(at);
            rc.idle(at);
            assert(!screen.frame(at).empty());
        }
        screen.releaseTouch();
        block();
        auto afterXY = i.saveState();
        assert(afterXY && beforeXY.value() == afterXY.value());
    }
    assert(screen.touch(0, 640, 25));
    screen.releaseTouch();
    block();
    assert(i.hostThreadViolations() == 0);
    puts("DriftOS XY held gestures in all four modes, 4416 audio blocks, unchanged saved state");
    assert(i.loadState(state.value()));
    block(true);
    i.idle(21000);
    checkSetup();
    std::printf("DriftOS 8400 full-stack blocks, peak %.4f, state restored, no host thread violations\n", peak);
    // No audio processing or idle events here. A touch must request its own
    // follow-up frames and stop exactly on the original picture.
    assert(screen.touch(0, 747, 265));
    screen.releaseTouch();
    screen.frame(21200); // Let the tab touch settle before taking a clean reference.
    screen.invalidate();
    assert(!screen.frame(21800).empty());
    std::vector<uint32_t> resting(screen.pixels(), screen.pixels() + screen.height() * screen.stride());
    for (bool loaded : {false, true})
    {
        int at = loaded ? 24000 : 22500, interval = loaded ? 100 : 33;
        assert(screen.touch(0, 65, 126));
        screen.releaseTouch();
        screen.frame(at, loaded);
        assert(!screen.frame(at + interval, loaded).empty());
        assert(!std::equal(resting.begin(), resting.end(), screen.pixels()));
        for (int ms = 2 * interval; ms <= 700; ms += interval)
            screen.frame(at + ms, loaded);
        assert(std::equal(resting.begin(), resting.end(), screen.pixels()));
        auto total = screen.renders();
        screen.frame(at + 900, loaded);
        assert(total == screen.renders());
    }
    for (bool loaded : {false, true})
    {
        int at = loaded ? 30000 : 27000, interval = loaded ? 100 : 33;
        assert(screen.touch(0, 60, 32));
        screen.frame(at, loaded);
        for (int j = 1; j <= 12; ++j)
        {
            assert(screen.touch(1, 70 + 49 * j, 125));
            auto dirty = screen.frame(at += interval, loaded);
            assert(!dirty.empty());
            assert(!std::equal(resting.begin(), resting.end(), screen.pixels()));
        }
        screen.releaseTouch();
        for (int j = 0; j < 12; ++j)
            screen.frame(at += interval, loaded);
        assert(std::equal(resting.begin(), resting.end(), screen.pixels()));
        auto total = screen.renders();
        screen.frame(at + 500, loaded);
        assert(total == screen.renders());
    }
    puts("DriftOS tap and drag restored at normal and throttled cadence, then stopped requesting frames");
    screen.close();
    for (int b = 0; b < 8 && !i.detach(); ++b)
        block();
}
