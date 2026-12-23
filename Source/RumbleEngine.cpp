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

#include "RumbleEngine.h"

#include <cmath>

//==============================================================================
void RumbleDsp::LowPass::setCutoff (double sampleRate, float hz, float q) noexcept
{
    const auto fc = juce::jlimit (10.0, sampleRate * 0.45, (double) hz);
    g = (float) std::tan (juce::MathConstants<double>::pi * fc / sampleRate);
    k = 1.0f / q;
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

float RumbleDsp::LowPass::process (float x) noexcept
{
    const auto v3 = x - s2;
    const auto v1 = a1 * s1 + a2 * v3;
    const auto v2 = s2 + a2 * s1 + a3 * v3;
    s1 = 2.0f * v1 - s1;
    s2 = 2.0f * v2 - s2;
    return v2;
}

float RumbleDsp::LowPass::processHighPass (float x) noexcept
{
    const auto v3 = x - s2;
    const auto v1 = a1 * s1 + a2 * v3;
    const auto v2 = s2 + a2 * s1 + a3 * v3;
    s1 = 2.0f * v1 - s1;
    s2 = 2.0f * v2 - s2;
    return x - k * v1 - v2;
}

void RumbleDsp::OnePole::setCutoff (double sampleRate, float hz) noexcept
{
    a = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / sampleRate));
}

float RumbleDsp::drive (float x, float driveDb, float gain) noexcept
{
    if (driveDb <= 0.0f)
        return x;

    const auto wet = std::tanh (gain * x) / std::tanh (gain);
    const auto mix = juce::jmin (1.0f, driveDb / 3.0f);
    return x + mix * (wet - x);
}

//==============================================================================
namespace
{
    constexpr float offDb = -47.9f;

    float levelToGain (float db) noexcept
    {
        return db <= offDb ? 0.0f : juce::Decibels::decibelsToGain (db);
    }

    // Butterworth 4th order as two cascaded 2-pole sections.
    constexpr float q1 = 0.5412f, q2 = 1.3066f;

    // A chain at 0 dB sits about 9 dB under the default kick: room to push, never louder
    // than the kick out of the box.
    constexpr float chainTrim = 0.35f;
}

double RumbleEngine::lengthInBeats (int index) noexcept
{
    static constexpr double beats[numLengths] = { 0.25, 0.5, 1.0, 2.0, 4.0 };
    return beats[juce::jlimit (0, numLengths - 1, index)];
}

double RumbleEngine::lengthSamples (const Settings& s, double sampleRate) noexcept
{
    const auto bpm = juce::jlimit (20.0, 999.0, s.bpm);
    return juce::jmax (16.0, lengthInBeats (s.lengthIndex) * 60.0 / bpm * sampleRate);
}

float RumbleEngine::envelopeShape (const Settings& s, float phase) noexcept
{
    const auto p = juce::jlimit (0.0f, 1.0f, phase);

    if (p < s.envDelay)
        return 0.0f;

    const auto x = juce::jlimit (0.0f, 1.0f, (p - s.envDelay) / juce::jmax (1.0e-4f, s.envRise));
    const auto c = juce::jlimit (-1.0f, 1.0f, s.envCurve);

    auto y = c >= 0.0f ? 1.0f - std::pow (1.0f - x, 1.0f + 3.0f * c)
                       : std::pow (x, 1.0f - 3.0f * c);

    if (s.envRelease > 0.0f && p > 1.0f - s.envRelease)
        y *= (1.0f - p) / s.envRelease;

    return y;
}

//==============================================================================
void RumbleEngine::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    maxBlock = juce::jmax (1, maxBlockSize);

    for (auto* v : { &kickMono, &punchL, &punchR, &rumL, &rumR, &chainL, &chainR, &envGain })
        v->assign ((size_t) maxBlock, 0.0f);

    hitAt.assign ((size_t) maxBlock, 0);

    for (auto& c : chains)
    {
        c.reverb.setSampleRate (sr);
        c.echo.assign ((size_t) std::ceil (sr * 2.0) + 4, 0.0f);
    }

    const auto scopeCapacity = (size_t) std::ceil (scopeSeconds * sr);

    {
        const juce::SpinLock::ScopedLockType lock (scopeLock);

        for (auto* v : { &scopeWritePunch, &scopeWriteRumble, &scopePubPunch, &scopePubRumble })
            v->assign (scopeCapacity, 0.0f);

        scopePubLength = 0;
    }

    for (auto& t : tilt)
        t.setCutoff (sr, 300.0f);

    reset();
}

void RumbleEngine::reset()
{
    voice = {};
    fading = {};
    envSamples = 0.0;
    envSmoothed = 0.0f;
    envStarted = false;
    detFast = detSlow = 0.0f;
    detHoldoff = 0;
    punchGain = rumbleGain = -1.0f;   // snap to the first block's values

    for (auto& c : chains)
    {
        c.reverb.reset();
        std::fill (c.echo.begin(), c.echo.end(), 0.0f);
        c.echoWrite = 0;

        for (auto& f : c.lp)
            f.reset();

        c.onGain = -1.0f;
        c.levelGain = -1.0f;
    }

    for (auto& t : tilt)     t.reset();
    for (auto& f : sideHigh) f.reset();
    for (auto& f : procLp)   f.reset();

    scopePos = -1;
}

float RumbleEngine::takeGainReductionDb() noexcept
{
    return grPeakDb.exchange (0.0f);
}

bool RumbleEngine::copyScope (Scope& dest)
{
    const juce::SpinLock::ScopedLockType lock (scopeLock);
    const auto serial = scopeSerial.load();

    if (serial == dest.serial || scopePubLength <= 0)
        return false;

    dest.punch.assign (scopePubPunch.begin(), scopePubPunch.begin() + scopePubLength);
    dest.rumble.assign (scopePubRumble.begin(), scopePubRumble.begin() + scopePubLength);
    dest.sampleRate = sr;
    dest.serial = serial;
    return true;
}

//==============================================================================
void RumbleEngine::startVoice (int note, float velocity, const Settings& s) noexcept
{
    // The old hit fades out over 3 ms instead of being cut, which would click.
    if (voice.active)
    {
        fading = voice;
        fading.fade = 1.0f;
        fading.fadeStep = (float) (1.0 / (0.003 * sr));
    }

    const auto noise = voice.noise;
    voice = {};
    voice.active = true;
    voice.noise = noise == 0 ? 1u : noise;
    voice.baseHz = s.keyTrack ? s.tuneHz * std::exp2 ((float) (note - 36) / 12.0f) : s.tuneHz;
    voice.gain = 1.0f - juce::jlimit (0.0f, 1.0f, s.velocity) * (1.0f - juce::jlimit (0.0f, 1.0f, velocity));
}

float RumbleEngine::renderVoice (Voice& v, const Settings& s, float& clickOut) noexcept
{
    if (! v.active)
        return 0.0f;

    const auto tSec = v.t / sr;

    // Pitch: starts sweepSt semitones up and falls exponentially onto the base pitch.
    const auto sweep = s.sweepSt / 12.0 * std::exp (-tSec * 1000.0 / juce::jmax (0.5, (double) s.sweepMs));
    const auto hz = v.baseHz * std::exp2 (sweep);

    const auto osc = (float) std::sin (juce::MathConstants<double>::twoPi * v.phase);
    v.phase += hz / sr;
    v.phase -= std::floor (v.phase);

    // Amplitude: 0.3 ms attack, hold, exponential decay to -60 dB over decayMs.
    const auto attack = juce::jmin (1.0, v.t / (0.0003 * sr));
    const auto holdSamples = s.holdMs * 0.001 * sr;
    auto amp = attack;

    if (v.t > holdSamples)
        amp *= std::exp (-6.9078 * (v.t - holdSamples) / juce::jmax (1.0, s.decayMs * 0.001 * sr));

    // Click: a tonal tick (3.5 kHz falling to 1.2 kHz) plus a burst of high-passed noise,
    // a few ms long. Returned separately: it goes in after the kick drive, which would
    // otherwise flatten it under a kick that is already at full level.
    auto click = 0.0f;

    if (s.click > 0.0f && tSec < 0.03)
    {
        const auto tickHz = 1200.0 + 2300.0 * std::exp (-tSec / 0.002);
        const auto tick = (float) std::sin (juce::MathConstants<double>::twoPi * v.clickPhase)
                        * (float) std::exp (-tSec / 0.003);
        v.clickPhase += tickHz / sr;
        v.clickPhase -= std::floor (v.clickPhase);

        v.noise = v.noise * 1664525u + 1013904223u;
        const auto n = (float) (v.noise >> 8) * (1.0f / 8388608.0f) - 1.0f;
        v.clickHp += 0.3f * (n - v.clickHp);
        const auto hiss = (n - v.clickHp) * (float) std::exp (-tSec / 0.004);

        click = s.click * (1.4f * tick + 1.0f * hiss);
    }

    auto y = (float) amp * osc * v.gain;
    click *= v.gain;

    if (v.fadeStep > 0.0f)
    {
        y *= v.fade;
        click *= v.fade;
        v.fade -= v.fadeStep;

        if (v.fade <= 0.0f)
            v.active = false;
    }

    v.t += 1.0;

    if (amp < 1.0e-5 && v.t > holdSamples)
        v.active = false;

    clickOut += click;
    return y;
}

void RumbleEngine::startEnvelope() noexcept
{
    envSamples = 0.0;
    envStarted = true;
    triggerCount.fetch_add (1, std::memory_order_relaxed);
}

bool RumbleEngine::detectOnset (float x) noexcept
{
    // Fast and slow followers; a hit is the fast one jumping well above the slow one.
    const auto a = std::abs (x);
    const auto fastAtt = (float) (1.0 - std::exp (-1.0 / (0.0005 * sr)));
    const auto fastRel = (float) (1.0 - std::exp (-1.0 / (0.010 * sr)));
    const auto slowAtt = (float) (1.0 - std::exp (-1.0 / (0.030 * sr)));
    const auto slowRel = (float) (1.0 - std::exp (-1.0 / (0.150 * sr)));

    detFast += (a > detFast ? fastAtt : fastRel) * (a - detFast);
    detSlow += (a > detSlow ? slowAtt : slowRel) * (a - detSlow);

    if (detHoldoff > 0)
    {
        --detHoldoff;
        return false;
    }

    if (detFast > 0.003f && detFast > 2.5f * detSlow + 1.0e-4f)
    {
        detHoldoff = (int) (0.080 * sr);
        return true;
    }

    return false;
}

//==============================================================================
void RumbleEngine::processChain (ChainState& c, const Chain& p, const float* kick, float* outL, float* outR,
                                 int n, double bpm) noexcept
{
    const auto smooth = (float) (1.0 - std::exp (-1.0 / (0.005 * sr)));
    const auto onTarget = p.on ? 1.0f : 0.0f;
    const auto levelTarget = levelToGain (p.levelDb) * chainTrim;

    if (c.onGain < 0.0f)
    {
        c.onGain = onTarget;
        c.levelGain = levelTarget;
    }

    // Off and faded out: nothing to do. Coming back on starts from a clean state.
    if (onTarget == 0.0f && c.onGain < 1.0e-4f)
    {
        c.onGain = 0.0f;
        return;
    }

    if (c.onGain == 0.0f)
    {
        c.reverb.reset();
        std::fill (c.echo.begin(), c.echo.end(), 0.0f);

        for (auto& f : c.lp)
            f.reset();
    }

    // Echo: a tempo-synced 1/16 delay with feedback, feeding the reverb.
    const auto ringSize = (int) c.echo.size();
    const auto delay = juce::jlimit (1.0, (double) ringSize - 3.0, 60.0 / juce::jlimit (20.0, 999.0, bpm) / 4.0 * sr);
    const auto feedback = 0.85f * juce::jlimit (0.0f, 1.0f, p.echo);

    for (int i = 0; i < n; ++i)
    {
        auto readPos = (double) c.echoWrite - delay;

        if (readPos < 0.0)
            readPos += ringSize;

        const auto i0 = (int) readPos;
        const auto frac = (float) (readPos - i0);
        const auto delayed = c.echo[(size_t) i0] + frac * (c.echo[(size_t) ((i0 + 1) % ringSize)] - c.echo[(size_t) i0]);
        const auto y = kick[i] + feedback * delayed;

        c.echo[(size_t) c.echoWrite] = y;
        c.echoWrite = (c.echoWrite + 1) % ringSize;
        chainL[(size_t) i] = chainR[(size_t) i] = y;
    }

    // Reverb, wet only.
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.3f + 0.69f * juce::jlimit (0.0f, 1.0f, p.space);
    rp.damping = 0.45f;
    rp.wetLevel = 1.0f;
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    c.reverb.setParameters (rp);
    c.reverb.processStereo (chainL.data(), chainR.data(), n);

    // Drive, then a steep low-pass that keeps the drive's weight and loses its fizz.
    const auto driveGain = juce::Decibels::decibelsToGain (p.driveDb);
    c.lp[0].setCutoff (sr, p.toneHz, q1);
    c.lp[1].setCutoff (sr, p.toneHz, q2);
    c.lp[2].setCutoff (sr, p.toneHz, q1);
    c.lp[3].setCutoff (sr, p.toneHz, q2);

    for (int i = 0; i < n; ++i)
    {
        c.onGain += smooth * (onTarget - c.onGain);
        c.levelGain += smooth * (levelTarget - c.levelGain);
        const auto g = c.onGain * c.levelGain;

        const auto l = c.lp[1].process (c.lp[0].process (RumbleDsp::drive (chainL[(size_t) i], p.driveDb, driveGain)));
        const auto r = c.lp[3].process (c.lp[2].process (RumbleDsp::drive (chainR[(size_t) i], p.driveDb, driveGain)));

        outL[i] += g * l;
        outR[i] += g * r;
    }
}

//==============================================================================
void RumbleEngine::process (juce::AudioBuffer<float>& out, const juce::AudioBuffer<float>* kickIn,
                            const int* notePositions, const int* notes, const float* velocities, int numNotes,
                            const Settings& s, juce::AudioBuffer<float>* kickOut)
{
    const auto total = out.getNumSamples();
    int nextNote = 0;

    for (int start = 0; start < total; start += maxBlock)
        processRange (out, start, juce::jmin (maxBlock, total - start), kickIn,
                      notePositions, notes, velocities, numNotes, nextNote, s, kickOut);
}

void RumbleEngine::processRange (juce::AudioBuffer<float>& out, int start, int n,
                                 const juce::AudioBuffer<float>* kickIn,
                                 const int* notePositions, const int* notes, const float* velocities,
                                 int numNotes, int& nextNote, const Settings& s,
                                 juce::AudioBuffer<float>* kickOut)
{
    const auto len = lengthSamples (s, sr);
    const auto envA = (float) (1.0 - std::exp (-1.0 / (0.0007 * sr)));
    const auto levelA = (float) (1.0 - std::exp (-1.0 / (0.005 * sr)));
    const auto kickDriveGain = juce::Decibels::decibelsToGain (s.kickDriveDb);
    const auto useInput = s.source == sourceInput;
    const auto hasInput = useInput && kickIn != nullptr && kickIn->getNumChannels() > 0;

    // ---------------------------------------------------------------- kick, envelope
    for (int i = 0; i < n; ++i)
    {
        const auto idx = start + i;
        hitAt[(size_t) i] = 0;

        while (nextNote < numNotes && notePositions[nextNote] <= idx)
        {
            if (! useInput)
                startVoice (notes[nextNote], velocities[nextNote], s);

            // A note during the detector's hold-off is the same hit: don't restart twice.
            if (! useInput || detHoldoff == 0)
            {
                startEnvelope();
                hitAt[(size_t) i] = 1;

                if (useInput)
                    detHoldoff = (int) (0.080 * sr);
            }

            ++nextNote;
        }

        if (useInput)
        {
            auto l = 0.0f, r = 0.0f;

            if (hasInput)
            {
                l = kickIn->getSample (0, idx);
                r = kickIn->getNumChannels() > 1 ? kickIn->getSample (1, idx) : l;
            }

            const auto mono = 0.5f * (l + r);

            if (detectOnset (mono))
            {
                startEnvelope();
                hitAt[(size_t) i] = 1;
            }

            kickMono[(size_t) i] = mono;
            punchL[(size_t) i] = l;
            punchR[(size_t) i] = r;
        }
        else
        {
            auto click = 0.0f;
            const auto body = renderVoice (voice, s, click) + renderVoice (fading, s, click);
            const auto k = RumbleDsp::drive (body, s.kickDriveDb, kickDriveGain) + click;
            kickMono[(size_t) i] = punchL[(size_t) i] = punchR[(size_t) i] = k;
        }

        // Rumble envelope: one length after each hit, then it holds its end value.
        auto shape = 0.0f;

        if (envStarted)
        {
            shape = envelopeShape (s, (float) (envSamples / len));
            envSamples += 1.0;
        }

        const auto target = 1.0f - juce::jlimit (0.0f, 1.0f, s.envDepth) * (1.0f - shape);
        envSmoothed += envA * (target - envSmoothed);
        envGain[(size_t) i] = envSmoothed;
    }

    // ---------------------------------------------------------------- rumble chains
    std::fill (rumL.begin(), rumL.begin() + n, 0.0f);
    std::fill (rumR.begin(), rumR.begin() + n, 0.0f);

    for (int c = 0; c < numChains; ++c)
        processChain (chains[(size_t) c], s.chains[(size_t) c], kickMono.data(), rumL.data(), rumR.data(), n, s.bpm);

    // ---------------------------------------------------------------- mix, process, ceiling
    const auto punchTarget = levelToGain (s.punchDb);
    const auto rumbleTarget = levelToGain (s.rumbleDb);

    if (punchGain < 0.0f)
    {
        punchGain = punchTarget;
        rumbleGain = rumbleTarget;
    }

    const auto procDriveGain = juce::Decibels::decibelsToGain (s.procDriveDb);
    const auto tiltGain = juce::Decibels::decibelsToGain (0.5f * s.procToneDb);
    const auto tiltLow = 1.0f / tiltGain;
    const auto monoOn = s.monoHz > 20.5f;
    const auto lpOn = s.lowPassHz < 19950.0f;
    const auto outGain = juce::Decibels::decibelsToGain (s.gainDb);
    const auto ceiling = juce::Decibels::decibelsToGain (s.ceilingDb);
    const auto knee = ceiling * (1.0f - juce::jlimit (0.0f, 1.0f, s.softness));
    const auto range = ceiling - knee;

    if (monoOn)
    {
        sideHigh[0].setCutoff (sr, s.monoHz, q1);
        sideHigh[1].setCutoff (sr, s.monoHz, q2);
    }

    if (lpOn)
    {
        procLp[0].setCutoff (sr, s.lowPassHz, q1);
        procLp[1].setCutoff (sr, s.lowPassHz, q2);
        procLp[2].setCutoff (sr, s.lowPassHz, q1);
        procLp[3].setCutoff (sr, s.lowPassHz, q2);
    }

    auto worstGr = 1.0f;

    auto clipSample = [&] (float x) noexcept
    {
        x *= outGain;

        if (! s.clip)
            return x;

        const auto a = std::abs (x);

        if (a <= knee)
            return x;

        const auto y = range > 1.0e-6f ? knee + range * std::tanh ((a - knee) / range) : ceiling;
        worstGr = juce::jmin (worstGr, y / a);
        return std::copysign (y, x);
    };

    const auto stereo = out.getNumChannels() > 1;
    auto* outL = out.getWritePointer (0, start);
    auto* outR = stereo ? out.getWritePointer (1, start) : nullptr;

    const auto kickChannels = kickOut != nullptr ? kickOut->getNumChannels() : 0;
    auto* kickOutL = kickChannels > 0 ? kickOut->getWritePointer (0, start) : nullptr;
    auto* kickOutR = kickChannels > 1 ? kickOut->getWritePointer (1, start) : nullptr;

    for (int i = 0; i < n; ++i)
    {
        punchGain += levelA * (punchTarget - punchGain);
        rumbleGain += levelA * (rumbleTarget - rumbleGain);

        const auto pl = punchL[(size_t) i] * punchGain;
        const auto pr = punchR[(size_t) i] * punchGain;
        if (kickOutR != nullptr)
        {
            kickOutL[i] = pl * outGain;
            kickOutR[i] = pr * outGain;
        }
        else if (kickOutL != nullptr)
        {
            kickOutL[i] = 0.5f * (pl + pr) * outGain;
        }

        const auto rg = envGain[(size_t) i] * rumbleGain;
        const auto rl = rumL[(size_t) i] * rg;
        const auto rr = rumR[(size_t) i] * rg;

        if (hitAt[(size_t) i] != 0)
            startCapture (len);

        captureSample (0.5f * (pl + pr), 0.5f * (rl + rr));

        auto l = pl + rl;
        auto r = pr + rr;

        // Drive
        l = RumbleDsp::drive (l, s.procDriveDb, procDriveGain);
        r = RumbleDsp::drive (r, s.procDriveDb, procDriveGain);

        // Tilt: a complementary split, so 0 dB is exact.
        {
            const auto lowL = tilt[0].process (l);
            const auto lowR = tilt[1].process (r);
            l = lowL * tiltLow + (l - lowL) * tiltGain;
            r = lowR * tiltLow + (r - lowR) * tiltGain;
        }

        // Width, and mono below the Mono frequency.
        {
            const auto mid = 0.5f * (l + r);
            auto side = 0.5f * (l - r);

            if (monoOn)
                side = sideHigh[1].processHighPass (sideHigh[0].processHighPass (side));

            side *= s.width;
            l = mid + side;
            r = mid - side;
        }

        if (lpOn)
        {
            l = procLp[1].process (procLp[0].process (l));
            r = procLp[3].process (procLp[2].process (r));
        }

        l = clipSample (l);
        r = clipSample (r);

        if (stereo)
        {
            outL[i] = l;
            outR[i] = r;
        }
        else
        {
            outL[i] = 0.5f * (l + r);
        }
    }

    if (worstGr < 1.0f)
    {
        const auto db = juce::Decibels::gainToDecibels (worstGr, -60.0f);
        auto current = grPeakDb.load();

        while (db < current && ! grPeakDb.compare_exchange_weak (current, db)) {}
    }
}

//==============================================================================
void RumbleEngine::startCapture (double len) noexcept
{
    // A new hit before the last one finished: publish what there is.
    if (scopePos > 0)
        publishScope();

    scopePos = 0;
    scopeLength = juce::jmin ((int) scopeWritePunch.size(), (int) std::ceil (len));
}

void RumbleEngine::captureSample (float punch, float rumble) noexcept
{
    if (scopePos < 0)
        return;

    scopeWritePunch[(size_t) scopePos] = punch;
    scopeWriteRumble[(size_t) scopePos] = rumble;

    if (++scopePos >= scopeLength)
    {
        publishScope();
        scopePos = -1;
    }
}

void RumbleEngine::publishScope() noexcept
{
    const juce::SpinLock::ScopedTryLockType lock (scopeLock);

    if (! lock.isLocked())
        return;   // the UI is copying; this hit is skipped

    std::swap (scopeWritePunch, scopePubPunch);
    std::swap (scopeWriteRumble, scopePubRumble);
    scopePubLength = scopePos;
    scopeSerial.fetch_add (1);
}
