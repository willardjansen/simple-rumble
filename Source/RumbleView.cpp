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

#include "RumbleView.h"

#include <cmath>

void RumbleView::update (RumbleEngine& engine, const RumbleEngine::Settings& s, bool showPunch)
{
    auto changed = engine.copyScope (scope);

    // Only what the drawing uses counts as a change.
    const auto envChanged = s.lengthIndex != settings.lengthIndex || s.envDelay != settings.envDelay
                         || s.envRise != settings.envRise || s.envCurve != settings.envCurve
                         || s.envRelease != settings.envRelease || s.envDepth != settings.envDepth
                         || std::abs (s.bpm - bpm) > 0.01 || showPunch != punchVisible;

    if (envChanged)
    {
        settings = s;
        bpm = s.bpm;
        punchVisible = showPunch;
        changed = true;
    }

    if (changed)
        repaint();
}

void RumbleView::drawTrace (juce::Graphics& g, juce::Rectangle<float> area, const std::vector<float>& data,
                            juce::Colour colour, float scale) const
{
    if (data.empty())
        return;

    // Min/max per pixel column, filled: reads as an oscilloscope at any zoom.
    const auto width = juce::jmax (1, (int) area.getWidth());
    const auto perPixel = (double) data.size() / width;
    const auto mid = area.getCentreY();
    const auto half = area.getHeight() * 0.5f;

    juce::Path fill;
    juce::Array<juce::Point<float>> lower;

    for (int x = 0; x < width; ++x)
    {
        const auto from = (size_t) (x * perPixel);
        const auto to = juce::jmin (data.size(), (size_t) ((x + 1) * perPixel) + 1);
        auto lo = 0.0f, hi = 0.0f;

        for (auto i = from; i < to; ++i)
        {
            lo = juce::jmin (lo, data[i]);
            hi = juce::jmax (hi, data[i]);
        }

        const auto px = area.getX() + (float) x;
        const auto top = mid - juce::jlimit (-1.0f, 1.0f, hi * scale) * half;
        const auto bottom = mid - juce::jlimit (-1.0f, 1.0f, lo * scale) * half;

        if (x == 0)
            fill.startNewSubPath (px, top);
        else
            fill.lineTo (px, top);

        lower.add ({ px, bottom });
    }

    for (int i = lower.size(); --i >= 0;)
        fill.lineTo (lower[i]);

    fill.closeSubPath();

    g.setColour (colour.withAlpha (0.55f));
    g.fillPath (fill);
    g.setColour (colour);
    g.strokePath (fill, juce::PathStrokeType (0.8f));
}

void RumbleView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (Palette::well());
    g.fillRoundedRectangle (bounds, 6.0f);

    auto area = bounds.reduced (10.0f, 8.0f);
    auto legend = area.removeFromTop (16.0f);
    auto axis = area.removeFromBottom (14.0f);

    // ---------------------------------------------------------------- legend
    g.setFont (juce::FontOptions (12.0f));

    auto key = [&g, &legend] (const juce::String& text, juce::Colour c)
    {
        g.setColour (c);
        g.fillRoundedRectangle (legend.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 10.0f), 2.0f);
        legend.removeFromLeft (5.0f);
        g.setColour (Palette::textDim());
        g.drawText (text, legend.removeFromLeft (60.0f), juce::Justification::centredLeft);
    };

    if (punchVisible)
        key ("Punch", Palette::punch());

    key ("Rumble", Palette::rumble());
    key ("Envelope", Palette::accent());

    const auto lengthName = juce::StringArray { "1/16", "1/8", "1/4", "1/2", "1 bar" }[settings.lengthIndex];
    g.setColour (Palette::textDim());
    g.drawText ("Last hit: " + lengthName + " at " + juce::String (bpm, 1) + " BPM", legend,
                juce::Justification::centredRight);

    // ---------------------------------------------------------------- grid
    g.setColour (Palette::grid());
    g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());

    for (int q = 1; q < 4; ++q)
    {
        const auto x = area.getX() + area.getWidth() * (float) q / 4.0f;
        g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
    }

    g.setColour (Palette::textDim().withAlpha (0.7f));
    g.setFont (juce::FontOptions (11.0f));

    for (int q = 0; q <= 4; ++q)
    {
        const auto x = axis.getX() + axis.getWidth() * (float) q / 4.0f + (q == 0 ? 20.0f : 0.0f);
        const auto text = q == 0 ? juce::String ("hit") : juce::String (q) + "/4";
        g.drawText (text, juce::Rectangle<float> (x - 20.0f, axis.getY(), 40.0f, axis.getHeight()),
                    q == 0 ? juce::Justification::centredLeft : juce::Justification::centred);
    }

    // ---------------------------------------------------------------- traces
    // Scaled together so their balance reads true; the louder of the two fills the view.
    auto peak = 1.0e-4f;

    for (const auto* d : { &scope.punch, &scope.rumble })
        for (auto x : *d)
            peak = juce::jmax (peak, std::abs (x));

    const auto scale = 0.95f / peak;

    if (scope.punch.empty())
    {
        g.setColour (Palette::textDim());
        g.setFont (juce::FontOptions (14.0f));
        g.drawText ("Play a note (or send a kick to Kick In) to see the hit", area, juce::Justification::centred);
    }
    else
    {
        drawTrace (g, area, scope.rumble, Palette::rumble(), scale);

        if (punchVisible)
            drawTrace (g, area, scope.punch, Palette::punch(), scale);
    }

    // ---------------------------------------------------------------- envelope
    juce::Path env;
    const auto steps = juce::jmax (2, (int) area.getWidth());

    for (int i = 0; i <= steps; ++i)
    {
        const auto phase = (float) i / (float) steps;
        const auto gain = 1.0f - settings.envDepth * (1.0f - RumbleEngine::envelopeShape (settings, phase));
        const auto x = area.getX() + area.getWidth() * phase;
        const auto y = area.getBottom() - gain * area.getHeight();

        if (i == 0)
            env.startNewSubPath (x, y);
        else
            env.lineTo (x, y);
    }

    g.setColour (Palette::accent());
    g.strokePath (env, juce::PathStrokeType (2.0f));
}
