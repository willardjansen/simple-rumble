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

/*
    Headless harness: drives the engine directly, and the processor for parameters,
    presets, MIDI and state. Run the RumbleTest target; exit code 0 == pass.

        RumbleTest                    run the tests
        RumbleTest --snapshot a.png   render the editor after a few hits
        RumbleTest --levels           print kick/rumble levels for every preset

    Unless a test says otherwise: 48 kHz, 128 BPM, kicks are note 36 at full velocity.
*/

#include "../Source/LoopRender.h"
#include "../Source/PluginEditor.h"
#include "../Source/PluginProcessor.h"
#include "../Source/Presets.h"
#include "../Source/RumbleEngine.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <cmath>
#include <iostream>
#include <vector>

//==============================================================================
namespace
{

constexpr double sr = 48000.0;
constexpr int ms = 48;   // samples per millisecond

int failures = 0;

void check (bool condition, const juce::String& what)
{
    std::cout << (condition ? "  [ok]   " : "  [FAIL] ") << what << std::endl;

    if (! condition)
        ++failures;
}

void section (const char* name)
{
    std::cout << std::endl << name << std::endl;
}

using Settings = RumbleEngine::Settings;

/** Kick only: every chain off, rumble off, clipper off. */
Settings kickOnly()
{
    Settings s;

    for (auto& c : s.chains)
        c.on = false;

    s.rumbleDb = -48.0f;
    s.clip = false;
    return s;
}

struct Hit
{
    int position;
    int note = 36;
    float velocity = 1.0f;
};

/** Renders `length` samples in blocks of `block` (0 == ragged), with hits. */
juce::AudioBuffer<float> render (RumbleEngine& engine, const Settings& s, int length, const std::vector<Hit>& hits,
                                 int block = 512, const juce::AudioBuffer<float>* input = nullptr)
{
    juce::AudioBuffer<float> out (2, length);
    out.clear();

    static const int ragged[] = { 1, 37, 512, 3, 129, 1000, 64, 7 };
    int start = 0, r = 0;

    while (start < length)
    {
        const auto n = juce::jmin (length - start, block > 0 ? block : ragged[r++ % 8]);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, start, n);

        std::vector<int> pos, notes;
        std::vector<float> vel;

        for (const auto& h : hits)
            if (h.position >= start && h.position < start + n)
            {
                pos.push_back (h.position - start);
                notes.push_back (h.note);
                vel.push_back (h.velocity);
            }

        juce::AudioBuffer<float> inView;

        if (input != nullptr)
            inView = juce::AudioBuffer<float> (const_cast<float* const*> (input->getArrayOfReadPointers()),
                                               input->getNumChannels(), start, n);

        engine.process (view, input != nullptr ? &inView : nullptr, pos.data(), notes.data(), vel.data(),
                        (int) pos.size(), s);
        start += n;
    }

    return out;
}

RumbleEngine& freshEngine (int maxBlock = 512)
{
    static RumbleEngine engine;
    engine.prepare (sr, maxBlock);
    return engine;
}

float peak (const juce::AudioBuffer<float>& b, int start, int length, int ch = 0)
{
    return b.getMagnitude (ch, start, juce::jmin (length, b.getNumSamples() - start));
}

float rms (const juce::AudioBuffer<float>& b, int start, int length, int ch = 0)
{
    return b.getRMSLevel (ch, start, juce::jmin (length, b.getNumSamples() - start));
}

float db (float g)   { return juce::Decibels::gainToDecibels (g, -200.0f); }

/** Frequency from upward zero crossings over [start, start + length). */
double frequency (const juce::AudioBuffer<float>& b, int start, int length)
{
    const auto* x = b.getReadPointer (0);
    int first = -1, last = -1, count = 0;
    double firstPos = 0.0, lastPos = 0.0;

    for (int i = start + 1; i < start + length; ++i)
    {
        if (x[i - 1] < 0.0f && x[i] >= 0.0f)
        {
            const auto pos = (i - 1) + x[i - 1] / (x[i - 1] - x[i]);

            if (first < 0) { first = i; firstPos = pos; }
            else { last = i; lastPos = pos; ++count; }
        }
    }

    return count > 0 ? count / ((lastPos - firstPos) / sr) : 0.0;
}

double beatSamples (double bpm = 128.0)   { return 60.0 / bpm * sr; }

//==============================================================================
void testSilenceWithoutNotes()
{
    section ("No notes, no sound");

    auto& engine = freshEngine();
    const auto out = render (engine, Settings{}, (int) sr, {});
    check (out.getMagnitude (0, out.getNumSamples()) == 0.0f, "default settings, no notes: exact silence");
}

void testKickPitch()
{
    section ("Kick: pitch, sweep, key track");

    {
        auto& engine = freshEngine();
        auto s = kickOnly();
        s.tuneHz = 48.0f;
        s.holdMs = 400.0f;
        const auto out = render (engine, s, (int) sr, { { 0 } });

        const auto settled = frequency (out, 200 * ms, 200 * ms);
        check (std::abs (settled - 48.0) < 1.0, "settles on Tune 48 Hz (" + juce::String (settled, 2) + " Hz)");

        const auto early = frequency (out, 0, 12 * ms);
        check (early > 150.0, "starts well above it: " + juce::String (early, 0) + " Hz over the first 12 ms");
        check (peak (out, 0, 50 * ms) > 0.8f, "full level during the hold (" + juce::String (peak (out, 0, 50 * ms), 2) + ")");
    }

    {
        auto& engine = freshEngine();
        auto s = kickOnly();
        s.tuneHz = 48.0f;
        s.keyTrack = true;
        s.holdMs = 400.0f;
        const auto out = render (engine, s, (int) sr, { { 0, 43 } });
        const auto f = frequency (out, 200 * ms, 200 * ms);
        check (std::abs (f - 71.9) < 1.0, "Key Track: G1 is a fifth above C1 = Tune 48 Hz (" + juce::String (f, 2) + " Hz)");
    }
}

void testKickDecay()
{
    section ("Kick: hold and decay");

    auto& engine = freshEngine();
    auto s = kickOnly();
    s.holdMs = 50.0f;
    s.decayMs = 300.0f;
    s.click = 0.0f;
    s.kickDriveDb = 0.0f;
    const auto out = render (engine, s, (int) sr, { { 0 } });

    const auto during = peak (out, 30 * ms, 20 * ms);
    const auto after = peak (out, 340 * ms, 20 * ms);
    check (during > 0.95f, "full level inside the hold (" + juce::String (during, 3) + ")");
    check (db (after) < -50.0f && db (after) > -70.0f, "about -60 dB once hold + decay has passed (" + juce::String (db (after), 1) + " dB)");
}

void testClickIsAudible()
{
    section ("Kick: click");

    // Energy above 2 kHz in the first 10 ms, with the default kick drive.
    auto highEnergyDb = [] (float click)
    {
        auto& engine = freshEngine();
        auto s = kickOnly();
        s.click = click;
        const auto out = render (engine, s, 20 * ms, { { 0 } });

        RumbleDsp::LowPass hp1, hp2;   // 4th-order Butterworth high-pass at 2 kHz
        hp1.setCutoff (sr, 2000.0f, 0.5412f);
        hp2.setCutoff (sr, 2000.0f, 1.3066f);
        auto sum = 0.0;

        for (int i = 0; i < 10 * ms; ++i)
        {
            const auto x = out.getSample (0, i);
            const auto h = hp2.processHighPass (hp1.processHighPass (x));
            sum += (double) h * h;
        }

        return 10.0 * std::log10 (sum + 1.0e-20);
    };

    const auto none = highEnergyDb (0.0f);
    const auto some = highEnergyDb (0.3f);
    const auto full = highEnergyDb (1.0f);
    std::cout << "         high-band energy: 0% " << juce::String (none, 1) << " dB, 30% "
              << juce::String (some, 1) << " dB, 100% " << juce::String (full, 1) << " dB" << std::endl;
    check (some > none + 12.0, "30% clearly adds attack (+" + juce::String (some - none, 1) + " dB above 2 kHz)");
    check (full > none + 22.0, "100% adds a lot (+" + juce::String (full - none, 1) + " dB above 2 kHz)");
}

void testVelocity()
{
    section ("Velocity");

    auto s = kickOnly();
    s.kickDriveDb = 0.0f;
    s.click = 0.0f;

    auto levelAt = [&s] (float sens, float vel)
    {
        auto& engine = freshEngine();
        s.velocity = sens;
        return peak (render (engine, s, 100 * ms, { { 0, 36, vel } }), 0, 100 * ms);
    };

    check (std::abs (levelAt (0.0f, 0.25f) - levelAt (0.0f, 1.0f)) < 1.0e-4f, "0%: velocity ignored");
    check (std::abs (levelAt (1.0f, 0.5f) / levelAt (1.0f, 1.0f) - 0.5f) < 0.02f, "100%: half velocity, half level");
}

void testRetriggerDoesNotClick()
{
    section ("Retrigger");

    auto& engine = freshEngine();
    auto s = kickOnly();
    s.holdMs = 300.0f;
    s.click = 0.0f;
    s.kickDriveDb = 0.0f;
    const auto hit2 = 100 * ms + 17;
    const auto out = render (engine, s, 200 * ms, { { 0 }, { hit2 } });

    auto worstJump = 0.0f;

    for (int i = hit2 - 10; i < hit2 + 10 * ms; ++i)
        worstJump = juce::jmax (worstJump, std::abs (out.getSample (0, i) - out.getSample (0, i - 1)));

    // A 48 Hz sine at full level moves ~0.006 per sample; the sweep's start ~0.05.
    check (worstJump < 0.12f, "no step when a new hit cuts the old one (largest sample-to-sample jump "
                              + juce::String (worstJump, 3) + ")");
}

void testEnvelopeShape()
{
    section ("Envelope shape");

    Settings s;
    s.envDelay = 0.1f;
    s.envRise = 0.5f;
    s.envCurve = 0.0f;
    s.envRelease = 0.1f;

    check (RumbleEngine::envelopeShape (s, 0.05f) == 0.0f, "silent during the delay");
    check (std::abs (RumbleEngine::envelopeShape (s, 0.35f) - 0.5f) < 1.0e-4f, "linear: halfway up halfway through the rise");
    check (std::abs (RumbleEngine::envelopeShape (s, 0.7f) - 1.0f) < 1.0e-6f, "full after the rise");
    check (std::abs (RumbleEngine::envelopeShape (s, 0.95f) - 0.5f) < 1.0e-4f, "halfway through the release, half");
    check (RumbleEngine::envelopeShape (s, 1.0f) == 0.0f, "zero at the end");
    check (RumbleEngine::envelopeShape (s, 3.0f) == 0.0f, "and stays at its end value after it");

    s.envCurve = 1.0f;
    const auto fast = RumbleEngine::envelopeShape (s, 0.2f);
    s.envCurve = -1.0f;
    const auto slow = RumbleEngine::envelopeShape (s, 0.2f);
    check (fast > 0.5f && slow < 0.05f, "Fast curve is ahead of linear, Slow behind (" + juce::String (fast, 2)
                                         + " / " + juce::String (slow, 3) + ")");
}

void testRumbleFollowsEnvelope()
{
    section ("Rumble follows the envelope");

    auto s = Settings{};
    s.punchDb = -48.0f;      // rumble only
    s.clip = false;
    s.lengthIndex = 2;       // 1/4
    s.envDelay = 0.25f;
    s.envRise = 0.25f;
    s.envCurve = 0.0f;
    s.envRelease = 0.0f;
    const auto beat = (int) beatSamples();

    auto& engine = freshEngine();
    const auto out = render (engine, s, 3 * beat, { { 0 }, { beat }, { 2 * beat } });

    // The third beat: rumble from two kicks of reverb.
    const auto start = 2 * beat;
    // From 25 ms: the cut at the hit rings briefly through the mono crossover, under the kick.
    const auto early = rms (out, start + 25 * ms, beat / 5 - 25 * ms);
    const auto late = rms (out, start + (int) (0.6 * beat), beat / 4);

    check (late > 0.02f, "there is a rumble (" + juce::String (db (late), 1) + " dB RMS late in the beat)");
    check (db (early) < db (late) - 40.0f, "and it is silent during the delay (" + juce::String (db (early), 1) + " dB)");

    s.envDepth = 0.0f;
    auto& engine2 = freshEngine();
    const auto flat = render (engine2, s, 3 * beat, { { 0 }, { beat }, { 2 * beat } });
    const auto flatEarly = rms (flat, start + 2 * ms, beat / 5);
    check (db (flatEarly) > db (late) - 12.0f, "Depth 0%: the rumble is there straight after the hit ("
                                                + juce::String (db (flatEarly), 1) + " dB)");
}

void testChainsAddUp()
{
    section ("Chains");

    auto s = Settings{};
    s.punchDb = -48.0f;
    s.clip = false;
    s.envDepth = 0.0f;

    auto energy = [&s] ()
    {
        auto& engine = freshEngine();
        return rms (render (engine, s, (int) sr, { { 0 } }), 0, (int) sr);
    };

    for (auto& c : s.chains) c.on = false;
    const auto none = energy();
    check (none == 0.0f, "all chains off: no rumble");

    s.chains[0].on = true;
    const auto one = energy();
    s.chains[1].on = true;
    s.chains[1].levelDb = 0.0f;
    const auto two = energy();
    check (one > 0.0f && two > one, "a second chain adds to the first (" + juce::String (db (one), 1) + " -> "
                                    + juce::String (db (two), 1) + " dB)");

    s.chains[1].on = false;
    s.chains[0].toneHz = 60.0f;
    const auto dark = energy();
    s.chains[0].toneHz = 800.0f;
    const auto bright = energy();
    check (bright > dark, "Tone opens the low-pass (60 Hz " + juce::String (db (dark), 1) + " dB, 800 Hz "
                          + juce::String (db (bright), 1) + " dB)");
}

void testCeiling()
{
    section ("Ceiling");

    auto s = Settings{};
    s.gainDb = 24.0f;
    s.ceilingDb = -6.0f;
    s.softness = 0.5f;
    const auto limit = juce::Decibels::decibelsToGain (-6.0f);

    auto& engine = freshEngine();
    const auto out = render (engine, s, (int) sr, { { 0 }, { (int) beatSamples() } });
    const auto top = juce::jmax (out.getMagnitude (0, 0, out.getNumSamples()), out.getMagnitude (1, 0, out.getNumSamples()));
    check (top <= limit + 1.0e-6f, "+24 dB into a -6 dB ceiling: peak " + juce::String (db (top), 2) + " dB");
    check (engine.takeGainReductionDb() < -6.0f, "and the meter shows the reduction");

    s.softness = 0.0f;
    auto& engine2 = freshEngine();
    const auto hard = render (engine2, s, (int) sr, { { 0 } });
    check (hard.getMagnitude (0, 0, hard.getNumSamples()) <= limit + 1.0e-6f, "hard clip holds it too");
}

void testInputPassesThrough()
{
    section ("Kick In");

    // A stereo input that is mostly side: L and R in opposite phase.
    const auto length = (int) sr;
    juce::AudioBuffer<float> input (2, length);

    for (int i = 0; i < length; ++i)
    {
        const auto x = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 50.0 * i / sr);
        input.setSample (0, i, x);
        input.setSample (1, i, -0.5f * x + 0.1f);
    }

    auto s = Settings{};
    s.source = RumbleEngine::sourceInput;
    s.rumbleDb = -48.0f;
    s.clip = false;
    s.monoHz = 20.0f;   // off

    {
        auto& engine = freshEngine();
        const auto out = render (engine, s, length, {}, 512, &input);
        auto worst = 0.0f;

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < length; ++i)
                worst = juce::jmax (worst, std::abs (out.getSample (ch, i) - input.getSample (ch, i)));

        check (worst < 1.0e-5f, "neutral processing, no rumble: Kick In comes out untouched (" + juce::String (worst, 8) + ")");
    }

    {
        s.monoHz = 200.0f;
        auto& engine = freshEngine();
        const auto out = render (engine, s, length, {}, 512, &input);

        auto sideIn = 0.0, sideOut = 0.0;

        for (int i = length / 2; i < length; ++i)
        {
            sideIn += std::pow (input.getSample (0, i) - input.getSample (1, i), 2.0);
            sideOut += std::pow (out.getSample (0, i) - out.getSample (1, i), 2.0);
        }

        const auto drop = 10.0 * std::log10 (sideOut / sideIn);
        check (drop < -10.0, "Mono 200 Hz: a 50 Hz side signal drops " + juce::String (drop, 1) + " dB");
    }
}

void testInputDetection()
{
    section ("Kick In: finding the hits");

    // Four synth kicks, rendered by a second engine, as the input.
    const auto beat = (int) beatSamples();
    const auto length = 4 * beat + 100 * ms;
    std::vector<Hit> hits;

    for (int k = 0; k < 4; ++k)
        hits.push_back ({ k * beat + 1000 });

    RumbleEngine source;
    source.prepare (sr, 512);
    auto kick = render (source, kickOnly(), length, hits);

    for (const auto level : { 1.0f, 0.1f })
    {
        juce::AudioBuffer<float> input (kick);
        input.applyGain (level);

        auto s = Settings{};
        s.source = RumbleEngine::sourceInput;
        auto& engine = freshEngine();
        const auto before = engine.getTriggerCount();
        render (engine, s, length, {}, 512, &input);
        const auto found = engine.getTriggerCount() - before;
        check (found == 4, "at " + juce::String (db (level), 0) + " dB: four kicks, " + juce::String (found) + " hits");
    }

    {
        // A MIDI note on the same kick is the same hit, not a second one.
        auto s = Settings{};
        s.source = RumbleEngine::sourceInput;
        auto& engine = freshEngine();
        const auto before = engine.getTriggerCount();
        render (engine, s, length, { { 1000 + 2 * ms } }, 512, &kick);
        check (engine.getTriggerCount() - before == 4, "a note just after a detected kick doesn't add a hit");
    }
}

void testBlockSizeIndependence()
{
    section ("Block size");

    auto s = Settings{};
    s.chains[1].on = true;
    s.chains[1].echo = 0.5f;
    s.kickDriveDb = 10.0f;
    s.procDriveDb = 3.0f;
    s.lowPassHz = 5000.0f;
    const auto beat = (int) beatSamples();
    const std::vector<Hit> hits { { 100 }, { beat + 7 }, { 2 * beat + 300 } };

    auto& a = freshEngine (1024);
    const auto big = render (a, s, 3 * beat, hits, 1024);
    auto& b = freshEngine (1024);
    const auto odd = render (b, s, 3 * beat, hits, 0);

    auto worst = 0.0f;

    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < big.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (big.getSample (ch, i) - odd.getSample (ch, i)));

    check (worst < 1.0e-5f, "1024-sample blocks == ragged blocks (" + juce::String (worst, 8) + ")");

    // Blocks bigger than prepared are split, not overrun.
    auto& c = freshEngine (64);
    const auto split = render (c, s, 3 * beat, hits, 1024);
    auto worst2 = 0.0f;

    for (int i = 0; i < big.getNumSamples(); ++i)
        worst2 = juce::jmax (worst2, std::abs (big.getSample (0, i) - split.getSample (0, i)));

    check (worst2 < 1.0e-5f, "prepared for 64, handed 1024: same output");
}

void testExtremesStayFinite()
{
    section ("Extremes");

    auto s = Settings{};
    s.kickDriveDb = 24.0f;
    s.sweepSt = 60.0f;
    s.sweepMs = 2.0f;
    s.click = 1.0f;
    s.punchDb = 12.0f;

    for (auto& c : s.chains)
    {
        c.on = true;
        c.space = 1.0f;
        c.echo = 1.0f;
        c.driveDb = 36.0f;
        c.toneHz = 1000.0f;
        c.levelDb = 12.0f;
    }

    s.rumbleDb = 12.0f;
    s.envDepth = 0.0f;
    s.procDriveDb = 24.0f;
    s.width = 2.0f;
    s.gainDb = 24.0f;
    s.clip = false;
    s.bpm = 999.0;

    std::vector<Hit> hits;

    for (int k = 0; k < 40; ++k)
        hits.push_back ({ k * 60 * ms });

    auto& engine = freshEngine();
    const auto out = render (engine, s, 3 * (int) sr, hits);

    auto finite = true;
    auto top = 0.0f;

    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            const auto x = out.getSample (ch, i);
            finite = finite && std::isfinite (x);
            top = juce::jmax (top, std::abs (x));
        }

    check (finite, "no NaN or infinity");
    check (top < 1000.0f, "peak stays bounded (" + juce::String (top, 1) + ")");

    s.bpm = 20.0;
    s.lengthIndex = 4;
    auto& slow = freshEngine();
    const auto out2 = render (slow, s, (int) sr, hits);
    check (std::isfinite (out2.getSample (0, out2.getNumSamples() - 1)), "20 BPM, 1 bar: still fine");
}

void testScope()
{
    section ("Scope");

    auto s = Settings{};
    const auto beat = (int) beatSamples();
    auto& engine = freshEngine();
    RumbleEngine::Scope scope;

    check (! engine.copyScope (scope), "nothing before the first hit");
    render (engine, s, beat + 1000, { { 500 } });
    check (engine.copyScope (scope), "a complete hit after one length");
    check (std::abs ((int) scope.punch.size() - beat) <= 1, "one 1/4 long at 128 BPM (" + juce::String ((int) scope.punch.size()) + " samples)");
    check (scope.punch.size() == scope.rumble.size(), "punch and rumble alike");
    check (! engine.copyScope (scope), "and no second copy of the same hit");
}

void testLoopRender()
{
    section ("Drag bar");

    auto s = Settings{};
    s.bpm = 125.0;
    const auto bar = LoopRender::renderBar (s, sr);
    const auto expected = (int) std::round (4.0 * 60.0 / 125.0 * sr);
    check (bar.getNumSamples() == expected, "one bar at 125 BPM: " + juce::String (bar.getNumSamples()) + " samples");

    const auto beat = expected / 4;
    auto hits = 0;

    for (int k = 0; k < 4; ++k)
        hits += peak (bar, k * beat, 20 * ms) > 0.5f ? 1 : 0;

    check (hits == 4, "four kicks, on the beats");

    // The run-in means the start already has the previous bar's rumble under it.
    check (rms (bar, beat - 40 * ms, 30 * ms) > 1.0e-3f, "rumble just before the second kick");

    s.source = RumbleEngine::sourceInput;
    const auto synthAnyway = LoopRender::renderBar (s, sr);
    check (peak (synthAnyway, 0, 20 * ms) > 0.5f, "Kick In mode still renders the synth kick");

    const auto file = LoopRender::writeBar (Settings{}, sr, "Test");
    check (file.existsAsFile() && file.getSize() > 1000, "writes a WAV (" + file.getFileName() + ")");
    file.deleteFile();
}

//==============================================================================
void prepare (SimpleRumbleAudioProcessor& p, int block = 512)
{
    p.setRateAndBufferSizeDetails (sr, block);
    p.prepareToPlay (sr, block);
}

void testProcessor()
{
    section ("Processor");

    SimpleRumbleAudioProcessor p;
    prepare (p);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    buffer.clear();
    midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 127), 100);
    midi.addEvent (juce::MidiMessage::noteOff (1, 36), 300);

    p.processBlock (buffer, midi);
    check (p.getEngine().getTriggerCount() == 1, "one note-on, one hit (the note-off ignored)");
    check (buffer.getMagnitude (0, 0, 100) == 0.0f, "silent before the note");
    check (buffer.getMagnitude (0, 100, 412) > 0.1f, "kick from the note on");
    check (midi.isEmpty(), "no MIDI passed on");
    check (std::abs (p.getBpm() - 128.0) < 1.0e-9, "no play head: 128 BPM");

    check (p.getBusCount (true) == 1 && ! p.getBus (true, 0)->isEnabled(), "Kick In exists and starts disabled");
    check (p.getVST3ClientExtensions() != nullptr && ! p.getVST3ClientExtensions()->getPluginHasMainInput(),
           "and is a side-chain (kAux) in VST3");
}

void testKickOutput()
{
    section ("Kick output");

    auto play = [] (SimpleRumbleAudioProcessor& p, int channels, bool rumble)
    {
        p.setCurrentProgram (0);
        p.apvts.getParameter ("rumble")->setValueNotifyingHost (rumble ? 1.0f : 0.0f);
        p.apvts.getParameter ("punch")->setValueNotifyingHost (p.apvts.getParameter ("punch")->convertTo0to1 (0.0f));
        prepare (p);
        juce::AudioBuffer<float> all (channels, 512 * 90);
        all.clear();
        for (int b = 0; b < 90; ++b)
        {
            juce::AudioBuffer<float> view (all.getArrayOfWritePointers(), channels, b * 512, 512);
            juce::MidiBuffer midi;
            if (b == 2)
                midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 127), 0);
            p.processBlock (view, midi);
        }
        return all;
    };

    SimpleRumbleAudioProcessor off, on, dry;
    check (off.getBusCount (false) == 2 && ! off.getBus (false, 1)->isEnabled(), "exists and starts disabled");
    check (on.getBus (false, 1)->enable (true) && dry.getBus (false, 1)->enable (true), "can be switched on");
    check (on.getTotalNumOutputChannels() == 4, "adds two channels");

    const auto plain = play (off, 2, true);
    const auto both = play (on, 4, true);
    const auto noRumble = play (dry, 4, false);

    float mainDiff = 0.0f, kickDiff = 0.0f, rumble = 0.0f;
    for (int i = 0; i < plain.getNumSamples(); ++i)
    {
        mainDiff = juce::jmax (mainDiff, std::abs (plain.getSample (0, i) - both.getSample (0, i)));
        kickDiff = juce::jmax (kickDiff, std::abs (both.getSample (2, i) - noRumble.getSample (2, i)));
        rumble = juce::jmax (rumble, std::abs (both.getSample (0, i) - noRumble.getSample (0, i)));
    }
    check (both.getMagnitude (2, 0, both.getNumSamples()) > 0.3f, "plays the kick");
    check (mainDiff == 0.0f, "main output is unchanged by it");
    check (kickDiff == 0.0f && rumble > 0.05f, "carries no rumble, while the main output does");
    check (on.apvts.getParameter ("kick_tune")->getText (on.apvts.getParameter ("kick_tune")->convertTo0to1 (69.3f), 64)
               .endsWith ("C#1"), "Tune shows the note: 69.3 Hz is C#1");
}

void testPresets()
{
    section ("Presets");

    SimpleRumbleAudioProcessor p;
    prepare (p);
    auto value = [&p] (const char* id) { return p.apvts.getRawParameterValue (id)->load(); };

    p.setCurrentProgram (2);
    check (p.getProgramName (2) == "Hard Techno", "program 2 is Hard Techno");
    check (std::abs (value ("kick_drive") - 14.0f) < 0.05f, "it sets Kick Drive to 14 dB");
    check (value ("chain2_on") > 0.5f, "and switches chain 2 on");
    check (std::abs (value ("width") - 100.0f) < 0.05f, "and puts everything else back to default");

    p.setCurrentProgram (0);
    check (value ("chain2_on") < 0.5f && std::abs (value ("kick_drive") - 6.0f) < 0.05f, "Init clears it again");

    // Every preset plays and stays under the ceiling.
    for (int i = 0; i < Presets::count(); ++i)
    {
        p.setCurrentProgram (i);
        auto s = p.readSettings();
        s.source = RumbleEngine::sourceSynth;
        auto& engine = freshEngine();
        const auto beat = (int) beatSamples();
        const auto out = render (engine, s, 4 * beat, { { 0 }, { beat }, { 2 * beat }, { 3 * beat } });
        const auto top = out.getMagnitude (0, 0, out.getNumSamples());
        check (top > 0.3f && top <= 1.0f, Presets::name (i) + ": plays, peak " + juce::String (db (top), 1) + " dB");
    }
}

void testStateRoundTrip()
{
    section ("State");

    juce::MemoryBlock state;

    {
        SimpleRumbleAudioProcessor p;
        auto set = [&p] (const char* id, float real)
        {
            auto* param = p.apvts.getParameter (id);
            param->setValueNotifyingHost (param->convertTo0to1 (real));
        };

        set ("kick_tune", 52.0f);
        set ("chain3_on", 1.0f);
        set ("chain3_echo", 40.0f);
        set ("env_length", 3.0f);
        set ("source", 1.0f);
        p.getStateInformation (state);
    }

    SimpleRumbleAudioProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    auto value = [&q] (const char* id) { return q.apvts.getRawParameterValue (id)->load(); };

    check (std::abs (value ("kick_tune") - 52.0f) < 0.05f, "Kick Tune");
    check (value ("chain3_on") > 0.5f, "Chain 3 On");
    check (std::abs (value ("chain3_echo") - 40.0f) < 0.5f, "Chain 3 Echo");
    check ((int) value ("env_length") == 3, "Envelope Length");
    check ((int) value ("source") == 1, "Source");
}

//==============================================================================
/** Feeds the processor a few kicks so the view has a hit to draw, then renders the editor. */
int snapshot (const juce::File& file, int preset)
{
    SimpleRumbleAudioProcessor p;
    prepare (p);

    if (preset > 0)
        p.setCurrentProgram (preset);

    const auto beat = (int) beatSamples();
    juce::AudioBuffer<float> buffer (2, 512);

    for (int pos = 0; pos < 3 * beat; pos += 512)
    {
        juce::MidiBuffer midi;

        for (int k = 0; k < 3; ++k)
            if (k * beat >= pos && k * beat < pos + 512)
                midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 127), k * beat - pos);

        buffer.clear();
        p.processBlock (buffer, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());

    if (auto* e = dynamic_cast<SimpleRumbleAudioProcessorEditor*> (editor.get()))
        e->refresh();

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat png;

    if (! out.openedOk() || ! png.writeImageToStream (image, out))
    {
        std::cout << "could not write " << file.getFullPathName() << std::endl;
        return 1;
    }

    std::cout << "wrote " << file.getFullPathName() << std::endl;
    return 0;
}

/** Prints the levels each preset makes, for balancing the defaults. */
int levels()
{
    SimpleRumbleAudioProcessor p;
    prepare (p);
    const auto beat = (int) beatSamples();

    for (int i = 0; i < Presets::count(); ++i)
    {
        p.setCurrentProgram (i);
        auto s = p.readSettings();
        s.source = RumbleEngine::sourceSynth;
        s.clip = false;

        auto measure = [&] (const Settings& settings)
        {
            auto& engine = freshEngine();
            const auto out = render (engine, settings, 4 * beat, { { 0 }, { beat }, { 2 * beat }, { 3 * beat } });
            return std::pair<float, float> { db (peak (out, 3 * beat, beat)), db (rms (out, 3 * beat, beat)) };
        };

        auto punchOnly = s;
        punchOnly.rumbleDb = -48.0f;
        auto rumbleOnly = s;
        rumbleOnly.punchDb = -48.0f;

        const auto all = measure (s);
        const auto pu = measure (punchOnly);
        const auto ru = measure (rumbleOnly);

        std::cout << juce::String (Presets::name (i)).paddedRight (' ', 16)
                  << "  all peak " << juce::String (all.first, 1).paddedLeft (' ', 6) << " rms " << juce::String (all.second, 1).paddedLeft (' ', 6)
                  << "   punch peak " << juce::String (pu.first, 1).paddedLeft (' ', 6) << " rms " << juce::String (pu.second, 1).paddedLeft (' ', 6)
                  << "   rumble peak " << juce::String (ru.first, 1).paddedLeft (' ', 6) << " rms " << juce::String (ru.second, 1).paddedLeft (' ', 6)
                  << std::endl;
    }

    return 0;
}

} // namespace

//==============================================================================
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;

    if (argc >= 3 && juce::String (argv[1]) == "--snapshot")
        return snapshot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]),
                         argc >= 4 ? juce::String (argv[3]).getIntValue() : 0);

    if (argc == 2 && juce::String (argv[1]) == "--levels")
        return levels();

    testSilenceWithoutNotes();
    testKickPitch();
    testKickDecay();
    testClickIsAudible();
    testVelocity();
    testRetriggerDoesNotClick();
    testEnvelopeShape();
    testRumbleFollowsEnvelope();
    testChainsAddUp();
    testCeiling();
    testInputPassesThrough();
    testInputDetection();
    testBlockSizeIndependence();
    testExtremesStayFinite();
    testScope();
    testLoopRender();

    testProcessor();
    testKickOutput();
    testPresets();
    testStateRoundTrip();

    std::cout << std::endl << (failures == 0 ? "All tests passed." : juce::String (failures) + " test(s) FAILED.")
              << std::endl;

    return failures == 0 ? 0 : 1;
}
