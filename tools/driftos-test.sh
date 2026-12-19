#!/bin/sh
# Run in the headless host image with the plug-in in /work and the matching DriftOS build mounted read-only at /drift.
set -eu
cd /work
D=/drift
B=$D/build/headless
c++ -std=c++20 -g -DAPP_OS_linux=1 -DAPP_PLATFORM_headless=1 -DAPP_RT_CHECKS=1 -I$D/src -isystem $D/sdk/sp16-clap/include -isystem $D/third_party/clap/include -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer tests/driftos.cpp $B/src/plugin/libapp_plugin.a $B/src/engine/libapp_engine.a $B/src/fx/libapp_fx.a $B/src/params/libapp_params.a $B/src/model/libapp_model.a $B/src/dsp/libapp_dsp.a $B/src/presets/libapp_presets.a $B/src/base/libapp_base.a -ldl -lrt $B/third_party/serd/libsp16_serd.a -o build/driftos-test
build/driftos-test
