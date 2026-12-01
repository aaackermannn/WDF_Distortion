// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#include "PluginEditor.h"

#include <cmath>

namespace gui
{

// ---- LookAndFeel ---------------------------------------------------------------
LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colours::background);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, colours::accent.withAlpha (0.4f));
    setColour (juce::TextButton::textColourOffId, colours::muted);
    setColour (juce::TextButton::textColourOnId, colours::background);
    setColour (juce::TextEditor::textColourId, colours::text);
    setColour (juce::TextEditor::backgroundColourId, colours::panel);
    setColour (juce::TextEditor::outlineColourId, colours::panelEdge);
    setColour (juce::TextEditor::focusedOutlineColourId, colours::accent);
    setColour (juce::CaretComponent::caretColourId, colours::text);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                    float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (6.0f);
    const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float arcRadius = radius - 4.0f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    // Track and value arc.
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::track);
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
    g.setColour (colours::accent);
    g.strokePath (value, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Body.
    const float bodyRadius = arcRadius - 9.0f;
    g.setColour (colours::knobBody);
    g.fillEllipse (centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f);
    g.setColour (colours::panelEdge);
    g.drawEllipse (centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f, 1.0f);

    // Pointer.
    juce::Path pointer;
    const float pointerLength = bodyRadius * 0.62f;
    pointer.addRoundedRectangle (-1.5f, -bodyRadius + 4.0f, 3.0f, pointerLength, 1.5f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    g.setColour (colours::text);
    g.fillPath (pointer);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    juce::Colour fill = on ? colours::accent : colours::panel;
    if (! on && (over || down))
        fill = fill.brighter (0.08f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 4.0f);
    if (! on)
    {
        g.setColour (colours::panelEdge);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::FontOptions (std::min (14.0f, static_cast<float> (buttonHeight) * 0.5f), juce::Font::bold);
}

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::FontOptions (14.0f));
    l->setJustificationType (juce::Justification::centred);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineWhenEditingColourId, colours::accent);
    return l;
}

// ---- Knob ----------------------------------------------------------------------
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& name)
    : attachment (state, paramId, slider)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
    slider.setDoubleClickReturnValue (true, static_cast<double> (state.getParameter (paramId)->convertFrom0to1 (
                                                state.getParameter (paramId)->getDefaultValue())));
    addAndMakeVisible (slider);

    label.setText (name.toUpperCase(), juce::dontSendNotification);
    label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    label.setColour (juce::Label::textColourId, colours::muted);
    label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (label);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (18));
    slider.setBounds (r);
}

// ---- SegmentedChoice -----------------------------------------------------------
SegmentedChoice::SegmentedChoice (juce::RangedAudioParameter& param, const juce::StringArray& labels, bool isVertical)
    : vertical (isVertical)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (labels[i]));
        b->setClickingTogglesState (false);
        b->onClick = [this, i] { attachment->setValueAsCompleteGesture (static_cast<float> (i)); };
        addAndMakeVisible (b);
    }
    attachment = std::make_unique<juce::ParameterAttachment> (
        param, [this] (float v) { showSelection (static_cast<int> (std::lround (v))); });
    attachment->sendInitialUpdate();
}

void SegmentedChoice::showSelection (int index)
{
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == index, juce::dontSendNotification);
}

void SegmentedChoice::resized()
{
    auto r = getLocalBounds();
    const int n = buttons.size();
    const int gap = 4;
    for (int i = 0; i < n; ++i)
    {
        if (vertical)
        {
            const int h = (r.getHeight() - gap * (n - 1 - i)) / (n - i);
            buttons[i]->setBounds (r.removeFromTop (h));
            r.removeFromTop (gap);
        }
        else
        {
            const int w = (r.getWidth() - gap * (n - 1 - i)) / (n - i);
            buttons[i]->setBounds (r.removeFromLeft (w));
            r.removeFromLeft (gap);
        }
    }
}

// ---- LevelMeter ----------------------------------------------------------------
void LevelMeter::push (float peakLinear)
{
    const float db = peakLinear > 0.0f ? juce::Decibels::gainToDecibels (peakLinear) : kMinDb;
    // Instant attack, about 45 dB/s release at a 30 Hz timer.
    levelDb_ = std::max (juce::jlimit (kMinDb, kMaxDb, db), levelDb_ - 1.5f);
    if (levelDb_ >= holdDb_)
    {
        holdDb_ = levelDb_;
        holdTicks_ = 30;
    }
    else if (--holdTicks_ <= 0)
    {
        holdDb_ = std::max (kMinDb, holdDb_ - 1.5f);
    }
    repaint();
}

float LevelMeter::yForDb (float db, juce::Rectangle<float> bar) const
{
    const float t = (juce::jlimit (kMinDb, kMaxDb, db) - kMinDb) / (kMaxDb - kMinDb);
    return bar.getBottom() - t * bar.getHeight();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto unitArea = r.removeFromBottom (14.0f);
    auto captionArea = r.removeFromBottom (16.0f);
    auto scaleArea = r.removeFromLeft (24.0f);
    auto bar = r.reduced (2.0f, 4.0f).withWidth (12.0f);

    g.setColour (colours::panel);
    g.fillRoundedRectangle (bar, 3.0f);

    const float top = yForDb (levelDb_, bar);
    if (levelDb_ > kMinDb)
    {
        const float zeroY = yForDb (0.0f, bar);
        g.setColour (colours::text.withAlpha (0.75f));
        g.fillRoundedRectangle (bar.withTop (std::max (top, zeroY)), 3.0f);
        if (top < zeroY)
        {
            g.setColour (colours::accent);
            g.fillRect (bar.withTop (top).withBottom (zeroY));
        }
    }
    if (holdDb_ > kMinDb)
    {
        g.setColour (holdDb_ > 0.0f ? colours::accent : colours::text);
        g.fillRect (bar.getX(), yForDb (holdDb_, bar) - 1.0f, bar.getWidth(), 2.0f);
    }

    // Scale.
    g.setFont (juce::FontOptions (10.0f));
    for (float db : { 12.0f, 0.0f, -12.0f, -24.0f, -36.0f, -48.0f })
    {
        const float y = yForDb (db, bar);
        g.setColour (colours::muted);
        g.drawText (juce::String (static_cast<int> (db)), scaleArea.withY (y - 6.0f).withHeight (12.0f),
                    juce::Justification::centredRight);
        g.setColour (colours::panelEdge);
        g.drawHorizontalLine (static_cast<int> (y), bar.getRight() + 2.0f, bar.getRight() + 6.0f);
    }

    g.setColour (colours::muted);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText (caption_, captionArea.withTrimmedLeft (scaleArea.getWidth()), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (unit_, unitArea.withTrimmedLeft (scaleArea.getWidth()), juce::Justification::centredLeft);
}

} // namespace gui

// ---- Editor --------------------------------------------------------------------
WDFDistortionEditor::WDFDistortionEditor (WDFDistortionProcessor& p)
    : AudioProcessorEditor (p),
      processor (p),
      input (p.getParameters(), WDFDistortionProcessor::kInputId, "Input"),
      distortion (p.getParameters(), WDFDistortionProcessor::kDistortionId, "Distortion"),
      output (p.getParameters(), WDFDistortionProcessor::kOutputId, "Output"),
      diode (*p.getParameters().getParameter (WDFDistortionProcessor::kDiodeId), { "Si 1N914", "Ge 1N34A" }, true),
      oversampling (*p.getParameters().getParameter (WDFDistortionProcessor::kOversamplingId), { "1x", "2x", "4x", "8x" }, false)
{
    setLookAndFeel (&lookAndFeel);

    for (auto* c : std::initializer_list<juce::Component*> { &input, &distortion, &output, &diode, &oversampling,
                                                              &inMeter, &outMeter, &latencyLabel })
        addAndMakeVisible (c);

    latencyLabel.setFont (juce::FontOptions (11.0f));
    latencyLabel.setColour (juce::Label::textColourId, gui::colours::muted);
    latencyLabel.setJustificationType (juce::Justification::centredLeft);

    setSize (kWidth, kHeight);
    startTimerHz (30);
}

WDFDistortionEditor::~WDFDistortionEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void WDFDistortionEditor::timerCallback()
{
    updateFromProcessor();
}

void WDFDistortionEditor::updateFromProcessor()
{
    inMeter.push (processor.inputPeak.exchange (0.0f));
    outMeter.push (processor.outputPeak.exchange (0.0f));
    const int latency = processor.getLatencySamples();
    latencyLabel.setText (latency > 0 ? "Latency " + juce::String (latency) + " samples" : "No latency",
                          juce::dontSendNotification);
}

void WDFDistortionEditor::paint (juce::Graphics& g)
{
    using namespace gui;
    g.fillAll (colours::background);

    auto r = getLocalBounds().reduced (20, 14);
    auto header = r.removeFromTop (44);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("WDF Distortion+", header.removeFromTop (26), juce::Justification::centredLeft);
    g.setColour (colours::muted);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("MXR Distortion+ circuit model  -  wave digital filter clipping stage", header,
                juce::Justification::centredLeft);

    // Panels behind the knob row and the switch column.
    g.setColour (colours::panel.withAlpha (0.55f));
    g.fillRoundedRectangle (knobPanel.toFloat(), 8.0f);
    g.fillRoundedRectangle (switchPanel.toFloat(), 8.0f);

    g.setColour (colours::muted);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("DIODES", diodeCaption, juce::Justification::centredLeft);
    g.drawText ("OVERSAMPLING", oversamplingCaption, juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (juce::String ("Diode solver: ") + wdf::solverName (pedal::kDefaultSolver), solverCaption,
                juce::Justification::bottomLeft);
}

void WDFDistortionEditor::resized()
{
    auto r = getLocalBounds().reduced (20, 14);
    r.removeFromTop (44 + 10);
    latencyLabel.setBounds (r.removeFromBottom (18));
    r.removeFromBottom (6);

    auto meters = r.removeFromRight (104);
    inMeter.setBounds (meters.removeFromLeft (52));
    outMeter.setBounds (meters);
    r.removeFromRight (12);

    switchPanel = r.removeFromRight (170);
    auto s = switchPanel.reduced (12, 10);
    diodeCaption = s.removeFromTop (18);
    diode.setBounds (s.removeFromTop (70));
    s.removeFromTop (12);
    oversamplingCaption = s.removeFromTop (18);
    oversampling.setBounds (s.removeFromTop (30));
    solverCaption = s;
    r.removeFromRight (12);

    knobPanel = r;
    auto k = knobPanel.reduced (8, 12);
    const int w = k.getWidth() / 3;
    input.setBounds (k.removeFromLeft (w).reduced (4, 0));
    distortion.setBounds (k.removeFromLeft (w).reduced (4, 0));
    output.setBounds (k.reduced (4, 0));
}
