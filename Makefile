OUT := build
CXX ?= g++
ARM ?= arm-linux-gnueabi-g++
BASE := -std=c++17 -Wall -Wextra -Werror -DRIPTIDE_SP16 -Ithird_party/clap/include -Ithird_party/sp16plugins -Isrc -Ibuild
COMMON := -O3 -ffp-contract=fast -fno-math-errno -fno-trapping-math
NATIVE := $(COMMON) -mcpu=cortex-a55
UNIT := $(COMMON) -march=armv7-a -mtune=cortex-a9 -mfpu=neon -mfloat-abi=softfp
PLUGIN := -fno-exceptions -fno-rtti -fvisibility=hidden -fPIC -ffunction-sections -fdata-sections
LINK := -shared -s -static-libgcc -static-libstdc++ -Wl,--gc-sections -Wl,-z,now -Wl,-O1 -Wl,--version-script=src/exports.map
CHORDS := $(wildcard mac-clap/src/* src/*chord*.h src/params.h src/progressions.h src/mood*.h)
HEADERS := $(wildcard src/*.h) $(CHORDS) build/voicings.inc build/trance.inc
SOURCES := src/riptide.cpp src/screen.cpp
DEPS := $(HEADERS) $(SOURCES) build/type.h src/exports.map Makefile
QEMU := qemu-arm -cpu cortex-a9 -L /opt/sp16/sysroot
.PHONY: all sp16 preview test check sanitize
all: sp16
sp16: build/Mist-sp16.clap
preview: build/Mist-preview.clap
build/voicings.inc: tools/voicings.cpp $(CHORDS)
	@mkdir -p build
	$(CXX) $(BASE) $(NATIVE) $< -o build/voicings
	build/voicings > $@.tmp && mv $@.tmp $@
build/trance.inc: tools/trance.cpp tools/expand.h src/voicings.h build/voicings.inc
	$(CXX) $(BASE) $(NATIVE) $< -o build/trance
	build/trance > $@.tmp && mv $@.tmp $@
build/Mist-sp16.clap: $(DEPS)
	$(ARM) $(BASE) $(UNIT) $(PLUGIN) $(SOURCES) $(LINK) -o $@
build/Mist-preview.clap: $(DEPS)
	$(CXX) $(BASE) $(NATIVE) $(PLUGIN) $(SOURCES) $(filter-out -static-libgcc -static-libstdc++,$(LINK)) -o $@
build/host: tests/host.cpp $(HEADERS) tests/png.h tests/wav.h
	$(CXX) $(BASE) $(NATIVE) $< -ldl -o $@
build/unit: tests/host.cpp $(HEADERS) tests/png.h tests/wav.h
	$(ARM) $(BASE) $(UNIT) $< -no-pie -static-libstdc++ -static-libgcc -ldl -o $@
test: preview build/host
	build/host build/Mist-preview.clap > build/preview-check.log
	cat build/preview-check.log
	grep '^audio ' build/preview-check.log > build/preview-fingerprints.txt
	diff -u tests/fingerprint-preview.txt build/preview-fingerprints.txt
check: sp16 build/unit
	sp16-check-glibc build/Mist-sp16.clap
	$(QEMU) build/unit build/Mist-sp16.clap > build/unit-check.log
	$(QEMU) build/unit build/Mist-sp16.clap stress build/Mist-stress.wav >> build/unit-check.log
	cat build/unit-check.log
	grep -E '^(audio|stress) ' build/unit-check.log > build/unit-fingerprints.txt
	diff -u tests/fingerprint-sp16.txt build/unit-fingerprints.txt
sanitize: $(DEPS)
	$(CXX) $(BASE) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all $(PLUGIN) $(SOURCES) -shared -o build/sanitize.clap
	$(CXX) $(BASE) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all tests/host.cpp -ldl -o build/sanitize
	build/sanitize build/sanitize.clap
	build/sanitize build/sanitize.clap stress
