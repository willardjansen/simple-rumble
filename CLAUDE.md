# Working in this repo

A JUCE 9 VST3/CLAP instrument: a techno kick synth plus a rumble generator, which can
also build the rumble from a kick on its side-chain input. Read `README.md` for the model
and `TODO.md` for what is next.

## Build and test

```powershell
.\build.ps1          # configure if needed, build Release, run tests, install
```

CMake is **not on PATH**. Use `C:\Program Files\CMake\bin\cmake.exe` if invoking it
directly. Generator `Visual Studio 17 2022 -A x64`. `JUCE/` is a junction to
`../transient-plugin/JUCE` (gitignored; CI fetches the pinned tag).

**Run `RumbleTest.exe` after every change to the engine or processor.**
`RumbleTest.exe --snapshot out.png [preset]` renders the editor after three hits, for
layout checks. `RumbleTest.exe --levels` prints punch/rumble peak and RMS per preset:
use it when touching gain staging or presets.

Installing fails while a host has the plugin open. Ask for the host to be closed rather
than retrying.

Releases follow the other Simple plugins: bump `project(... VERSION ...)`, write
`RELEASE_NOTES.md` (the workflow reads it), tag `v*` and push the tag.

## Conventions

- JUCE house style: `juce::` qualified, no `using namespace`, Allman braces, space before
  the argument paren, 4 spaces.
- Keep `juce_recommended_warning_flags` clean.
- Audio-thread code allocates nothing, and builds no `juce::String`: parameters are read
  through the cached `Params` pointers. Only `prepare` allocates.
- Colours live in `Palette` functions, never namespace-scope objects copied from another
  file (that broke Simple Transient's editor in the DLL only).
- Tests set every setting they depend on explicitly. Processor tests call
  `setRateAndBufferSizeDetails` before `prepareToPlay`, as hosts do.

## Invariants: do not "simplify" these away

- **Everything is per sample** except filter coefficients and the reverb parameters,
  which are per block from per-block settings. Notes, onsets, the envelope, level
  smoothing: per sample. `testBlockSizeIndependence` pins it (ragged blocks == 1024).
- **Blocks larger than prepared are split** inside the engine, not overrun.
- **Kick In shares memory with the output.** The engine reads each stretch of input
  before it writes that stretch of output. Keep it that way.
- **Kick In is a side-chain (VST3 kAux)** through `getPluginHasMainInput() == false`, so
  Cubase offers it on an instrument track. Don't make it a main input.
- **Key Track is relative:** C1 (36) plays Tune. Real MIDI pitch put kicks an octave up.
- **A note during the detector's hold-off is the same hit** in Kick In mode.
- **Neutral processing is exact:** with Kick In, no rumble, Mono Off and Clip off, the
  input comes out untouched (`testInputPassesThrough`). Drive fades in over 3 dB; tilt is
  a complementary split.
- **Chain output is trimmed 9 dB** (`chainTrim`) so a default rumble sits under the kick.
  Presets are balanced against it; re-run `--levels` if you change it.
- The scope publishes with a try-lock and never blocks the audio thread.
- Choice lists (Source, Length) are stored by index: append only. Parameter IDs are stored
  in projects: never rename them. Never change the `CLAP_ID` or `PLUGIN_CODE`.
