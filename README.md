# hdslave Mist

Mist is an eight-voice Super Saw synth for DriftOS on the SP-16. Play sixteen chord pads through a tempo-synced trance gate and arpeggiator, then drag across the glass to spread seven oscillators and morph them from saw to square.

![Mist's GATE page with the sixteen steps of Blue Hour's Rush pattern](docs/gate.png)

Version **0.7.0** uses `com.hdslave.mist` for `Mist.clap`. The saved sound format and existing preset keys are unchanged. Back up projects and standalone presets before upgrading.

[Download Mist 0.7.0 for SP-16](https://github.com/hdslave/hdslave-Mist-Synth/releases/download/sp16-v0.7.0/Mist-0.7.0-SP-16.zip) · [Checksum](https://github.com/hdslave/hdslave-Mist-Synth/releases/download/sp16-v0.7.0/Mist-0.7.0-SP-16.sha256) · [Oscillator pad](#shaping-the-oscillators)

**Upgrading from an older project** requires [DriftOS plug-in ID migration](https://github.com/hdslave/DriftOS/commit/72649a1a60a67cca99ad7870d1e2219bd3dfb31e). DriftOS 0.0.7 predates the change. Keep [Mist 0.6.6](https://github.com/hdslave/hdslave-Mist-Synth/releases/tag/sp16-v0.6.6) with those projects if you use that host.

For standalone user presets, use [DriftOS with Mist 0.7.0 bundled](https://github.com/hdslave/DriftOS/commit/551c9fffe91e823f1a82366228bdad1638352390) or a later build. The browser finds sounds saved under the previous ID. Saving an edit writes a copy under the new ID and keeps the original.

## First play

Unzip the download on your computer. On the USB stick you start DriftOS from, open the `Plugins` folder (make it at the root of the stick if there is none) and drag `Mist.clap` and the `Mist` folder into it. If the computer asks, replace the older copies of these two. This guide and the licences are in `Mist/docs/`.

Up to version 0.6.5 the file was called `Plugins/Riptide.clap`. Delete that file if it is still on the stick. Open a copy of your project and check its sound and automation before saving. Keep the older plug-in with the original project if you still use an older DriftOS build.

Choose **hdslave Mist** on a PLUGIN track. The initial sound matches **Blue Hour**. DriftOS shows **INIT** until you load a preset. Set the project to 138 BPM and play **01 → 02 → 04 → 03** in the Dawn set, one bar per pad. Load **Ion Trail** from the PRESET card for the same chord changes as a plucked arpeggio. **White Caps** plays the chord in triplet stabs.

Use the **PRESET** card above Mist to load or save a complete setup. Factory presets start with the default pads and playing settings. Your own presets recall the pads, playing settings, rhythm and sound you saved.

To keep the chords and rhythm while you try different sounds, turn the SP-16’s rotary selector. It changes SAW through SPACE plus SHAPE and MOD. Play the pad again to hear the new tone. DriftOS keeps the preset name and adds an asterisk when you edit it. Save the project to keep your changes.

Push the selector to open **TONE ONLY**. The lit tile matches the current sound. If you edit the sound until no tile matches, one click clockwise selects Super Saw and one click anticlockwise selects Wide Pulse.

## The original Super Saw

Blue Hour keeps the original 0.1.0 sound restored in 0.4.0. Hold a Dawn pad on Blue Hour. The centre saw stays in tune while six saws at slightly different pitches beat against it. Detune sets their spacing. Mix sets the balance between those saws and the centre. Stereo controls how far the two groups spread. The octave sub starts at its own phase. The sharp ramp edges bring back the original upper harmonics and high-note aliasing.

The pump returns to its original response on each quarter note. Arp accents and chord balance affect the filter as they did in 0.1.0. Reload **White Caps** from the PRESET card to recall its original settings. Existing projects keep their saved controls and play through the restored engine.

The later fixes for delayed strums, overlapping glide, hard stops and transport jumps remain active. These transitions can differ from the original. The original 92 parameter IDs and ranges, preset keys and chord pitches stay unchanged. Mist appends nine controls to the saved state. Older patches open with a pure saw, Classic stereo, centred Fine and no new modulation.

## Playing the panel

Tap to send two ripples across the glass. Drag and the reflection follows your fingertip, leaving a widening wake. Stop or lift and the wake settles in about 0.3 seconds. The next touch starts fresh. To try a sweep without editing a control, start on the Mist logo. You can also trace a circle inside the pool between the two gate banks.

### Shaping the oscillators

![The SHAPE editor with Glass Current selected](docs/shape.png)

Load **Glass Current** from PRESET. Hold a chord and tap **SHAPE** at the top of the panel. Start at 68% Detune and 27% Shape. Drag left to bring the pitches together and right to spread them. Drag up to take the seven waves from saw to square. The curves illustrate the tuning and wave shape before modulation. Edits here stay in the sound when you lift your finger. Save the project or a user preset to recall them.

The first four encoders set Detune, Shape, Mix and Stereo. Detune, Mix and Stereo are shared with SAW. **Classic** spreads two groups of three around the centre oscillator. **Distributed** places the inner pairs closer to the centre. At zero Stereo the layouts sound the same. Fine tunes the instrument up or down by 100 cents.

Tap **MOD** to set the Detune and Shape amounts for each LFO. Set the speed and wave on **LFO 1** and **LFO 2**. A negative amount reverses the movement. In Glass Current, LFO 1 moves Shape while LFO 2 moves Detune. Turn both amounts to zero to hear just your finger on the glass.

For a metallic edge, try **Wire Bloom**. FM Rate sets the internal sine from 20 to 2,000 Hz. FM Depth varies the oscillator frequencies by up to 400 Hz. Set Depth to zero to turn FM off. The sub keeps its own waveform and stays out of the FM sweep.

| Factory preset | TONE ONLY tile | What to listen for |
| --- | --- | --- |
| Hollow Core | Super Square | Square stack and low square sub |
| Glass Current | Moving Glass | Two slow sweeps across the pad |
| Wire Bloom | FM Pluck | Short arpeggio with sine FM |
| Polar Light | Wide Pulse | Wide, shifting waves against the gate |

### XY performance

![Both mode with the X axis on sixteenth notes and Y controlling filter cutoff](docs/xy.png)

Tap **XY** at the top right, hold a hardware chord pad or a MIDI note and drag. The six encoders still edit the sound page you came from. The XY layer sits over those values. Release the screen to hear the underlying settings again, including edits made while playing. Use **?** for the quick guide.

| Mode | Left to right | Bottom to top |
| --- | --- | --- |
| **Both** | Arp rate | Filter cutoff, 18–100% |
| **Arp** | Arp rate | Note length, 8–100% |
| **Tone** | Super Saw detune, 0–100% | Filter cutoff, 18–100% |
| **Shape** | Detune, 0–100% | Saw to square, 0–100% |

![XY Shape with seven oscillator traces and the touch crosshair](docs/xy-shape.png)

Tap **XY → Shape** to play a sweep over the saved sound. Lift to return to the original point or tap **Hold** before the sweep to leave it there. To save the edit, use the **SHAPE** page above the regular controls.

The six rate lanes run from 1/4 through 1/8, 1/8T, 1/16 and 1/16T to 1/32. The divisions follow the transport. Each lane has seven pixels of overlap to steady a held rate. A new touch always selects the lane under your finger. Both and Arp use the current pattern on the ARP page. If Mode is Off, they temporarily use Up Down. Tone and Shape leave the arp alone.

Tap **Hold** before a sweep to keep the last point while you change chords. Tap Hold again to release it. Changing XY modes, opening the tone list, loading a tone or a preset, pressing Back or closing the panel also clears the point. The XY overlay is temporary and stays out of saved patches. To keep a setting in a project, dial the displayed values into the corresponding ARP, SAW, FILTER or SHAPE controls.

Try Blue Hour. Hold a Dawn chord, start in the bottom left of Both and sweep up to 1/16. Move to 1/32 for a short roll and lift to bring back the whole chord.

Mist Current is the instrument’s custom typeface. Barlow stays in the longer guide text. The pool and its reflections are baked into the panel. The build uses the finished font in `assets/` and the drawing source is in `tools/lettering.py`.

Tap **?** in the top right corner for a short guide to the current page. Switch tabs to read the other guides. Tap the guide or **?** to return to the controls. The tap that closes a guide leaves the settings underneath untouched.

Eight voice lights sit beside the Mist logo. DriftOS shows the tempo and the preset name above the panel, and each knob's name and value below it, so Mist leaves them all out and gives the room to the controls. On GATE and PULSE, steps 1–8 sit on the left and 9–16 on the right. A drag can cross the pool between the banks without writing extra steps. Pink follows the playhead. Each stack shows the step level and its horizontal width shows the gate time. A turquoise key is open and a dark key is closed. On PADS and PLAY, a held pad turns turquoise and its pink light comes on.

![Mist's FILTER page with the response curve, the envelope's sweep and the filter types](docs/filter.png)

Tap a bottom tab, SHAPE or MOD to assign six controls to the six encoders, from left to right. On ARP and from SAW to SPACE the panel draws what those six controls do to the sound. Each picture stands above the encoders that shape it, so the names DriftOS shows underneath are its labels.

- **Keys** pick a choice with one tap: the arp pattern, note rates, wave shapes and filter types. They run in the order the encoder turns.
- **Pictures** outside the oscillator pad follow a drag from where the finger lands, and nothing moves in the first eight pixels. Up or right raises the value, except that an attack grows to the left, away from its peak. Beads mark the points that move: a pair of controls on one bead takes one direction each, such as detune sideways and mix upwards. An LFO amount or envelope that runs both ways stops at zero as it crosses the middle.
- **Arrows** mark the two controls that move in steps, Octaves and echo Time. Tap the left or right half to step, or keep dragging. A finger that drifts up to 25 pixels still counts as a tap.

GATE, PULSE, PADS and PLAY use their room for the steps and the pads: turn the encoders for the rest, or drag a value in the strip DriftOS shows below.

Push the selector to open **TONE ONLY**. Tap a tone such as **Echo Pluck** or **Slow Pad**. The bars show the volume envelope, with the filter type alongside. The matching tone lights up. GATE, PULSE, ARP, PADS and PLAY stay as you set them. Tap **BACK** or push the selector again to leave without making a change.

| Page | Try this |
| --- | --- |
| GATE | Hold a chord. Pick one of eight rhythms, then tap the numbered switches to mute or open individual steps. Touch the lower, middle or upper band of a column for three different levels. Slide across to draw. The first edit copies the current pattern into Custom. Width sets the open time. Smooth rounds the edges. Depth at zero bypasses the rhythmic cuts. |
| PULSE | Shorten the sequence to 1–16 steps or rotate it. Route the gate to amplitude, cutoff or both. Bounce alternates left and right. Pump ducks each quarter note and Recovery sets how quickly the sound returns. For a completely steady pad also turn Pump and Bounce down. |
| ARP | Up, Down, Up Down, Outside In, Random, Octave pairs or repeated Chords. The picture shows the next sixteen steps as they will play, and pink marks the current one. Random steps have a color of their own, because any note may come. Set the range to 1–3 octaves. Length, Swing and Accent are independent of the gate. A new pad takes over the pattern. Release it and the last held pad returns. |
| PADS | Pick Original, Factory or Mood, then a progression or set. Choose the key or Mood transposition, voicing and octave. Keys switches to chromatic notes for playing melodies or your own chords. |
| PLAY | Set strum time, timing and velocity variation, bass level, velocity response, chord glide and latch. Use overlapping notes for glide. Set Bass to zero to omit the lowest bass voice. Latch holds one selection until the next strike or a stop. |
| SAW | Each light is one saw: its place is its detuning and its height its level. Detune spreads the six side oscillators. Mix brings them forward against the centre. Stereo opens the field. Blend in a lower saw, square or triangle. Volume sets the output. |
| SHAPE | Drag across the pad for Detune and up for Shape. Tap Classic or Distributed and drag Fine for small pitch adjustments. |
| MOD | Set the four signed LFO amounts, then FM Rate and FM Depth. |
| FILTER and ENV | Choose a 12 or 24 dB/octave low-pass, band-pass or high-pass filter. Drag its response curve sideways for cutoff and up for resonance. The pink arrow is the envelope's sweep. Try a short positive filter envelope for plucks or a slow sweep for pads. ENV has amp ADSR and filter attack and decay. |
| LFO 1 and LFO 2 | Each has a synced triangle, saw, square or sample-and-hold. Drag the beads to route it to pitch, cutoff, level and pan. The pictures show two cycles, or eight values of the sample-and-hold. A flat line is off, and a drag past the middle turns the wave over. The modulation wheel adds vibrato depth to LFO 2. |
| ECHO and SPACE | Set chorus speed and ping-pong delay time in beat divisions. Repeats above the line play on the left, those below on the right, with a mark on every beat. Try a dotted eighth against sixteenth-note chords. SPACE controls synced phaser speed and feedback plus reverb size, decay and shimmer. |

D means dotted and T means triplet. Gate and arp use the host's beat position while playing. When stopped the first pad starts a local clock at the supplied tempo, defaulting to 138 BPM without host tempo. The delay glides on tempo changes and its ring holds up to 3.2 seconds. Gate and pump precede the effects so echoes and reverb trail across closed steps.

## Voicings

The 46 Original and 208 Factory progressions have eight base chords and eight Lift pads. The 18 Mood sets have sixteen individual chords. Use the lower and upper rows of on-screen pads on either PADS or PLAY, or play chromatic notes 60–75 from DriftOS. Notes 36–51 also address the sixteen chords.

TRANSPOSE on DriftOS's HOME page moves what the pads play. Pad 01 stays Dawn 01 and sounds the chosen number of semitones higher or lower, in Chords and in Keys. A new chord, note or arp step takes the value. A chord that already sounds keeps its pitch. This needs a DriftOS version with the `org.sixteen.transpose/1` extension. An earlier one moves the note number instead, which picks another chord.

The six existing progression voicings and Mood's Original option keep the stored pitches.

**Trance 8** starts with the Open voicing or the Mood set's stored notes. It preserves those pitches and the bass pitch class while filling the gaps with octave doubles. Dawn 01 gives A2, E3, A3, C4, E4, C5, A5 and E6. Every note gets its own seven-saw stack and optional sub. Eight voices are shared across the entire instrument, including releases. A full new chord takes over all eight. In arp mode the same notes form the pool for the pattern.

## Design and sources

Mist draws on the Super Saw, modulation and effects controls in the [JP-8000 owner's manual](https://static.roland.com/assets/media/pdf/JP-8000_OM.pdf). The six asymmetric pitch offsets, nonlinear detune points and starting mix curves follow Adam Szabo's [How to Emulate the Super Saw](https://www.adamszabo.com/internet/adam_szabo_how_to_emulate_the_super_saw.pdf), sections 3.1–3.2. The engine interpolates the detune points and uses independently seeded phases, uncorrected saw ramps and a note-tracking high-pass. The stereo spread, sub oscillator, filters, gate, pump, arpeggiator and sound design are Mist's own choices. This is an independent interpretation. No hardware match is claimed.

The chord tables and search, shared effect processors, parts of the host interface and the test utilities come from [hdslave Reverie](https://github.com/hdslave/hdslave-Reverie-Synth), main a6a7d4a and SP-16 revision 8453318. The Barlow face, CLAP headers and screen API retain their own licences. See [the plug-in licence](LICENSE.txt) and the notices in `licenses/`.

## Build and status

The Mac wrapper expects the Colima Docker context `colima`, the cached `sp16-toolchain:gcc11-egl` image, uv and an offline copy of Pillow. Run `./build.sh` to compile the panel artwork and type, build the ARMv7 softfp plug-in and run the Cortex-A9 QEMU checks. Run `./build.sh test` for Linux ARM64 and `./build.sh sanitize` for the memory and undefined-behaviour checks. Run `tools/package.sh /path/to/sp16plugins` after the unit build. Output is in `build/`.

On Linux ARM64 with the same toolchain, run `python3 -B tools/type.py` with Pillow installed, then `make -j2 sp16 preview` and `make check test` in the project directory. The two test targets share capture paths, so run them sequentially. The optional instruction and cache benchmarks need the matching QEMU 7 plug-in header at `build/qemu-plugin.h`.

Both target checks capture the fourteen Blue Hour pages, their playing guides and the tone list at 780 × 285. The tests compare playback redraws to fresh page renders, including gate movement, arp position and held pads. To build the local gallery after the unit check, run the unit fixture with the `demos` argument in the toolchain, then run `python3 tools/listen.py`. Open `build/Mist-listen.html` to explore the captures, tap or drag to try the ripples and play the sixteen stereo takes offline. The preview uses the same wave data as the plug-in and respects reduced motion. The XY view previews gestures and mapped values. The browser sound bank plays recordings. Live modulation is in the plug-in.

The transpose test checks chords, single keys, strums and arp steps at several values, on the voices and on the samples. At zero the audio references stay the same.

The XY tests compare both audio channels after sweeps in each mode to independent parameter edits, including changes to cutoff, detune and shape before release. They check Hold, lane boundaries, temporary arp activation and both shape axes when the host event queue is full.

The Linux tests compare all 55,968 Trance 8 voicings to the build-time search. The ARM checks include every preset and a full-effects passage across 37, 64, 128 and 4,096 frame blocks. Blue Hour, Ion Trail and all four new presets also cover one-frame blocks. The oscillator tests cover all 15 ways to split a control tick for each sub waveform, independent starting phases, centre and octave tuning, the original gain curve at Mix 77, raw ramp wraps and mono fold-down.

### Audio reference

Keep the 0.1.0 sound when optimizing. The 0.4.0 plug-in is the comparison binary for note transitions and saved projects. The GCC 11 tests compare both channels as floating-point samples before WAV conversion. Each target has its own expected results. `tests/fingerprint-sp16.txt` holds sixteen ARM preset hashes and the full-stack stress hash. `tests/fingerprint-preview.txt` holds the sixteen ARM64 preview hashes. A mismatch on either target fails the build check. Keep these files unchanged during performance work.

## SP-16 performance

The panel shares its compiled artwork across instances. The main thread reuses the existing panel buffer during playback. The artwork in `assets/` includes the original generated pool, Mist lettering and gel. The build embeds those assets at panel resolution and precomputes the gel keys, the gate channels and the glass behind the pictures. An edit repaints only the pictures it changes. When the playhead moves, only the previous and current columns need repainting. DriftOS receives just the changed regions at the native size. A full redraw remains available after a resize or lost surface. The audio callback handles no artwork.

The touch effect runs on the UI thread. The most recent touch position replaces earlier samples between frames. Movement accumulates until it reaches three panel pixels to reject jitter. Up to six positions describe the curved wake, with intermediate points on fast strokes. Only the tip uses a complete precomputed wave with one-pixel refraction. The sides are drawn as thin antialiased lines. Each frame reads the clean panel and restores the previous footprint, including any live edits. The host clock controls the fade and skips missed phases under load. The wake allocates no memory while drawing and stops requesting frames when it settles.

### Oscillator pad in 0.7.0

ARMv7 processes four samples at a time during morphing, distributed stereo and FM. When a note or an automation event leaves fewer than four samples, the shorter path handles them one at a time. Padded samples advance only the base phase, which is rewound before processing the next event. The eight voices share stereo weights for each control tick. Editing the pad on SHAPE sets bits for the affected parameters, so the audio thread can skip untouched controls.

Run `sh tools/bench.sh <before.clap> <after.clap>` in the toolchain with two builds of 0.7.0 and one build of `build/unit`. The scenes `xyshape` and `xyfm` exercise the oscillator pad, `shapepage` edits saved controls, and `shapefm1` and `shapefm2` split playback with automation every one or two samples. The `xyfmhit` cache scene moves the oscillator pad with FM enabled and replaces two chords in the same callback. The instruction counter reports single-block costs and the busiest runs of two, four and eight adjacent callbacks. The script checks both channels against the first plug-in for every scene.

### ARMv7 audio work in 0.6.5

The Super Saw now uses two stages of NEON unzipping to turn four successive phase rows into one vector per oscillator. Each side still sums its three saws in the original order. The paired voice filters multiply the fading tail by a vector constant, saving a scalar transfer inside the sample loop. The two compiled routines together shrank by 48 bytes. The panel, effects buffers and audio reference files are unchanged.

These are guest instructions per 64-frame callback at 44.1 kHz in Cortex-A9 QEMU. Each sweep ran for 480 measured callbacks with eight voices, a chord arp, trance gate, modulation and effects. Both stereo channels matched in every benchmark. Average and peak counts fell in all 22 workloads tested, including automation splits at 1, 2, 3, 4, 7 and 15 frames.

| XY mode | 0.6.4 average | 0.6.5 average | 0.6.4 peak | 0.6.5 peak |
| --- | ---: | ---: | ---: | ---: |
| Both | 80,121.5 | 78,982.2 | 92,054 | 90,826 |
| Arp | 80,199.6 | 79,060.0 | 91,876 | 90,648 |
| Tone | 80,639.9 | 79,499.0 | 88,056 | 86,828 |

The dense hit replaces chords at samples 7 and 19 of callback 128. The XY hit also crosses an arp rate boundary and changes cutoff. The table uses the current `build/unit` for both binaries, with the same guest path and a fixed environment. The short and long layouts vary the size of the guest argument list. The benchmark checks stereo hashes across the supplied binaries.

| Hit and version | Instructions | L1 data misses, short / long | L1 instruction misses | Distinct data lines, short / long |
| --- | ---: | ---: | ---: | ---: |
| Dense 0.6.4 | 90,431 | 302 / 298 | 26 | 556 / 555 |
| Dense 0.6.5 | 89,111 | 302 / 299 | 22 | 552 / 552 |
| XY 0.6.4 | 98,811 | 359 / 361 | 42 | 603 / 602 |
| XY 0.6.5 | 97,491 | 357 / 359 | 43 | 600 / 600 |

Cache placement matters. The dense hit gained one data miss on the long layout. Across 16 stack placements, dense data misses averaged 304.69 in both builds and the maximum fell from 322 to 315. The capacity floor is zero in all cases because the live data fits within the model’s 1,024 lines.

In a separate per-callback trace of the Both sweep, mean data misses over the final 400 callbacks fell from 325.4 / 322.1 to 323.7 / 319.9. The 64 callbacks immediately after the chord change at block 128 peaked at 85,155 instructions, down from 86,383. The model does not measure physical SP-16 timing. Playback on the hardware still needs a listening test for crackles.

Run `sh tools/bench.sh <prior.clap> <new.clap>` in the toolchain. The ARMv7 SHA-256 hashes are `3170b84fcdae9396d91fefb38af38c144a62bebbdc8bb836f60b2d545a9a1652` for 0.6.4 and `4e49088b91166889e016909f9472983d9fe06fed2799ae6891510aad929875a4` for 0.6.5.

### Audio cache measurements in 0.6.4

The audio thread tracks ramps with one bit per parameter. Only moving controls run the original per-tick smoothing calculation. The Super Saw coefficients refresh on the first tick and while a shape control is moving. Parameter edits share one copy of the latch and arp code. On ARMv7 the delay and reverb buffers start on 32-byte lines with two lines of extra room per ring to reduce conflicts between synchronized writes. The 15 rings need 696 additional bytes of requested storage per instance. Tap positions, lengths and sample order stay fixed.

Cortex-A9 QEMU measured 64-frame audio callbacks at 44.1 kHz. The panel was open. The playing tests used eight voices, the Chord arp, trance gate, modulation, phaser, chorus, delay and shimmer reverb. The XY hit crosses a tempo boundary and moves cutoff on the same callback as chord replacements at samples 7 and 19. The dense comparison keeps XY idle. Both tests warm the model on callbacks 48–127 and report callback 128.

| Test and version | Guest instructions | L1 data misses, short / long | L1 instruction misses | Distinct data lines, short / long |
| --- | ---: | ---: | ---: | ---: |
| Dense 0.6.3 | 90,901 | 310 / 309 | 94 | 561 / 561 |
| Dense 0.6.4 | 90,431 | 302 / 298 | 29 | 555 / 555 |
| XY hit 0.6.3 | 101,537 | 378 / 378 | 77 | 652 / 652 |
| XY hit 0.6.4 | 98,811 | 360 / 359 | 41 | 602 / 602 |

The capacity floor is zero for these cases because the model holds 1,024 data lines. Compulsory reads and cache set conflicts still cost fills. Counts vary with placement. Run `SCENES="cache xyhit" sh tools/bench.sh <prior.clap> <new.clap>` in the toolchain with a single build of `build/unit` for both. The normal benchmark also covers `xy`, `xyarp` and `xytone`.

The following sweeps move the touch point every 23 callbacks. Each row covers 480 callbacks after warm-up. The audio hashes matched across versions. In a separate trace using the same host for both builds, the 64 callbacks after the pad change at block 128 in the Both sweep peaked at 89,123 guest instructions in 0.6.3 and 86,383 in 0.6.4.

| Mode | 0.6.3 average | 0.6.4 average | 0.6.3 peak | 0.6.4 peak |
| --- | ---: | ---: | ---: | ---: |
| Both | 82,868 | 80,122 | 94,786 | 92,054 |
| Arp | 80,682 | 80,200 | 92,344 | 91,876 |
| Tone | 82,899 | 80,640 | 90,314 | 88,056 |

The ARMv7 binaries have SHA-256 `cac7e65068606ec1b871e316f10cd731f6a1b4cf012e1ab112740ee4849833d7` for 0.6.3 and `3170b84fcdae9396d91fefb38af38c144a62bebbdc8bb836f60b2d545a9a1652` for 0.6.4. These software measurements leave physical SP-16 timing and audible crackling unverified.

### Display cost of the taller panel

The controls now fill 193 rows instead of 118 and the dials are pictures. Median redraw times, timed natively on an M4 Max against 0.6.6:

| Display activity | 0.6.6 | Now | Pixels now |
| --- | ---: | ---: | ---: |
| Gate step | 3.1 µs | 5–8 µs | 16,193 |
| Held chord change | 9.1 µs | 15 µs | 16,724 |
| Arp step | 0.2 µs | 7 µs | 18,963 |
| Page change | 45 µs | 101 µs | 156,650 |
| Volume or pan edit | 9 µs | 8–9 µs | 24,310 |
| Release edit | 10 µs | 14 µs | 24,310 |
| Detune edit | 9 µs | 26 µs | 48,620 |
| Cutoff edit | 9 µs | 49 µs | 72,930 |
| Resonance edit, the slowest | 9 µs | 58 µs | 72,930 |

Envelope, arp and key edits repaint only what moves: a stretch of the envelope, the notes or the two keys that trade their light. All of it runs on the UI thread, and only when something on the page changes. The tables below predate this layout. Neither they nor these times were measured on an SP-16.

### Gesture cost in 0.6.3

The render test counts Cortex-A9 QEMU guest instructions over 32 frames at 780 × 285 with a retained display buffer and a 33 ms clock step. Each XY sweep includes the wake, cursor and changing readouts. Touches between frames share a single target. The audio thread reads both axes together at the next process call.

| Display activity | Mean per render | Peak |
| --- | ---: | ---: |
| Gate moving | 41,737 | 50,272 |
| Two taps on the glass | 52,711 | 91,060 |
| Continuous drag on the glass | 50,836 | 60,005 |
| Continuous drag with gate moving | 92,277 | 105,055 |
| Both sweep | 113,529 | 149,169 |
| Arp sweep | 114,338 | 149,830 |
| Tone sweep | 135,735 | 146,668 |

The previous tap effect averaged 55,241 instructions with a stationary gate. A continuous drag in 0.6.3 costs less per frame than those two taps in 0.6.2. The XY screen repaints the changing numbers and moving marker in addition to the water.

With XY idle, all five 480-block audio runs matched 0.6.2 in stereo. The dense block went from 90,918 to 90,901 guest instructions. The short-stack cache model counted 308 then 329 L1 data misses and 30 then 97 instruction misses. A separate live XY sweep with eight voices, arp, gate and effects averaged 82,868 instructions per audio callback and peaked at 94,786. These emulated counts leave physical CPU use, touch latency and audio dropouts unverified.

### Display cost in earlier builds

Mean guest instructions per frame in Cortex-A9 QEMU, measured across 32 render calls per case at 780 × 285 with a retained surface. The gate steps advance by 4,794 audio frames per call. The ripple test taps the open water twice over the 32 calls, advancing the display clock by 33 ms each time.

| Display activity | 0.6.1 | 0.6.2 |
| --- | ---: | ---: |
| Gate moving | 223,207 | 41,699 |
| Gate moving with two touch ripples | — | 96,602 |
| Page changes | 2,202,334 | 1,105,050 |
| Held chord changes | 1,760,609 | 248,097 |
| Detune edits | 1,994,709 | 181,376 |
| Arp indicator moving | 171,170 | 3,500 |

The ARMv7 SHA-256 was `84fea40419756250bd0b314f15b1b74ab0e8372545d9ed63949613e94d707e5e` for 0.6.1 and `6b918442eb07d4216fa09681abed11652913918fc8f19218bece6681f3e8d4de` for 0.6.2. Both builds used 90,918 guest instructions on the dense audio block and peaked at 94,440 for two note replacements. The model counted 558 and 560 distinct data lines respectively. L1 data misses went from 306 to 313 on the short stack and 306 to 309 on the long stack. Instruction misses fell from 41 to 30 in both layouts. These are separate measurements of the audio callback and screen renderer. They do not measure the host display upload or predict hardware timing.

### Audio engine

The following measurements document the 0.4.1 audio optimization retained in 0.6.5.

The ARMv7 plug-in renders four samples of each oscillator at a time. If a note or control change cuts a group short, it discards the unused samples and restores the exact phase before the event. Adjacent low-pass voices share a NEON filter loop while retaining their separate histories and original mixing order. The engine shares envelope calculations for full control ticks and handles partial ticks separately. It also skips empty slots beyond the last held note and computes the shimmer head step once per span. All eight voices, the filters, the effect chain and the host sample rate stay in place.

These figures count ARM guest instructions around CLAP process calls under Cortex-A9 QEMU. Each row covers 480 callbacks of 64 frames at 44.1 kHz. The full stack uses eight Trance 8 voices, 56 saws plus subs, a swinging 1/32 Chord arp, two LFOs, 24 dB/octave low-pass, amp and filter gate, pump, phaser, chorus, feedback delay and shimmer reverb. The panel is open. The pad row disables the arp. The reset row starts after playing audio and resetting the plug-in. The other rows follow 160,000 frames of warm-up and 48 unmeasured blocks.

| Passage | 0.4.0 average | 0.4.0 peak | 0.4.1 average | 0.4.1 peak |
| --- | ---: | ---: | ---: | ---: |
| Full stack | 110,237 | 116,607 | 80,785 | 87,667 |
| Two replacements 12 frames apart | 110,321 | 123,155 | 80,872 | 94,440 |
| Replace every block at offsets 1–15 | 116,868 | 123,670 | 87,978 | 95,347 |
| Held pads with effects | 109,646 | 116,291 | 80,331 | 87,415 |
| Reset with effects | 112,672 | 167,994 | 83,220 | 139,294 |

The full stack used 26.7% fewer guest instructions on average than 0.4.0 and 53.0% fewer than the original 0.1.0 build. Stereo hashes matched across all five passages. In block 128 of the dense cache test, guest instructions fell from 119,633 to 90,918. Both stack layouts touched 559 distinct data lines, down from 584. Modeled L1 data misses fell from 317 to 310 on the short stack and from 315 to 302 on the long stack. Instruction misses increased from 68 to 74 on both. These figures use the same 0.4.1 test host for both plug-ins. Code and memory placement can affect the cache model.

The ARM SHA-256 hashes are `a008bac97896b7e7eaa2940d0b975ea44521a9ebb8d529da9f3e8390f2f11d9a` for 0.4.0 and `eebef0d04553678e8372d1a272d31c3d6e22f248a3f89233940db31dbc8eb25f` for 0.4.1. Run `sh tools/bench.sh <new.clap> <old.clap>` inside the toolchain after building `build/unit` and placing the matching QEMU 7 plug-in header at `build/qemu-plugin.h`.

A 64-frame block lasts about 1.45 ms at this rate. The physical SP-16 shares that time with other tracks and the host. Emulation does not measure that deadline. Real-time headroom and audible crackling on the unit remain unverified.
