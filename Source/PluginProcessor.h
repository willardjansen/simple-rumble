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

#include "RumbleEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

//==============================================================================
/** An instrument: MIDI notes play a synthesized techno kick and the rumble built from it.
    In Kick In mode the kick comes from the sidechain instead, and the rumble is built
    from that; hits are found in the audio (MIDI notes still restart the envelope).
*/
class SimpleRumbleAudioProcessor final : public juce::AudioProcessor
{
public:
    static juce::StringArray getSourceNames()   { return { "Synth", "Kick In" }; }
    static juce::StringArray getLengthNames()   { return { "1/16", "1/8", "1/4", "1/2", "1 bar" }; }

    /** e.g. chainParamId (0, "space") == "chain1_space" */
    static juce::String chainParamId (int chain, const char* what);

    //==============================================================================
    SimpleRumbleAudioProcessor();
    ~SimpleRumbleAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    bool isBusesLayoutSupported (const BusesLayout&) const override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                            { return true; }

    const juce::String getName() const override                { return JucePlugin_Name; }

    bool acceptsMidi() const override                          { return true; }
    bool producesMidi() const override                         { return false; }
    bool isMidiEffect() const override                         { return false; }
    double getTailLengthSeconds() const override               { return 3.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override                           { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // The Kick In bus is a sidechain (VST3 kAux), not a main input, so Cubase offers it
    // under Side-Chain on an instrument track.
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return &vst3Extensions; }

    //==============================================================================
    /** Fills a Settings from the current parameter values and the last known tempo. */
    RumbleEngine::Settings readSettings() const;

    bool isKickInActive() const noexcept                       { return kickInActive.load(); }
    double getBpm() const noexcept                             { return bpm.load(); }
    bool hasHostTempo() const noexcept                         { return hostTempo.load(); }
    double getCurrentSampleRate() const noexcept               { return currentSampleRate; }

    RumbleEngine& getEngine() noexcept                         { return engine; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    struct Vst3Extensions final : public juce::VST3ClientExtensions
    {
        bool getPluginHasMainInput() const override { return false; }
    };

    Vst3Extensions vst3Extensions;

    // Looked up once, so the audio thread never builds an ID string.
    using Raw = std::atomic<float>*;

    struct ChainParams { Raw on, space, echo, drive, tone, level; };

    struct Params
    {
        Raw source;
        Raw kickTune, kickKeyTrack, kickSweep, kickSweepTime, kickHold, kickDecay, kickClick,
            kickDrive, kickVelocity, punch;
        std::array<ChainParams, RumbleEngine::numChains> chains;
        Raw envLength, envDelay, envRise, envCurve, envRelease, envDepth, rumble;
        Raw procDrive, procTone, width, mono, lowPass;
        Raw gain, clip, ceiling, softness;
    };

    Params params {};

    RumbleEngine engine;
    double currentSampleRate = 44100.0;

    static constexpr int maxNotesPerBlock = 256;
    std::array<int, maxNotesPerBlock> notePositions {};
    std::array<int, maxNotesPerBlock> noteNumbers {};
    std::array<float, maxNotesPerBlock> noteVelocities {};

    std::atomic<double> bpm { 128.0 };
    std::atomic<bool> hostTempo { false };
    std::atomic<bool> kickInActive { false };
    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleRumbleAudioProcessor)
};
