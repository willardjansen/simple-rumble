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

#include "PluginEditor.h"
#include "LoopRender.h"
#include "Presets.h"

namespace
{
    constexpr int knobWidth = 72;
    constexpr int knobHeight = 100;
    constexpr int headerHeight = 26;
    constexpr int gap = 10;

    juce::Colour chainColour (int chain)
    {
        // Three shades of the rumble colour, darkest last.
        return Palette::rumble().withMultipliedBrightness (1.0f - 0.12f * (float) chain);
    }
}

//==============================================================================
DragLoopButton::DragLoopButton (SimpleRumbleAudioProcessor& p) : processor (p)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void DragLoopButton::update()
{
    const auto bpm = std::round (processor.getBpm() * 10.0) / 10.0;

    if (bpm != shownBpm)
    {
        shownBpm = bpm;
        repaint();
    }
}

void DragLoopButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto over = isMouseOver();
    const auto ink = over ? juce::Colours::black : Palette::accent();

    g.setColour (over ? Palette::accent() : Palette::panel());
    g.fillRoundedRectangle (r, 5.0f);

    // A dashed edge: something to pick up, not a button to press.
    {
        juce::Path edge;
        edge.addRoundedRectangle (r, 5.0f);
        juce::Path dashed;
        const float dashes[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, edge, dashes, 2);
        g.setColour (Palette::accent());
        g.fillPath (dashed);
    }

    auto area = getLocalBounds().reduced (8, 3);

    // Grip: two columns of three dots.
    {
        auto grip = area.removeFromLeft (10).toFloat();
        g.setColour (ink);

        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 2; ++col)
                g.fillEllipse (grip.getX() + (float) col * 5.0f,
                               grip.getCentreY() - 6.0f + (float) row * 5.0f, 2.6f, 2.6f);
    }

    area.removeFromLeft (8);

    const auto bpmText = juce::String (shownBpm, std::abs (shownBpm - std::round (shownBpm)) < 0.05 ? 0 : 1);
    g.setColour (ink);
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText ("DRAG LOOP TO TRACK", area.removeFromTop (area.getHeight() / 2 + 1), juce::Justification::bottomLeft);
    g.setColour (ink.withAlpha (0.8f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (juce::String::fromUTF8 ("1 bar \xc2\xb7 ") + bpmText + " BPM \xc2\xb7 WAV", area,
                juce::Justification::topLeft);
}

void DragLoopButton::mouseDown (const juce::MouseEvent&)
{
    dragged = false;
    hint.reset();
}

void DragLoopButton::mouseUp (const juce::MouseEvent&)
{
    dragging = false;

    // A click without a drag does nothing by itself: say what to do instead.
    if (! dragged)
        showHint();
}

void DragLoopButton::showHint()
{
    auto* parent = getParentComponent();

    if (parent == nullptr)
        return;

    hint = std::make_unique<juce::BubbleMessageComponent>();
    hint->setColour (juce::BubbleComponent::backgroundColourId, Palette::panel().brighter (0.15f));
    hint->setColour (juce::BubbleComponent::outlineColourId, Palette::accent());
    parent->addChildComponent (*hint);

    juce::AttributedString text;
    text.append ("Hold the mouse button and drag this onto an audio track.\n",
                 juce::FontOptions (14.0f, juce::Font::bold), juce::Colours::white);
    text.append ("It drops one bar of four kicks with their rumble at the project tempo, "
                 "ready to loop.", juce::FontOptions (13.0f), Palette::textDim());

    hint->showAt (this, text, 5000, true, false);
}

void DragLoopButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 4)
        return;

    dragging = true;
    dragged = true;
    hint.reset();

    const auto preset = processor.getProgramName (processor.getCurrentProgram());
    const auto file = LoopRender::writeBar (processor.readSettings(), processor.getCurrentSampleRate(), preset);

    if (file.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                                    [this] { dragging = false; });
    else
        dragging = false;
}

//==============================================================================
SimpleRumbleAudioProcessorEditor::SimpleRumbleAudioProcessorEditor (SimpleRumbleAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    addAndMakeVisible (view);

    dragButton.setTooltip ("Click, hold and drag onto an audio track: one bar of four kicks with their "
                           "rumble at the project tempo, rendered with a bar of run-in so it loops "
                           "seamlessly. Uses the synth kick even in Kick In mode.");
    addAndMakeVisible (dragButton);

    // ---------------------------------------------------------------- header
    for (int i = 0; i < Presets::count(); ++i)
        presetBox.addItem (Presets::name (i), i + 1);

    presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.setTooltip ("Factory presets. Choosing one sets every control.");
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() > 0)
            processor.setCurrentProgram (presetBox.getSelectedId() - 1);
    };
    addAndMakeVisible (presetBox);

    sourceBox.addItemList (SimpleRumbleAudioProcessor::getSourceNames(), 1);
    sourceBox.setTooltip ("Synth: MIDI notes play the kick below and the rumble is built from it. "
                          "Kick In: route your own kick to the plugin's side-chain input; the rumble is "
                          "built from that and the kick passes through as the Punch.");
    addAndMakeVisible (sourceBox);
    sourceAttachment = std::make_unique<ComboAttachment> (processor.apvts, "source", sourceBox);

    status.setColour (juce::Label::textColourId, Palette::textDim());
    status.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (status);

    // ---------------------------------------------------------------- kick
    const auto kc = Palette::punch();
    kickKnobs = {
        &addKnob ("kick_tune", "Tune", kc, "The kick's pitch once the sweep has settled. With Key Track, the pitch C1 plays."),
        &addKnob ("kick_sweep", "Sweep", kc, "How far above Tune the kick starts. More is a harder, snappier hit."),
        &addKnob ("kick_sweep_time", "Sweep Time", kc, "How quickly the pitch falls to Tune."),
        &addKnob ("kick_click", "Click", kc, "A short burst of noise on the attack, for definition."),
        &addKnob ("kick_hold", "Hold", kc, "How long the kick stays at full level before it decays."),
        &addKnob ("kick_decay", "Decay", kc, "How long the kick takes to fade after the hold."),
        &addKnob ("kick_drive", "Drive", kc, "Saturation on the kick. Also feeds the rumble chains."),
        &addKnob ("kick_velocity", "Velocity", kc, "How much note velocity changes the level. 0% ignores it."),
    };

    addToggle (keyTrack, "kick_keytrack", "Key Track",
               "Notes transpose the kick: C1 plays at Tune, G1 a fifth above it, C0 an octave below.");

    // ---------------------------------------------------------------- chains
    for (int c = 0; c < RumbleEngine::numChains; ++c)
    {
        const auto colour = chainColour (c);
        auto id = [c] (const char* what) { return SimpleRumbleAudioProcessor::chainParamId (c, what); };

        chainKnobs[(size_t) c] = {
            &addKnob (id ("space"), "Space", colour, "Reverb size and decay. The rumble is the reverb of the kick."),
            &addKnob (id ("echo"), "Echo", colour, "A 1/16 echo at the host tempo before the reverb: a rolling, "
                                                   "rhythmic rumble. 0% is off."),
            &addKnob (id ("drive"), "Drive", colour, "Distortion on the reverb. Gives the rumble its growl."),
            &addKnob (id ("tone"), "Tone", colour, "A steep low-pass after the drive. Lower is darker and deeper."),
            &addKnob (id ("level"), "Level", colour, "This chain's level in the rumble."),
        };

        addToggle (chainOn[(size_t) c], id ("on"), "On", "Switches this rumble chain on or off.");
    }

    // ---------------------------------------------------------------- envelope
    const auto ac = Palette::accent();

    lengthBox.addItemList (SimpleRumbleAudioProcessor::getLengthNames(), 1);
    lengthBox.setTooltip ("How long the envelope lasts after each hit, at the host tempo. 1/4 with a kick "
                          "on every beat fills the gap between kicks.");
    addAndMakeVisible (lengthBox);
    lengthAttachment = std::make_unique<ComboAttachment> (processor.apvts, "env_length", lengthBox);

    lengthCaption.setText ("Length", juce::dontSendNotification);
    lengthCaption.setJustificationType (juce::Justification::centred);
    lengthCaption.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (lengthCaption);

    envKnobs = {
        &addKnob ("env_delay", "Delay", ac, "How long the rumble stays silent after the hit, as part of the length."),
        &addKnob ("env_rise", "Rise", ac, "How long the rumble takes to reach full level after the delay."),
        &addKnob ("env_curve", "Curve", ac, "The shape of the rise. Fast swells early; Slow holds back, then blooms."),
        &addKnob ("env_release", "Release", ac, "A fade at the end of the length, just before the next kick."),
        &addKnob ("env_depth", "Depth", ac, "How much the envelope shapes the rumble. 0% leaves it at full level."),
    };

    // ---------------------------------------------------------------- blend, processing, ceiling
    blendKnobs = {
        &addKnob ("punch", "Punch", Palette::punch(), "Level of the kick itself (or Kick In)."),
        &addKnob ("rumble", "Rumble", Palette::rumble(), "Level of the rumble, after the envelope."),
    };

    const auto nc = Palette::neutral();
    procKnobs = {
        &addKnob ("proc_drive", "Drive", nc, "Saturation on kick and rumble together: glues them."),
        &addKnob ("proc_tone", "Tone", nc, "Tilts the sound bright (+) or dark (-) around 300 Hz."),
        &addKnob ("width", "Width", nc, "Stereo width of the rumble's reverb. 0% is mono."),
        &addKnob ("mono", "Mono", nc, "Everything below this frequency is made mono, so the low end stays "
                                      "solid in a club. All the way down is Off."),
        &addKnob ("lowpass", "Low-Pass", nc, "A final low-pass. All the way up is Off."),
    };

    ceilingKnobs = {
        &addKnob ("gain", "Gain", nc, "Level into the clipper. Push it to make the kick louder and denser."),
        &addKnob ("ceiling", "Ceiling", nc, "The output never goes above this."),
        &addKnob ("softness", "Softness", nc, "How gently peaks are rounded off near the ceiling. 0% is a hard clip."),
    };

    addToggle (clipToggle, "clip", "Clip", "The ceiling clipper. Off lets peaks through untouched.");

    setSize (1120, 710);
    timerCallback();
    startTimerHz (30);
}

SimpleRumbleAudioProcessorEditor::Knob& SimpleRumbleAudioProcessorEditor::addKnob (
    const juce::String& paramId, const juce::String& caption, juce::Colour colour, const juce::String& tooltip)
{
    auto knob = std::make_unique<Knob>();

    knob->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 68, 18);
    knob->slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    knob->slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff3a4148));
    knob->slider.setColour (juce::Slider::thumbColourId, colour.brighter (0.4f));
    knob->slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    knob->slider.setTooltip (tooltip);
    addAndMakeVisible (knob->slider);

    knob->caption.setText (caption, juce::dontSendNotification);
    knob->caption.setJustificationType (juce::Justification::centred);
    knob->caption.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (knob->caption);

    knob->attachment = std::make_unique<SliderAttachment> (processor.apvts, paramId, knob->slider);

    if (auto* param = processor.apvts.getParameter (paramId))
        knob->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    knobs.push_back (std::move (knob));
    return *knobs.back();
}

void SimpleRumbleAudioProcessorEditor::addToggle (Toggle& t, const juce::String& paramId, const juce::String& text,
                                                  const juce::String& tooltip)
{
    t.button.setButtonText (text);
    t.button.setTooltip (tooltip);
    t.button.setColour (juce::ToggleButton::tickColourId, Palette::accent());
    addAndMakeVisible (t.button);
    t.attachment = std::make_unique<ButtonAttachment> (processor.apvts, paramId, t.button);
}

void SimpleRumbleAudioProcessorEditor::placeKnob (Knob& knob, juce::Rectangle<int> area)
{
    knob.caption.setBounds (area.removeFromTop (16));
    knob.slider.setBounds (area);
}

void SimpleRumbleAudioProcessorEditor::placeGrid (const std::vector<Knob*>& list, juce::Rectangle<int> panel,
                                                  int columns)
{
    auto inner = panel.reduced (8, 0);
    inner.removeFromTop (headerHeight);

    for (size_t k = 0; k < list.size(); ++k)
    {
        const auto col = (int) k % columns, row = (int) k / columns;
        placeKnob (*list[k], { inner.getX() + col * knobWidth, inner.getY() + row * knobHeight, knobWidth, knobHeight });
    }
}

//==============================================================================
void SimpleRumbleAudioProcessorEditor::timerCallback()
{
    const auto settings = processor.readSettings();
    const auto synth = settings.source == RumbleEngine::sourceSynth;

    view.update (processor.getEngine(), settings, true);
    dragButton.update();

    // The kick controls do nothing with Kick In.
    for (auto* k : kickKnobs)
        k->slider.setEnabled (synth);

    keyTrack.button.setEnabled (synth);
    

    for (int c = 0; c < RumbleEngine::numChains; ++c)
        for (auto* k : chainKnobs[(size_t) c])
            k->slider.setAlpha (settings.chains[(size_t) c].on ? 1.0f : 0.45f);

    // ---------------------------------------------------------------- status
    const auto count = processor.getEngine().getTriggerCount();

    if (count != lastTriggerCount)
    {
        lastTriggerCount = count;
        flash = 4;
    }
    else if (flash > 0)
    {
        --flash;
    }

    juce::String text;

    if (! synth && ! processor.isKickInActive())
        text << "Kick In: no side-chain connected   ";

    text << juce::String (processor.getBpm(), 1) << " BPM" << (processor.hasHostTempo() ? "" : " (no host tempo)") << "   ";
    text << (flash > 0 ? juce::String::fromUTF8 ("\xe2\x97\x8f hit") : juce::String::fromUTF8 ("\xe2\x97\x8b hit"));
    status.setText (text, juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, flash > 0 ? Palette::accent() : Palette::textDim());

    // ---------------------------------------------------------------- GR meter
    const auto gr = processor.getEngine().takeGainReductionDb();
    grDb = juce::jmin (gr, grDb * 0.85f);
    repaint (grMeter);

    if (presetBox.getSelectedId() != processor.getCurrentProgram() + 1)
        presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
}

void SimpleRumbleAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::background());

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.drawText ("Simple Rumble", 16, 21, 170, 24, juce::Justification::centredLeft);

    auto drawPanel = [&g] (juce::Rectangle<int> r, const juce::String& title, juce::Colour colour)
    {
        g.setColour (Palette::panel());
        g.fillRoundedRectangle (r.toFloat(), 6.0f);

        auto header = r.removeFromTop (headerHeight).reduced (10, 0);
        g.setColour (colour);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (title, header, juce::Justification::centredLeft);
    };

    drawPanel (kickPanel, "KICK", Palette::punch());

    for (int c = 0; c < RumbleEngine::numChains; ++c)
        drawPanel (chainPanels[(size_t) c], "RUMBLE " + juce::String (c + 1), chainColour (c));

    drawPanel (envPanel, "RUMBLE ENVELOPE", Palette::accent());
    drawPanel (blendPanel, "BLEND", Palette::neutral());
    drawPanel (procPanel, "PROCESSING", Palette::neutral());
    drawPanel (ceilingPanel, "CEILING", Palette::neutral());

    // Gain reduction, top down, 0 to -12 dB.
    if (! grMeter.isEmpty())
    {
        const auto r = grMeter.toFloat();
        g.setColour (Palette::well());
        g.fillRoundedRectangle (r, 3.0f);

        const auto amount = juce::jlimit (0.0f, 1.0f, -grDb / 12.0f);
        g.setColour (Palette::rumble());
        g.fillRoundedRectangle (r.withHeight (r.getHeight() * amount), 3.0f);

        g.setColour (Palette::textDim());
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("GR", grMeter.translated (0, -16).withHeight (14), juce::Justification::centred);
        g.drawText (juce::String (grDb, 1), grMeter.translated (-14, grMeter.getHeight() + 2).withWidth (grMeter.getWidth() + 28).withHeight (14),
                    juce::Justification::centred);
    }
}

void SimpleRumbleAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (16);

    // ---------------------------------------------------------------- header
    auto header = area.removeFromTop (34);
    header.removeFromLeft (170);
    presetBox.setBounds (header.removeFromLeft (190).reduced (0, 5));
    header.removeFromLeft (gap);
    sourceBox.setBounds (header.removeFromLeft (100).reduced (0, 5));
    header.removeFromLeft (gap);
    dragButton.setBounds (header.removeFromLeft (180));
    status.setBounds (header);

    area.removeFromTop (gap);

    // ---------------------------------------------------------------- view + kick
    auto top = area.removeFromTop (headerHeight + 2 * knobHeight + 14);
    kickPanel = top.removeFromRight (4 * knobWidth + 16);
    top.removeFromRight (gap);
    view.setBounds (top);

    placeGrid (kickKnobs, kickPanel, 4);
    keyTrack.button.setBounds (kickPanel.getRight() - 100, kickPanel.getY() + 3, 92, headerHeight - 6);

    area.removeFromTop (gap);

    // ---------------------------------------------------------------- chains + envelope
    auto middle = area.removeFromTop (headerHeight + 2 * knobHeight + 14);
    const auto chainWidth = 3 * knobWidth + 16;

    for (int c = 0; c < RumbleEngine::numChains; ++c)
    {
        auto& panel = chainPanels[(size_t) c];
        panel = middle.removeFromLeft (chainWidth);
        middle.removeFromLeft (gap);
        placeGrid (chainKnobs[(size_t) c], panel, 3);
        chainOn[(size_t) c].button.setBounds (panel.getRight() - 56, panel.getY() + 3, 50, headerHeight - 6);
    }

    envPanel = middle;
    placeGrid (envKnobs, envPanel, 3);

    {
        // Length sits in the grid's sixth cell.
        auto inner = envPanel.reduced (8, 0);
        inner.removeFromTop (headerHeight);
        const auto cell = juce::Rectangle<int> (inner.getX() + 2 * knobWidth, inner.getY() + knobHeight,
                                                knobWidth + 30, knobHeight);
        lengthCaption.setBounds (cell.withHeight (16));
        lengthBox.setBounds (cell.withTrimmedTop (34).withHeight (24).reduced (4, 0));
    }

    area.removeFromTop (gap);

    // ---------------------------------------------------------------- blend, processing, ceiling
    auto bottom = area;
    blendPanel = bottom.removeFromLeft (2 * knobWidth + 16);
    bottom.removeFromLeft (gap);
    procPanel = bottom.removeFromLeft (5 * knobWidth + 16);
    bottom.removeFromLeft (gap);
    ceilingPanel = bottom;

    placeGrid (blendKnobs, blendPanel, 2);
    placeGrid (procKnobs, procPanel, 5);
    placeGrid (ceilingKnobs, ceilingPanel, 3);

    clipToggle.button.setBounds (ceilingPanel.getRight() - 64, ceilingPanel.getY() + 3, 56, headerHeight - 6);

    {
        auto inner = ceilingPanel.reduced (8, 0);
        inner.removeFromTop (headerHeight);
        grMeter = { inner.getX() + 3 * knobWidth + 40, inner.getY() + 18, 14, knobHeight - 40 };
    }
}
