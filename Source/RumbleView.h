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

#include <juce_gui_basics/juce_gui_basics.h>

/** Colours shared by the views and the editor. Functions, not namespace-scope objects:
    copying another file's statics at static-init time breaks in the plugin DLL. */
namespace Palette
{
    inline juce::Colour background()  { return juce::Colour (0xff15181b); }
    inline juce::Colour panel()       { return juce::Colour (0xff23282d); }
    inline juce::Colour well()        { return juce::Colour (0xff0e1113); }
    inline juce::Colour grid()        { return juce::Colour (0xff2c3238); }
    inline juce::Colour accent()      { return juce::Colour (0xffe8b04a); }
    inline juce::Colour punch()       { return juce::Colour (0xff4fb8e8); }
    inline juce::Colour rumble()      { return juce::Colour (0xffe8645a); }
    inline juce::Colour neutral()     { return juce::Colour (0xff8fa3b3); }
    inline juce::Colour textDim()     { return juce::Colour (0xff9aa4ad); }
}

//==============================================================================
/** The last hit, one envelope length wide: Punch and Rumble as oscilloscope traces, with
    the rumble envelope drawn over them from the current settings. */
class RumbleView final : public juce::Component
{
public:
    RumbleView() = default;

    /** Message thread, from the editor's timer. */
    void update (RumbleEngine& engine, const RumbleEngine::Settings&, bool showPunch);

    void paint (juce::Graphics&) override;

    /** Exposed for the snapshot test. */
    const RumbleEngine::Scope& getScope() const noexcept   { return scope; }

private:
    void drawTrace (juce::Graphics&, juce::Rectangle<float>, const std::vector<float>&, juce::Colour, float scale) const;

    RumbleEngine::Scope scope;
    RumbleEngine::Settings settings;
    bool punchVisible = true;
    double bpm = 128.0;
};
