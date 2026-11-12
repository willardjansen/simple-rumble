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

#include "PluginProcessor.h"
#include "RumbleView.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <memory>
#include <vector>

//==============================================================================
/** Drag it into the DAW: renders one loopable bar of kick + rumble to a WAV first.
    Drawn as a draggable item (grip, dashed edge, hand cursor) rather than a button, and a
    plain click explains itself in a bubble, since clicking alone does nothing. */
class DragLoopButton final : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    explicit DragLoopButton (SimpleRumbleAudioProcessor&);

    /** Message thread: repaints when the tempo shown on it changes. */
    void update();

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override   { repaint(); }
    void mouseExit (const juce::MouseEvent&) override    { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void showHint();

    SimpleRumbleAudioProcessor& processor;
    bool dragging = false, dragged = false;
    double shownBpm = 0.0;
    std::unique_ptr<juce::BubbleMessageComponent> hint;
};

//==============================================================================
class SimpleRumbleAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                               private juce::Timer
{
public:
    explicit SimpleRumbleAudioProcessorEditor (SimpleRumbleAudioProcessor&);
    ~SimpleRumbleAudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** For the snapshot test: pulls the latest hit into the view now. */
    void refresh()                                         { timerCallback(); }

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label caption;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<ButtonAttachment> attachment;
    };

    Knob& addKnob (const juce::String& paramId, const juce::String& caption,
                   juce::Colour, const juce::String& tooltip);
    void addToggle (Toggle&, const juce::String& paramId, const juce::String& text, const juce::String& tooltip);

    static void placeKnob (Knob&, juce::Rectangle<int>);
    void placeGrid (const std::vector<Knob*>&, juce::Rectangle<int> panel, int columns);

    void timerCallback() override;

    SimpleRumbleAudioProcessor& processor;

    RumbleView view;
    DragLoopButton dragButton { processor };

    juce::ComboBox presetBox, sourceBox, lengthBox;
    juce::Label lengthCaption;
    std::unique_ptr<ComboAttachment> sourceAttachment, lengthAttachment;
    juce::Label status;

    std::vector<Knob*> kickKnobs;
    Toggle keyTrack;

    std::array<std::vector<Knob*>, RumbleEngine::numChains> chainKnobs;
    std::array<Toggle, RumbleEngine::numChains> chainOn;

    std::vector<Knob*> envKnobs, blendKnobs, procKnobs, ceilingKnobs;
    Toggle clipToggle;

    std::vector<std::unique_ptr<Knob>> knobs;

    juce::Rectangle<int> kickPanel, envPanel, blendPanel, procPanel, ceilingPanel, grMeter;
    std::array<juce::Rectangle<int>, RumbleEngine::numChains> chainPanels;

    float grDb = 0.0f;
    int lastTriggerCount = 0;
    int flash = 0;

    juce::TooltipWindow tooltips { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimpleRumbleAudioProcessorEditor)
};
