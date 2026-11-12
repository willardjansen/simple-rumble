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

#include "LoopRender.h"

#include <cmath>
#include <memory>
#include <vector>

juce::AudioBuffer<float> LoopRender::renderBar (RumbleEngine::Settings s, double sampleRate)
{
    s.source = RumbleEngine::sourceSynth;

    const auto beat = 60.0 / juce::jlimit (20.0, 999.0, s.bpm) * sampleRate;
    const auto barLength = (int) std::round (4.0 * beat);
    constexpr int block = 512;

    auto engine = std::make_unique<RumbleEngine>();
    engine->prepare (sampleRate, block);

    juce::AudioBuffer<float> all (2, 2 * barLength);
    all.clear();

    // Eight kicks: a bar of run-in, then the bar that is kept. Note 36 (C1) at full
    // velocity; Key Track users get C1.
    std::vector<int> positions, notes;
    std::vector<float> velocities;

    for (int k = 0; k < 8; ++k)
    {
        positions.push_back ((int) std::round (k * beat));
        notes.push_back (36);
        velocities.push_back (1.0f);
    }

    for (int start = 0; start < all.getNumSamples(); start += block)
    {
        const auto n = juce::jmin (block, all.getNumSamples() - start);
        juce::AudioBuffer<float> view (all.getArrayOfWritePointers(), 2, start, n);

        std::vector<int> pos, nts;
        std::vector<float> vel;

        for (size_t k = 0; k < positions.size(); ++k)
        {
            if (positions[k] >= start && positions[k] < start + n)
            {
                pos.push_back (positions[k] - start);
                nts.push_back (notes[k]);
                vel.push_back (velocities[k]);
            }
        }

        engine->process (view, nullptr, pos.data(), nts.data(), vel.data(), (int) pos.size(), s);
    }

    juce::AudioBuffer<float> bar (2, barLength);

    for (int ch = 0; ch < 2; ++ch)
        bar.copyFrom (ch, 0, all, ch, barLength, barLength);

    return bar;
}

juce::File LoopRender::writeBar (const RumbleEngine::Settings& s, double sampleRate, const juce::String& presetName)
{
    const auto bar = renderBar (s, sampleRate);

    auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Simple Rumble");
    folder.createDirectory();

    const auto bpmText = juce::String (s.bpm, std::abs (s.bpm - std::round (s.bpm)) < 0.01 ? 0 : 1);
    const auto name = juce::File::createLegalFileName ("Simple Rumble " + presetName + " " + bpmText + " BPM.wav");
    auto file = folder.getChildFile (name);
    file.deleteFile();

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());

    if (stream == nullptr)
        return {};

    auto writer = wav.createWriterFor (stream,
                                       juce::AudioFormatWriterOptions{}.withSampleRate (sampleRate)
                                                                      .withNumChannels (2)
                                                                      .withBitsPerSample (24));

    if (writer == nullptr)
        return {};

    if (! writer->writeFromAudioSampleBuffer (bar, 0, bar.getNumSamples()))
        return {};

    writer.reset();
    return file;
}
