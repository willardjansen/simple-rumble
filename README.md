# Simple Rumble

A techno kick with a rumble, in one instrument. Play a note and you get a synthesized
kick plus the rumble built from it: the kick runs into up to three chains of reverb and
distortion, darkened by a steep low-pass, then shaped by a tempo-synced envelope that
ducks the rumble under every kick and swells it back up before the next one.

Already have a kick you like? Switch **Source** to **Kick In** and send it to the
plugin's side-chain input. The rumble is then built from your kick, and your kick passes
through as the Punch.

VST3 and CLAP, Windows and macOS. Free, AGPLv3.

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

## User guide

### Quick start

1. **Load it as an instrument.** Cubase: add an instrument track with Simple Rumble.
   Live: drop it on a MIDI track.
2. **Program a kick on every beat** (four on the floor), any note. Notes are one-shots,
   so their length doesn't matter.
3. **Press play.** The scope shows the last hit: the kick in blue, the rumble in red, and
   the rumble envelope as the amber line.
4. **Pick a preset** from the menu at the top left, then shape it from there.

The rumble follows your project tempo. The status at the top right shows the tempo
Simple Rumble is using. If it says **(no host tempo)**, it is running at 128 BPM.

### The idea in one paragraph

A techno rumble is the kick sent into a reverb, distorted, then filtered so only the low
end is left. On its own that turns into mud, because the reverb keeps going over the
next kick. So the rumble is also **ducked**: it drops out on every kick and swells back
up before the next one. Simple Rumble does all of that in one place. The kick feeds up
to three rumble chains, the envelope does the ducking, and the processing and ceiling
glue the two together.

### Kick

The kick is a sine wave that starts high and drops to its pitch. That drop is what makes
it a kick rather than a tone.

| Control | What it does | Try |
|---|---|---|
| **Tune** | The pitch the kick settles on, 30 to 120 Hz, with the nearest note. MIDI notes don't change it unless Key Track is on. | 45 to 55 Hz for techno. Tune it to the track's key. |
| **Sweep** | How far above Tune the kick starts, in semitones. | 30 to 48. More is a harder, snappier hit. |
| **Sweep Time** | How fast the pitch drops. | Short (15 to 30 ms) is punchy. Long (80 ms and up) turns into a "zap". |
| **Click** | A short tick of attack on top of the kick. | 30 to 60% to cut through a busy mix. |
| **Hold** | How long the kick stays at full level before it fades. | 40 to 100 ms. Longer is a fatter, boomier kick. |
| **Decay** | How long the fade takes. | 250 to 450 ms for a tight kick. Longer gets into 909-style boom. |
| **Drive** | Saturation on the kick. It also feeds the rumble. | 6 to 14 dB for weight. Above that it gets aggressive. |
| **Velocity** | How much note velocity changes the level. 0% ignores it. | Raise it to accent kicks from MIDI. |
| **Key Track** | Notes transpose the kick. C1 plays at Tune, G1 a fifth higher, C0 an octave lower. | Play basslines with the kick. |

With Source on **Kick In**, the kick controls are greyed out: your own kick is used.

### Rumble 1, 2 and 3

Each chain takes the kick and turns it into rumble: **echo → reverb → drive → low-pass**.
Chain 1 is on by default. Switch the others on with their **On** box for a thicker,
more complex rumble. Each one starts from different settings, so switching one on
always adds something new.

| Control | What it does | Try |
|---|---|---|
| **Space** | Reverb size and decay. The rumble *is* this reverb. | 40 to 60% for a room, 80% and up for a big, washed rumble. |
| **Echo** | A 1/16 echo at the project tempo, before the reverb. 0% is off. | 30 to 60% for a rolling, rhythmic rumble that pulses between kicks. |
| **Drive** | Distortion on the reverb: the growl. | 12 to 24 dB. Above 30 dB it gets industrial. |
| **Tone** | A steep low-pass after the drive. | 100 to 200 Hz. Lower is deeper and darker; higher lets the distortion through. |
| **Level** | This chain's share of the rumble. All the way down is Off. | Keep one chain loud and the others lower. |

### Rumble envelope

The envelope sets how loud the rumble is over time after each kick. It restarts on every
kick and is drawn in amber over the scope, so you can see exactly what it does. Delay,
Rise and Release are percentages of **Length**.

| Control | What it does |
|---|---|
| **Length** | How long one envelope lasts, at the project tempo: 1/16, 1/8, 1/4, 1/2 or 1 bar. **Set it to the gap between your kicks**: 1/4 for four on the floor, 1/2 for half-time. |
| **Delay** | How long the rumble stays silent after the kick. |
| **Rise** | How long it then takes to reach full level. |
| **Curve** | The shape of the rise. Fast swells straight away, Linear is even, Slow holds back and then blooms just before the next kick. |
| **Release** | A fade at the very end, just before the next kick. |
| **Depth** | How much the envelope shapes the rumble. 100% is full ducking; 0% leaves the rumble at full level all the time. |

Three shapes to start from:

- **Classic duck**: Delay 5%, Rise 55%, Curve Fast 50, Release 5%. The rumble comes back
  quickly and fills the gap. This is the default.
- **Offbeat pump**: Delay 25%, Rise 45%, Curve Fast 80, Release 12%. The rumble hits on
  the offbeat, like a bassline.
- **Slow bloom**: Delay 0%, Rise 90%, Curve Slow 40. The rumble swells all the way up to
  the next kick.

If Length is longer than the gap between kicks, each kick restarts the envelope before it
has finished, and you only hear its first part.

### Blend

**Punch** is the level of the kick, **Rumble** the level of the rumble after the
envelope. All the way down is Off: mute the kick to hear the rumble on its own, or the
other way round.

### Processing

These work on the kick and rumble together.

| Control | What it does |
|---|---|
| **Drive** | Saturation on everything. Glues kick and rumble into one sound. |
| **Tone** | Tilts the whole sound brighter (+) or darker (-) around 300 Hz. |
| **Width** | Stereo width. The reverb is the stereo part, so this mainly widens the rumble. 0% is mono. |
| **Mono** | Everything below this frequency is made mono, so the low end stays solid on a club system. 120 Hz is a safe default. All the way down is Off. |
| **Low-Pass** | A final low-pass over everything. All the way up is Off. |

### Ceiling

A soft clipper at the end, so the kick can be loud without going over.

| Control | What it does |
|---|---|
| **Gain** | Level into the clipper. Raise it to make the kick louder and denser. |
| **Ceiling** | The output never goes above this. -0.3 dB by default. |
| **Softness** | How gently peaks are rounded off. 0% is a hard clip, which sounds edgier. |
| **Clip** | Switches the clipper off, if you'd rather limit later in the chain. |

The **GR** meter shows how much the clipper takes off. A few dB on a techno kick is
normal. If it is deep red all the time, lower Gain.

### Using your own kick (Kick In)

Set **Source** to **Kick In** and send your kick to Simple Rumble's side-chain input.
The rumble is then built from your kick, and your kick passes through as the Punch.
Simple Rumble finds the hits in the audio itself, so no MIDI is needed. Notes on the
Simple Rumble track still restart the envelope if you send them. The status at the top
right says when no side-chain is connected.

- **Cubase:** open Simple Rumble on its instrument track and click the side-chain
  button at the top of the plugin window. On your kick track, add a send and pick
  Simple Rumble's side-chain input as the destination.
- **Ableton Live 12:** on the Simple Rumble device, open the side-chain section (the
  small triangle in its title bar) and choose your kick track under Audio From.
- **Bitwig:** use the CLAP and pick the kick track as the side-chain source.

Simple Rumble already plays your kick as the Punch, so mute the original kick track's
output. Or keep the original kick where it is and set Punch to Off.

### Kick output

A second output, **Kick**, carries the kick alone at its level in the mix, without the
rumble, Processing or Ceiling. Use it as the side-chain source for Simple Align or a
ducker, so the rumble doesn't confuse them. It is off until the host switches it on
(Bitwig always offers it). Leave it out of the mix: the main output already has the kick.

In **Bitwig** (tested):

1. Click the double-arrow icon at the top of the Simple Rumble device and choose **Add
   Missing Chains**.
2. Turn the **Kick (3/4)** chain's volume all the way down, so you don't hear the kick
   twice. Leave **Output (1/2)** alone.
3. In the other plugin's side-chain menu, choose **Simple Rumble > Simple Rumble Chains >
   Kick (3/4)**, the **PRE** version: it is taken before the volume you turned down.

### Drag loop to track

The **DRAG LOOP TO TRACK** box at the top renders your sound to audio. **Click, hold and
drag it** onto an audio track; a plain click only shows a hint. You get one bar of four
kicks with their rumble as a 24-bit WAV at the project tempo, named after the preset and
tempo.

It is rendered after a bar of run-in, so the rumble from the previous bar is already
under the first kick. Loop the event and there is no gap or click at the loop point. It
always uses the synth kick (note C1, full velocity), even in Kick In mode.

Use it once you have found the sound and want to commit it: to chop it, side-chain other
parts to it, or free the plugin.

### Presets

| Preset | Character |
|---|---|
| Init | The default: a clean kick with one room rumble. |
| Warm Room | A smaller, softer room, gently driven. |
| Hard Techno | A snappy, driven kick with two chains of gritty rumble. |
| Deep Rolling | A lower, longer kick with a big rolling rumble and echo. |
| Dub Chamber | An echo-heavy, wide rumble that rises late. |
| Industrial | A distorted kick and a heavily distorted rumble, filtered at the top. |
| Offbeat Pump | A rumble that pumps on the offbeat. |
| Slow Bloom | A rumble that swells all the way up to the next kick. |
| Wide Tail | A wide stereo rumble with a mono low end. |
| Kick In Rumble | Ready for your own kick on the side-chain. |

### Troubleshooting

- **No sound:** with Source on Synth you need MIDI notes. With Kick In you need a
  side-chain connected; the status says so if there isn't one.
- **The rumble is out of time:** check that the status shows your project tempo, not
  "(no host tempo)", and that Length matches the gap between your kicks.
- **Muddy low end:** lower the chains' Tone, raise the envelope's Delay, or lower Space.
  Keep Mono on.
- **The kick is buried:** lower Rumble, or raise the envelope's Delay so the kick has
  room.
- **Kick In misses hits or finds too many:** it needs a clear jump in level, and hits
  closer than 80 ms count as one. Send a dry kick rather than a full drum bus.

## Tested

Tested in Cubase on macOS, and in Cubase, Bitwig and Ableton Live on Windows. Kick In
(side-chain) and dragging the loop onto a track are not confirmed yet. The headless harness (`RumbleTest`)
covers the kick's pitch and decay, the envelope, chains, ceiling, Kick In detection and
pass-through, block-size independence, presets, the drag render and state.

## Build

```powershell
.\build.ps1      # configure if needed, build, run RumbleTest, install VST3 + CLAP
```

See `CLAUDE.md` for the conventions and invariants.

## Licence

AGPLv3, see `LICENSE`. Built with JUCE (AGPLv3) and clap-juce-extensions (MIT).
