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

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

namespace
{
    using Attributes = juce::AudioParameterFloatAttributes;

    juce::String signedDb (float v, int)
    {
        return (v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB";
    }

    juce::String levelDb (float v, int max)
    {
        return v <= -47.9f ? juce::String ("Off") : signedDb (v, max);
    }

    juce::String plainDb (float v, int)        { return juce::String (v, 1) + " dB"; }
    juce::String percent (float v, int)        { return juce::String (juce::roundToInt (v)) + "%"; }
    juce::String semitones (float v, int)      { return juce::String (juce::roundToInt (v)) + " st"; }

    juce::String milliseconds (float v, int)
    {
        return v < 10.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms";
    }

    juce::String hertz (float v, int)
    {
        return v < 100.0f ? juce::String (v, 1) + " Hz"
             : v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz"
                           : juce::String (v / 1000.0f, v < 10000.0f ? 2 : 1) + " kHz";
    }

    /** Middle C is C3, as in Cubase, Live and Bitwig. */
    juce::String hertzAndNote (float v, int max)
    {
        const auto note = juce::roundToInt (69.0 + 12.0 * std::log2 (v / 440.0));
        return hertz (v, max) + " " + juce::MidiMessage::getMidiNoteName (note, true, true, 3);
    }

    juce::String monoText (float v, int max)   { return v <= 20.5f ? juce::String ("Off") : hertz (v, max); }
    juce::String lowPassText (float v, int max){ return v >= 19950.0f ? juce::String ("Off") : hertz (v, max); }

    juce::String curveText (float v, int)
    {
        const auto r = juce::roundToInt (v);
        return r == 0 ? juce::String ("Linear") : (r > 0 ? "Fast " : "Slow ") + juce::String (std::abs (r));
    }

    juce::NormalisableRange<float> skewed (float lo, float hi, float centre, float step = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    }

    std::unique_ptr<juce::AudioParameterFloat> floatParam (const juce::String& id, const juce::String& name,
                                                           juce::NormalisableRange<float> range, float def,
                                                           juce::String (*text) (float, int))
    {
        return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def,
                                                            Attributes().withStringFromValueFunction (text));
    }

    std::unique_ptr<juce::AudioParameterBool> boolParam (const juce::String& id, const juce::String& name, bool def)
    {
        return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def);
    }

    std::unique_ptr<juce::AudioParameterChoice> choiceParam (const juce::String& id, const juce::String& name,
                                                             const juce::StringArray& items, int def)
    {
        return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def);
    }

    // Each chain starts from a different place, so switching one on adds something new.
    struct ChainDefaults { bool on; float space, echo, drive, tone, level; };

    const ChainDefaults chainDefaults[RumbleEngine::numChains] = {
        { true,  50.0f,  0.0f, 12.0f, 160.0f,  0.0f },
        { false, 85.0f, 35.0f, 18.0f, 110.0f, -4.0f },
        { false, 25.0f, 60.0f, 24.0f, 220.0f, -8.0f },
    };
}

//==============================================================================
juce::String SimpleRumbleAudioProcessor::chainParamId (int chain, const char* what)
{
    return "chain" + juce::String (chain + 1) + "_" + what;
}

juce::AudioProcessorValueTreeState::ParameterLayout SimpleRumbleAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (choiceParam ("source", "Source", getSourceNames(), RumbleEngine::sourceSynth));

    // ---------------------------------------------------------------- kick
    {
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("kick", "Kick", " | ");
        g->addChild (floatParam ("kick_tune", "Kick Tune", skewed (30.0f, 120.0f, 55.0f), 48.0f, hertzAndNote));
        g->addChild (boolParam ("kick_keytrack", "Kick Key Track", false));
        g->addChild (floatParam ("kick_sweep", "Kick Sweep", { 0.0f, 60.0f, 1.0f }, 36.0f, semitones));
        g->addChild (floatParam ("kick_sweep_time", "Kick Sweep Time", skewed (2.0f, 300.0f, 40.0f), 40.0f, milliseconds));
        g->addChild (floatParam ("kick_hold", "Kick Hold", skewed (0.0f, 400.0f, 80.0f), 60.0f, milliseconds));
        g->addChild (floatParam ("kick_decay", "Kick Decay", skewed (30.0f, 2000.0f, 300.0f), 350.0f, milliseconds));
        g->addChild (floatParam ("kick_click", "Kick Click", { 0.0f, 100.0f, 1.0f }, 30.0f, percent));
        g->addChild (floatParam ("kick_drive", "Kick Drive", { 0.0f, 24.0f, 0.1f }, 6.0f, plainDb));
        g->addChild (floatParam ("kick_velocity", "Kick Velocity", { 0.0f, 100.0f, 1.0f }, 0.0f, percent));
        g->addChild (floatParam ("punch", "Punch Level", { -48.0f, 12.0f, 0.1f }, 0.0f, levelDb));
        layout.add (std::move (g));
    }

    // ---------------------------------------------------------------- chains
    for (int c = 0; c < RumbleEngine::numChains; ++c)
    {
        const auto& d = chainDefaults[c];
        const auto name = "Chain " + juce::String (c + 1);
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("chain" + juce::String (c + 1), name, " | ");
        g->addChild (boolParam (chainParamId (c, "on"), name + " On", d.on));
        g->addChild (floatParam (chainParamId (c, "space"), name + " Space", { 0.0f, 100.0f, 1.0f }, d.space, percent));
        g->addChild (floatParam (chainParamId (c, "echo"), name + " Echo", { 0.0f, 100.0f, 1.0f }, d.echo, percent));
        g->addChild (floatParam (chainParamId (c, "drive"), name + " Drive", { 0.0f, 36.0f, 0.1f }, d.drive, plainDb));
        g->addChild (floatParam (chainParamId (c, "tone"), name + " Tone", skewed (40.0f, 1000.0f, 160.0f), d.tone, hertz));
        g->addChild (floatParam (chainParamId (c, "level"), name + " Level", { -48.0f, 12.0f, 0.1f }, d.level, levelDb));
        layout.add (std::move (g));
    }

    // ---------------------------------------------------------------- envelope
    {
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("env", "Rumble Envelope", " | ");
        g->addChild (choiceParam ("env_length", "Envelope Length", getLengthNames(), 2));
        g->addChild (floatParam ("env_delay", "Envelope Delay", { 0.0f, 100.0f, 1.0f }, 5.0f, percent));
        g->addChild (floatParam ("env_rise", "Envelope Rise", { 1.0f, 100.0f, 1.0f }, 55.0f, percent));
        g->addChild (floatParam ("env_curve", "Envelope Curve", { -100.0f, 100.0f, 1.0f }, 50.0f, curveText));
        g->addChild (floatParam ("env_release", "Envelope Release", { 0.0f, 50.0f, 1.0f }, 5.0f, percent));
        g->addChild (floatParam ("env_depth", "Envelope Depth", { 0.0f, 100.0f, 1.0f }, 100.0f, percent));
        g->addChild (floatParam ("rumble", "Rumble Level", { -48.0f, 12.0f, 0.1f }, 0.0f, levelDb));
        layout.add (std::move (g));
    }

    // ---------------------------------------------------------------- processing, ceiling
    {
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("proc", "Processing", " | ");
        g->addChild (floatParam ("proc_drive", "Drive", { 0.0f, 24.0f, 0.1f }, 0.0f, plainDb));
        g->addChild (floatParam ("proc_tone", "Tone", { -12.0f, 12.0f, 0.1f }, 0.0f, signedDb));
        g->addChild (floatParam ("width", "Width", { 0.0f, 200.0f, 1.0f }, 100.0f, percent));
        g->addChild (floatParam ("mono", "Mono Below", skewed (20.0f, 500.0f, 120.0f), 120.0f, monoText));
        g->addChild (floatParam ("lowpass", "Low-Pass", skewed (200.0f, 20000.0f, 2000.0f), 20000.0f, lowPassText));
        layout.add (std::move (g));
    }

    {
        auto g = std::make_unique<juce::AudioProcessorParameterGroup> ("ceiling", "Ceiling", " | ");
        g->addChild (floatParam ("gain", "Gain", { -12.0f, 24.0f, 0.1f }, 0.0f, signedDb));
        g->addChild (boolParam ("clip", "Clip", true));
        g->addChild (floatParam ("ceiling", "Ceiling", { -24.0f, 0.0f, 0.1f }, -0.3f, plainDb));
        g->addChild (floatParam ("softness", "Softness", { 0.0f, 100.0f, 1.0f }, 50.0f, percent));
        layout.add (std::move (g));
    }

    return layout;
}

//==============================================================================
SimpleRumbleAudioProcessor::SimpleRumbleAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Kick In", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Kick", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    auto raw = [this] (const juce::String& id)
    {
        auto* p = apvts.getRawParameterValue (id);
        jassert (p != nullptr);
        return p;
    };

    auto& p = params;
    p.source        = raw ("source");
    p.kickTune      = raw ("kick_tune");
    p.kickKeyTrack  = raw ("kick_keytrack");
    p.kickSweep     = raw ("kick_sweep");
    p.kickSweepTime = raw ("kick_sweep_time");
    p.kickHold      = raw ("kick_hold");
    p.kickDecay     = raw ("kick_decay");
    p.kickClick     = raw ("kick_click");
    p.kickDrive     = raw ("kick_drive");
    p.kickVelocity  = raw ("kick_velocity");
    p.punch         = raw ("punch");

    for (int c = 0; c < RumbleEngine::numChains; ++c)
    {
        auto& ch = p.chains[(size_t) c];
        ch.on    = raw (chainParamId (c, "on"));
        ch.space = raw (chainParamId (c, "space"));
        ch.echo  = raw (chainParamId (c, "echo"));
        ch.drive = raw (chainParamId (c, "drive"));
        ch.tone  = raw (chainParamId (c, "tone"));
        ch.level = raw (chainParamId (c, "level"));
    }

    p.envLength  = raw ("env_length");
    p.envDelay   = raw ("env_delay");
    p.envRise    = raw ("env_rise");
    p.envCurve   = raw ("env_curve");
    p.envRelease = raw ("env_release");
    p.envDepth   = raw ("env_depth");
    p.rumble     = raw ("rumble");
    p.procDrive  = raw ("proc_drive");
    p.procTone   = raw ("proc_tone");
    p.width      = raw ("width");
    p.mono       = raw ("mono");
    p.lowPass    = raw ("lowpass");
    p.gain       = raw ("gain");
    p.clip       = raw ("clip");
    p.ceiling    = raw ("ceiling");
    p.softness   = raw ("softness");
}

bool SimpleRumbleAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto main = layouts.getMainOutputChannelSet();

    if (main != juce::AudioChannelSet::mono() && main != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.outputBuses.size() > 1)
    {
        const auto kick = layouts.getChannelSet (false, 1);

        if (! kick.isDisabled() && kick != juce::AudioChannelSet::mono() && kick != juce::AudioChannelSet::stereo())
            return false;
    }

    if (! layouts.inputBuses.isEmpty())
    {
        const auto in = layouts.getChannelSet (true, 0);

        if (! in.isDisabled() && in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

void SimpleRumbleAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate, samplesPerBlock);
}

void SimpleRumbleAudioProcessor::reset()
{
    engine.reset();
}

RumbleEngine::Settings SimpleRumbleAudioProcessor::readSettings() const
{
    auto v = [] (Raw r) { return r->load(); };
    auto on = [] (Raw r) { return r->load() > 0.5f; };
    const auto& p = params;

    RumbleEngine::Settings s;
    s.source = (int) v (p.source);

    s.tuneHz = v (p.kickTune);
    s.keyTrack = on (p.kickKeyTrack);
    s.sweepSt = v (p.kickSweep);
    s.sweepMs = v (p.kickSweepTime);
    s.holdMs = v (p.kickHold);
    s.decayMs = v (p.kickDecay);
    s.click = v (p.kickClick) * 0.01f;
    s.kickDriveDb = v (p.kickDrive);
    s.velocity = v (p.kickVelocity) * 0.01f;
    s.punchDb = v (p.punch);

    for (size_t c = 0; c < (size_t) RumbleEngine::numChains; ++c)
    {
        auto& ch = s.chains[c];
        const auto& cp = p.chains[c];
        ch.on = on (cp.on);
        ch.space = v (cp.space) * 0.01f;
        ch.echo = v (cp.echo) * 0.01f;
        ch.driveDb = v (cp.drive);
        ch.toneHz = v (cp.tone);
        ch.levelDb = v (cp.level);
    }

    s.lengthIndex = (int) v (p.envLength);
    s.envDelay = v (p.envDelay) * 0.01f;
    s.envRise = v (p.envRise) * 0.01f;
    s.envCurve = v (p.envCurve) * 0.01f;
    s.envRelease = v (p.envRelease) * 0.01f;
    s.envDepth = v (p.envDepth) * 0.01f;
    s.rumbleDb = v (p.rumble);

    s.procDriveDb = v (p.procDrive);
    s.procToneDb = v (p.procTone);
    s.width = v (p.width) * 0.01f;
    s.monoHz = v (p.mono);
    s.lowPassHz = v (p.lowPass);

    s.gainDb = v (p.gain);
    s.clip = on (p.clip);
    s.ceilingDb = v (p.ceiling);
    s.softness = v (p.softness) * 0.01f;

    s.bpm = bpm.load();
    return s;
}

void SimpleRumbleAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    // ------------------------------------------------------------ tempo
    auto hasTempo = false;

    if (auto* host = getPlayHead())
        if (const auto position = host->getPosition())
            if (const auto hostBpm = position->getBpm())
            {
                bpm.store (*hostBpm);
                hasTempo = true;
            }

    hostTempo.store (hasTempo);

    // ------------------------------------------------------------ notes
    int numNotes = 0;

    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();

        if (msg.isNoteOn() && numNotes < maxNotesPerBlock)
        {
            notePositions[(size_t) numNotes] = juce::jlimit (0, buffer.getNumSamples() - 1, metadata.samplePosition);
            noteNumbers[(size_t) numNotes] = msg.getNoteNumber();
            noteVelocities[(size_t) numNotes] = msg.getFloatVelocity();
            ++numNotes;
        }
    }

    midi.clear();

    // ------------------------------------------------------------ buses
    // The Kick In channels share memory with the output's; the engine reads each stretch
    // of input before it writes the same stretch of output, so that is safe.
    const auto* kickBus = getBusCount (true) > 0 ? getBus (true, 0) : nullptr;
    const auto kickOn = kickBus != nullptr && kickBus->isEnabled() && kickBus->getNumberOfChannels() > 0;
    kickInActive.store (kickOn);

    juce::AudioBuffer<float> kickIn;

    if (kickOn)
        kickIn = getBusBuffer (buffer, true, 0);

    auto out = getBusBuffer (buffer, false, 0);

    juce::AudioBuffer<float> kickOut;
    const auto* kickOutBus = getBusCount (false) > 1 ? getBus (false, 1) : nullptr;
    const auto kickOutOn = kickOutBus != nullptr && kickOutBus->isEnabled();

    if (kickOutOn)
        kickOut = getBusBuffer (buffer, false, 1);

    engine.process (out, kickOn ? &kickIn : nullptr, notePositions.data(), noteNumbers.data(),
                    noteVelocities.data(), numNotes, readSettings(), kickOutOn ? &kickOut : nullptr);

    for (int ch = getTotalNumOutputChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
}

//==============================================================================
int SimpleRumbleAudioProcessor::getNumPrograms()
{
    return Presets::count();
}

void SimpleRumbleAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, Presets::count()))
        return;

    currentPreset = index;
    Presets::apply (apvts, index);

    // Without this, a preset picked in the plugin's own menu leaves the host's preset
    // field showing the previous one (seen in Cubase).
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

const juce::String SimpleRumbleAudioProcessor::getProgramName (int index)
{
    return Presets::name (index);
}

//==============================================================================
juce::AudioProcessorEditor* SimpleRumbleAudioProcessor::createEditor()
{
    return new SimpleRumbleAudioProcessorEditor (*this);
}

void SimpleRumbleAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SimpleRumbleAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, Presets::count() - 1, (int) state.getProperty ("preset", 0));
            apvts.replaceState (state);
        }
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimpleRumbleAudioProcessor();
}
