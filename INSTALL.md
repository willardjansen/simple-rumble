# Simple Rumble: installing and routing

A techno kick with a rumble, or a rumble for your own kick.

---

## Install

### Windows

Unzip and put `Simple Rumble.vst3` in:

```
C:\Program Files\Common Files\VST3\
```

For **Bitwig** (and Reaper, Studio One and other CLAP hosts), you can use
`Simple Rumble.clap` instead. Put it in:

```
C:\Program Files\Common Files\CLAP\
```

Then rescan plugins in your DAW.

### macOS

The build is universal (Apple Silicon and Intel) and needs macOS 11 or later. It has
been tested in Cubase on macOS. Unzip and put `Simple Rumble.vst3` in:

```
/Library/Audio/Plug-Ins/VST3/
```

For CLAP hosts, put `Simple Rumble.clap` in:

```
/Library/Audio/Plug-Ins/CLAP/
```

To install for your user only, use the same folders under `~/Library/Audio/Plug-Ins/`.

The build is not signed with a Developer ID or notarised, so macOS blocks a downloaded
copy and your DAW may report it as broken. Clear the quarantine flag once, in Terminal:

```
xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Simple Rumble.vst3"
xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/CLAP/Simple Rumble.clap"
```

Then rescan plugins in your DAW.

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

## Side-chaining from the kick only

The second output, **Kick**, has no rumble in it. In **Bitwig**: add it with the
double-arrow icon > *Add Missing Chains*, turn that chain's volume down, and pick
*Simple Rumble Chains > Kick (3/4) (PRE)* as the side-chain source.

Tested in Cubase on macOS, and in Cubase, Bitwig and Ableton Live on Windows. Kick In has
not been confirmed in a DAW yet. The Kick output has been used in Bitwig on
Windows only.
