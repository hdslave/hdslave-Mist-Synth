# Mist

Standalone SP-16 instrument for DriftOS. Keep the CLAP ID com.hdslave.riptide, state tag RIPT, parameter IDs, ranges, choice order and preset keys stable once released. The file is `Mist.clap` since 0.6.6 and stays that way. It replaced `Riptide.clap`, which the README and the package's INSTALL.txt tell players to delete. Preserve the eight-voice cap. Presets preserve the chord and playing controls. Stored Reverie tables in mac-clap/src are inputs to this build.

Use the Colima default profile on the external drive with the colima Docker context scoped to the job. See README.md for the unit, preview and sanitizer targets. Run the ARM checker from sp16plugins against the compiled unit plug-in and verify the ZIP before distributing. Record hardware results separately from software tests. Do not publish, push or write to a stick without the owner's request.

Keep the audio callback bounded, allocation-free and independent of block splits. The file tests/fingerprint-sp16.txt holds ARM reference outputs. Update it only for an intentional change to sound. Preserve licence texts. Use the user's no-reply Git identity and Conventional Commits if asked to commit.
