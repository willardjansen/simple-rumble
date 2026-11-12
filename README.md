# Simple Rumble

A techno kick with a rumble, in one instrument. Play a note and you get a synthesized
kick plus the rumble built from it: the kick runs into up to three chains of reverb and
distortion, darkened by a steep low-pass, then shaped by a tempo-synced envelope that
ducks the rumble under every kick and swells it back up before the next one.

Already have a kick you like? Switch **Source** to **Kick In** and send it to the
plugin's side-chain input. The rumble is then built from your kick, and your kick passes
through as the Punch.

VST3 and CLAP, Windows. Free, AGPLv3.

## How it sounds the way it does

```
MIDI note ─► KICK (sine, pitch sweep, hold/decay, click, drive) ─┐
   or Kick In side-chain audio (hits found in it) ───────────────┤
                                                                 ├─► Punch level ──────────┐
                                                                 └─► RUMBLE 1..3           │
         echo (1/16) ► reverb (Space) ► drive ► 24 dB low-pass (Tone) ► level            │
                     summed ► RUMBLE ENVELOPE (restarts on every hit) ► Rumble level ─────┤
                                                                                          ▼
                              PROCESSING: drive ► tilt ► width / mono below ► low-pass
                                                                                          ▼
                                                   CEILING: gain ► soft clipper ► out
```

| Section | Controls |
|---|---|
| Kick | Tune, Sweep (start pitch above Tune), Sweep Time, Click, Hold, Decay, Drive, Velocity, Key Track (C1 plays Tune, other notes transpose) |
| Rumble 1–3 | On, Space (reverb size), Echo (1/16 at host tempo, before the reverb), Drive, Tone (low-pass), Level |
| Rumble Envelope | Length (1/16 … 1 bar at host tempo), Delay, Rise, Curve, Release, Depth. Drawn over the scope. |
| Blend | Punch and Rumble levels |
| Processing | Drive, Tone (tilt at 300 Hz), Width, Mono (side removed below it), Low-Pass |
| Ceiling | Gain, Ceiling, Softness, Clip, gain-reduction meter |

The scope shows the last hit, one envelope length wide: Punch in blue, Rumble in red,
the envelope in amber.

**Drag loop to track** (click, hold and drag it onto an audio track; a plain click only
shows a hint) renders one bar of four kicks with their rumble at the current
tempo, after a bar of run-in so the tail of the previous bar is already under the first
kick. The WAV loops seamlessly. It always uses the synth kick.

## Using it

### Cubase

- **Synth:** add Simple Rumble as an instrument track and draw notes, one per beat.
  Length 1/4 fills the gap between kicks.
- **Kick In:** on the Simple Rumble instrument track, open the plugin's side-chain
  button and route your kick track to it (or use a send to the side-chain input). Set
  Source to Kick In. MIDI notes on the instrument track still restart the envelope
  if you want that, but are not needed.

### Ableton Live 12

- **Synth:** drop Simple Rumble on a MIDI track and program the kicks.
- **Kick In:** on the Simple Rumble track, open the device's side-chain section (the
  triangle in the title bar) and pick your kick track as the audio source. Set Source to
  Kick In.

### Bitwig

The CLAP has the same side-chain input. Untested.

## Tested

Cubase 15: the synth kick and rumble, tested. Kick In (side-chain) and dragging the
loop into Cubase: not yet. Live 12 and Bitwig: not yet. The headless harness (`RumbleTest`)
covers the kick's pitch and decay, the envelope, chains, ceiling, Kick In detection and
pass-through, block-size independence, presets, the drag render and state.

## Build

```powershell
.\build.ps1      # configure if needed, build, run RumbleTest, install VST3 + CLAP
```

See `CLAUDE.md` for the conventions and invariants.

## Licence

AGPLv3, see `LICENSE`. Built with JUCE (AGPLv3) and clap-juce-extensions (MIT).
