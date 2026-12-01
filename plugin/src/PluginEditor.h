// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "PluginProcessor.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace gui
{

// Colours of the editor (dark, one accent).
namespace colours
{
    inline const juce::Colour background { 0xff16171a };
    inline const juce::Colour panel { 0xff1f2125 };
    inline const juce::Colour panelEdge { 0xff2e3136 };
    inline const juce::Colour text { 0xffeceae4 };
    inline const juce::Colour muted { 0xff8b8a85 };
    inline const juce::Colour track { 0xff35383e };
    inline const juce::Colour knobBody { 0xff2a2c31 };
    inline const juce::Colour accent { 0xffeb6834 };
} // namespace colours

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isMouseOverButton, bool isButtonDown) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

// Rotary knob with its name above and the parameter's value text below.
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& name);
    void resized() override;

private:
    juce::Slider slider;
    juce::Label label;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// A row (or column) of buttons bound to a choice parameter.
class SegmentedChoice final : public juce::Component
{
public:
    SegmentedChoice (juce::RangedAudioParameter& param, const juce::StringArray& labels, bool vertical);
    void resized() override;

private:
    void showSelection (int index);

    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    bool vertical;
};

// Vertical peak meter with a hold line, range kMinDb .. kMaxDb.
class LevelMeter final : public juce::Component
{
public:
    static constexpr float kMinDb = -48.0f;
    static constexpr float kMaxDb = 12.0f;

    LevelMeter (juce::String caption, juce::String unit) : caption_ (std::move (caption)), unit_ (std::move (unit)) {}

    // Called at the editor's timer rate with the peak since the last call (linear).
    void push (float peakLinear);
    void paint (juce::Graphics&) override;

private:
    float yForDb (float db, juce::Rectangle<float> bar) const;

    juce::String caption_, unit_;
    float levelDb_ = kMinDb;
    float holdDb_ = kMinDb;
    int holdTicks_ = 0;
};

} // namespace gui

class WDFDistortionEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit WDFDistortionEditor (WDFDistortionProcessor&);
    ~WDFDistortionEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Reads the meters and the latency from the processor (the timer calls it at 30 Hz).
    void updateFromProcessor();

    static constexpr int kWidth = 720;
    static constexpr int kHeight = 330;

private:
    void timerCallback() override;

    WDFDistortionProcessor& processor;
    gui::LookAndFeel lookAndFeel;

    gui::Knob input, distortion, output;
    gui::SegmentedChoice diode, oversampling;
    gui::LevelMeter inMeter { "IN", "dBV" }, outMeter { "OUT", "dBFS" };
    juce::Label latencyLabel;

    juce::Rectangle<int> knobPanel, switchPanel, diodeCaption, oversamplingCaption, solverCaption;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WDFDistortionEditor)
};
