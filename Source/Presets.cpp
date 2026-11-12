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

#include "Presets.h"

#include <initializer_list>
#include <iterator>
#include <utility>

namespace
{
    struct Preset
    {
        const char* name;
        std::initializer_list<std::pair<const char*, float>> values;   // real units
    };

    // Values are in the parameters' own units: Hz, ms, dB, %, semitones, or a choice
    // index. Anything not listed goes back to its default.
    const Preset presets[] = {
        { "Init", {} },

        { "Warm Room", {
            { "chain1_space", 40.0f }, { "chain1_drive", 9.0f }, { "chain1_tone", 140.0f },
            { "env_rise", 45.0f }, { "env_curve", 30.0f } } },

        { "Hard Techno", {
            { "kick_sweep", 44.0f }, { "kick_sweep_time", 30.0f }, { "kick_click", 55.0f },
            { "kick_drive", 14.0f }, { "kick_decay", 280.0f },
            { "chain1_drive", 24.0f }, { "chain1_tone", 200.0f },
            { "chain2_on", 1.0f }, { "chain2_level", -6.0f },
            { "env_curve", 70.0f }, { "env_rise", 45.0f }, { "proc_drive", 4.0f }, { "gain", 2.0f } } },

        { "Deep Rolling", {
            { "kick_tune", 44.0f }, { "kick_decay", 500.0f }, { "kick_click", 15.0f },
            { "chain1_space", 80.0f }, { "chain1_echo", 40.0f }, { "chain1_tone", 110.0f },
            { "env_rise", 80.0f }, { "env_curve", -20.0f }, { "rumble", 2.0f } } },

        { "Dub Chamber", {
            { "chain1_space", 70.0f }, { "chain1_echo", 65.0f }, { "chain1_tone", 150.0f },
            { "chain2_on", 1.0f }, { "chain2_echo", 50.0f }, { "chain2_tone", 260.0f }, { "chain2_level", -8.0f },
            { "env_delay", 10.0f }, { "env_rise", 70.0f }, { "width", 140.0f } } },

        { "Industrial", {
            { "kick_drive", 20.0f }, { "kick_click", 70.0f }, { "kick_hold", 40.0f },
            { "chain1_drive", 30.0f }, { "chain1_tone", 260.0f }, { "chain1_level", -6.0f },
            { "chain3_on", 1.0f }, { "chain3_drive", 34.0f }, { "chain3_level", -10.0f },
            { "proc_drive", 8.0f }, { "lowpass", 7000.0f }, { "gain", 3.0f } } },

        { "Offbeat Pump", {
            { "env_delay", 25.0f }, { "env_rise", 45.0f }, { "env_curve", 80.0f }, { "env_release", 12.0f },
            { "chain1_space", 65.0f }, { "rumble", 3.0f } } },

        { "Slow Bloom", {
            { "env_delay", 0.0f }, { "env_rise", 90.0f }, { "env_curve", -40.0f }, { "env_release", 3.0f },
            { "chain1_space", 95.0f }, { "chain1_tone", 120.0f }, { "kick_decay", 450.0f }, { "rumble", 4.0f } } },

        { "Wide Tail", {
            { "chain1_space", 75.0f }, { "chain2_on", 1.0f }, { "width", 170.0f }, { "mono", 160.0f } } },

        { "Kick In Rumble", {
            { "source", 1.0f }, { "chain1_space", 60.0f }, { "chain1_drive", 15.0f } } },
    };
}

int Presets::count()
{
    return (int) std::size (presets);
}

juce::String Presets::name (int index)
{
    return juce::isPositiveAndBelow (index, count()) ? presets[index].name : "";
}

void Presets::apply (juce::AudioProcessorValueTreeState& apvts, int index)
{
    if (! juce::isPositiveAndBelow (index, count()))
        return;

    const auto& preset = presets[index];

    for (auto* p : apvts.processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);

        if (ranged == nullptr)
            continue;

        auto normalised = ranged->getDefaultValue();

        for (const auto& [id, real] : preset.values)
            if (ranged->getParameterID() == id)
                normalised = ranged->convertTo0to1 (real);

        ranged->beginChangeGesture();
        ranged->setValueNotifyingHost (normalised);
        ranged->endChangeGesture();
    }
}
