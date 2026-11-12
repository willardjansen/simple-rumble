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

#include <juce_audio_formats/juce_audio_formats.h>

/** Offline renders for dragging into the DAW. Message thread; uses a private engine. */
namespace LoopRender
{
    /** One bar of four-on-the-floor kicks at the settings' tempo, rendered after a bar of
        run-in so the rumble from the previous bar is already there: the bar loops
        seamlessly. Always the synth kick, whatever the Source is. */
    juce::AudioBuffer<float> renderBar (RumbleEngine::Settings, double sampleRate);

    /** Renders the bar and writes it as a 24-bit WAV in the temp folder, named after the
        preset and tempo. Returns the file, or an invalid File on failure. */
    juce::File writeBar (const RumbleEngine::Settings&, double sampleRate, const juce::String& presetName);
}
