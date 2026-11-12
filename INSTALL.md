# Simple Rumble: installing and routing

A techno kick with a rumble, or a rumble for your own kick.

---

## Install (Windows)

Unzip and put `Simple Rumble.vst3` in:

```
C:\Program Files\Common Files\VST3\
```

For **Bitwig** (and Reaper, Studio One and other CLAP hosts), you can use
`Simple Rumble.clap` instead. Put it in:

```
C:\Program Files\Common Files\CLAP\
```

Then rescan plugins in your DAW. A macOS build is not available yet.

---

## Basic use

Simple Rumble is an **instrument**. Put it on an instrument track (Cubase) or a MIDI
track (Live), program a kick on every beat and pick a preset. The envelope Length of
1/4 fills the gap between kicks at the host tempo.

**Drag loop to track**: click, hold and drag it onto an audio track. It drops one
loopable bar of kick + rumble at the current tempo. A plain click only shows a hint.

## Using your own kick (Kick In)

Set **Source** to **Kick In** and route your kick to the plugin's side-chain input.
The rumble is built from your kick and the kick passes through as the Punch. The
plugin window says when nothing is connected.

- **Cubase** (untested): click the side-chain button at the top of the plugin window
  to activate it, then add a side-chain send on your kick track pointing at Simple
  Rumble.
- **Ableton Live 12** (untested): open the device's side-chain section and choose the
  kick track as the audio source.
- **Bitwig** (untested): use the CLAP; pick the kick track as the side-chain source.

Tested so far: Cubase 15 with the synth kick. Kick In, Live and Bitwig are untested.
