/*
    Simple Rumble -- a techno kick with a rumble, or a rumble for your own kick.
    Copyright (C) 2026 Willard Jansen

    This program is free software: you can redistribute it and/or modify it under the
    terms of the GNU Affero General Public License as published by the Free Software
    Foundation, either version 3 of the License, or (at your option) any later version.

    This program is distributed in the hope that it will be useful, but WITHOUT ANY
    WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
    PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.

    You should have received a copy of the GNU Affero General Public License along with
    this program. If not, see <https://www.gnu.org/licenses/>.
*/

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <vector>

//==============================================================================
/** Small, allocation-free building blocks. */
namespace RumbleDsp
{
    /** Topology-preserving state-variable low-pass (Zavalishin), one channel. */
    struct LowPass
    {
        void setCutoff (double sampleRate, float hz, float q = 0.7071f) noexcept;
        void reset() noexcept                   { s1 = s2 = 0.0f; }
        float process (float x) noexcept;
        float processHighPass (float x) noexcept;   // same filter, high-pass output

        float g = 0.0f, k = 1.4142f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
        float s1 = 0.0f, s2 = 0.0f;
    };

    /** One-pole low-pass, used for splits (tilt, mono-below). */
    struct OnePole
    {
        void setCutoff (double sampleRate, float hz) noexcept;
        void reset() noexcept                   { z = 0.0f; }
        float process (float x) noexcept        { z += a * (x - z); return z; }

        float a = 0.0f, z = 0.0f;
    };

    /** Saturation that is exactly transparent at 0 dB and fades in over the first 3 dB.
        Peaks of 1 stay at 1; everything under them is pushed up. */
    float drive (float x, float driveDb, float gain) noexcept;
}

//==============================================================================
/** The whole instrument, sample-accurate and independent of the host's block size.

    Signal flow:

        MIDI note ──► kick synth (sine with pitch sweep, hold/decay, click, drive) ──┐
        or Kick In audio (onsets found in it) ────────────────────────────────────────┤
                                                                                     │
        kick ──► Punch level ──────────────────────────────────────────┐             │
        kick ──► chain 1..3: echo ► reverb ► drive ► 24 dB low-pass ► level         │
                  └─ summed ► rumble envelope (restarts on every hit) ► Rumble level │
                                                                       ▼
                       Processing: drive ► tilt ► width / mono-below ► low-pass
                                                                       ▼
                                          Ceiling: gain ► soft clipper ► out
*/
class RumbleEngine
{
public:
    enum Source { sourceSynth = 0, sourceInput };
    static constexpr int numChains = 3;

    /** Envelope lengths, in quarter notes. Index stored in projects: append only. */
    static constexpr int numLengths = 5;
    static double lengthInBeats (int index) noexcept;

    struct Chain
    {
        bool on = false;
        float space = 0.5f;      // 0..1, reverb size and decay
        float echo = 0.0f;       // 0..1, tempo-synced 1/16 echo feedback before the reverb
        float driveDb = 12.0f;   // 0..36
        float toneHz = 160.0f;   // low-pass after the drive
        float levelDb = 0.0f;    // -48 == off
    };

    struct Settings
    {
        int source = sourceSynth;

        // Kick
        float tuneHz = 48.0f;
        bool keyTrack = false;     // C1 (note 36) plays tuneHz; other notes transpose from it
        float sweepSt = 36.0f;     // start pitch, semitones above
        float sweepMs = 40.0f;     // time constant of the pitch drop
        float holdMs = 60.0f;      // full level before the decay starts
        float decayMs = 350.0f;    // to -60 dB
        float click = 0.3f;        // 0..1
        float kickDriveDb = 6.0f;  // 0..24
        float velocity = 0.0f;     // 0..1, how much velocity changes the level
        float punchDb = 0.0f;      // -48 == off

        std::array<Chain, numChains> chains { Chain { true }, Chain {}, Chain {} };   // chain 1 on

        // Rumble envelope, as fractions of one length after each hit.
        int lengthIndex = 2;       // 1/4
        float envDelay = 0.05f;    // silent before it starts to rise
        float envRise = 0.6f;      // time to reach full
        float envCurve = 0.5f;     // -1 slow start .. +1 fast start
        float envRelease = 0.05f;  // fade at the end of the length
        float envDepth = 1.0f;     // 0 == rumble always at full level
        float rumbleDb = 0.0f;     // -48 == off

        // Processing
        float procDriveDb = 0.0f;
        float procToneDb = 0.0f;   // tilt around 300 Hz
        float width = 1.0f;        // 0..2, side gain
        float monoHz = 120.0f;     // side removed below this; 20 == off
        float lowPassHz = 20000.0f;// >= 19950 == off

        // Ceiling
        float gainDb = 0.0f;
        bool clip = true;
        float ceilingDb = -0.3f;
        float softness = 0.5f;

        double bpm = 128.0;
    };

    //==============================================================================
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Renders into `out` (1 or 2 channels), replacing what is there.
        `kickIn` is the Kick In bus or null; it is only read in Input mode.
        Note-ons arrive as positions, notes and velocities (0..1).
        `kickOut`, if given, gets the kick alone at its level in the mix: no rumble, and
        none of the processing or ceiling, which work on the two together. */
    void process (juce::AudioBuffer<float>& out, const juce::AudioBuffer<float>* kickIn,
                  const int* notePositions, const int* notes, const float* velocities, int numNotes,
                  const Settings&, juce::AudioBuffer<float>* kickOut = nullptr);

    /** The envelope's gain at `phase` (0..1 of the length), before Depth. */
    static float envelopeShape (const Settings&, float phase) noexcept;

    static double lengthSamples (const Settings&, double sampleRate) noexcept;

    //==============================================================================
    /** Hits so far: notes in Synth mode, notes and detected onsets in Input mode. */
    int getTriggerCount() const noexcept           { return triggerCount.load (std::memory_order_relaxed); }

    /** Peak gain reduction from the clipper since the last call, in dB (<= 0). */
    float takeGainReductionDb() noexcept;

    /** The last complete hit: Punch and Rumble as they reach the processing, mono,
        over one envelope length. */
    struct Scope
    {
        std::vector<float> punch, rumble;
        double sampleRate = 44100.0;
        int serial = 0;
    };

    /** UI thread. Returns false if nothing new since `dest.serial`. Never blocks the
        audio thread: it publishes with a try-lock and skips a hit if the UI is copying. */
    bool copyScope (Scope& dest);

private:
    struct Voice
    {
        bool active = false;
        double t = 0.0;           // samples since the hit
        double phase = 0.0;
        float baseHz = 48.0f;
        float gain = 1.0f;
        float fade = 1.0f, fadeStep = 0.0f;   // for the voice being cut off
        uint32_t noise = 1;
        float clickHp = 0.0f;
        double clickPhase = 0.0;
    };

    /** Returns the kick body; adds the click (which skips the kick drive) to `clickOut`. */
    float renderVoice (Voice&, const Settings&, float& clickOut) noexcept;
    void startVoice (int note, float velocity, const Settings&) noexcept;
    void startEnvelope() noexcept;
    bool detectOnset (float x) noexcept;

    struct ChainState
    {
        juce::Reverb reverb;
        std::vector<float> echo;   // mono ring
        int echoWrite = 0;
        std::array<RumbleDsp::LowPass, 4> lp {};   // 2 per channel, cascaded
        float onGain = 0.0f;
        float levelGain = 0.0f;
    };

    void processChain (ChainState&, const Chain&, const float* kick, float* outL, float* outR, int n,
                       double bpm) noexcept;
    void processRange (juce::AudioBuffer<float>& out, int start, int n, const juce::AudioBuffer<float>* kickIn,
                       const int* notePositions, const int* notes, const float* velocities, int numNotes,
                       int& nextNote, const Settings&, juce::AudioBuffer<float>* kickOut);
    void startCapture (double length) noexcept;
    void captureSample (float punch, float rumble) noexcept;
    void publishScope() noexcept;

    double sr = 44100.0;
    int maxBlock = 512;

    Voice voice, fading;
    std::array<ChainState, numChains> chains;

    // Envelope
    double envSamples = 0.0;    // since the last hit
    bool envStarted = false;    // false until the first hit
    float envSmoothed = 0.0f;

    // Onset detection (Input mode)
    float detFast = 0.0f, detSlow = 0.0f;
    int detHoldoff = 0;

    // Smoothed levels
    float punchGain = 1.0f, rumbleGain = 1.0f;

    // Processing state
    std::array<RumbleDsp::OnePole, 2> tilt {};
    std::array<RumbleDsp::LowPass, 2> sideHigh {};   // 4th-order high-pass on the side
    std::array<RumbleDsp::LowPass, 4> procLp {};

    // Scratch, sized in prepare
    std::vector<float> kickMono, punchL, punchR, rumL, rumR, chainL, chainR, envGain;
    std::vector<uint8_t> hitAt;

    std::atomic<int> triggerCount { 0 };
    std::atomic<float> grPeakDb { 0.0f };

    // Scope capture: written into `scopeWrite`, swapped into `scopePub` when a hit ends.
    static constexpr double scopeSeconds = 4.0;
    std::vector<float> scopeWritePunch, scopeWriteRumble, scopePubPunch, scopePubRumble;
    int scopePos = -1, scopeLength = 0, scopePubLength = 0;
    std::atomic<int> scopeSerial { 0 };
    juce::SpinLock scopeLock;
};
