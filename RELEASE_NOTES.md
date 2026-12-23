## Simple Rumble 0.2.0

- **Kick output.** A second output carries the kick alone, without the rumble, Processing or
  Ceiling. Use it as the side-chain source for a ducker or a phase aligner, so the rumble
  doesn't confuse them. It is off until you switch it on in your DAW, and the main output
  sounds the same as before. The README has the steps for Bitwig.
- **Tune shows its note** next to the frequency, so you can match the kick to your bass.

The Kick output has been used in Bitwig on Windows. In Cubase, Ableton Live and on macOS it
should work but is untested.

## Simple Rumble 0.1.1

The first macOS build. The plugin itself is unchanged from 0.1.0, so on Windows there is no
need to update.

- **macOS download**, VST3 and CLAP, universal (Apple Silicon and Intel), for macOS 11 or later.
  It is not notarised, so you need to clear the quarantine flag once: see `INSTALL.md`.

## Simple Rumble 0.1.0

The first release: a free instrument that makes a techno kick with a rumble, or builds a
rumble from a kick you already have.

- **Kick.** Play a note and get a synthesized kick: pitch sweep, hold and decay, a click
  for attack, drive and velocity. Key Track lets notes tune it.
- **Rumble.** Up to three chains run the kick through a 1/16 echo, reverb, distortion and a
  steep low-pass, for anything from a warm room to a dirty, rolling industrial rumble.
- **Rumble envelope.** Synced to your tempo and restarted on every kick: it ducks the
  rumble under the kick and swells it back before the next one. Delay, Rise, Curve,
  Release and Depth, drawn over a scope of the last hit.
- **Kick In.** Send your own kick to the side-chain input and the rumble is built from it.
- **Processing and ceiling.** Drive, tone, width, mono below a frequency, low-pass, and a
  soft clipper with a gain-reduction meter.
- **Drag loop to track.** Drag one bar of kick + rumble at the project tempo onto an audio
  track as a WAV that loops seamlessly.
- **10 presets**, from Warm Room to Hard Techno and Industrial.

**Windows and macOS** (universal), VST3 and CLAP.
**Tested in Cubase on macOS, and in Cubase, Bitwig and Ableton Live on Windows.**
Kick In (side-chain) should work but has not been confirmed in a DAW. See `INSTALL.md` in the
download for setup and side-chain routing.
