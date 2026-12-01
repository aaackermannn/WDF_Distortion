// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#include "PluginProcessor.h"

#include <algorithm>

WDFDistortionProcessor::WDFDistortionProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "WDFDistortionPlus", createParameterLayout())
{
    inputDb = parameters.getRawParameterValue (kInputId);
    distortionKnob = parameters.getRawParameterValue (kDistortionId);
    outputKnob = parameters.getRawParameterValue (kOutputId);
    diodeChoice = parameters.getRawParameterValue (kDiodeId);
}

juce::AudioProcessorValueTreeState::ParameterLayout WDFDistortionProcessor::createParameterLayout()
{
    auto db = [] (float v, int) { return juce::String (v, 1) + " dB"; };
    auto knob = [] (float v, int) { return juce::String (v, 1); };

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Input: digital level -> volts at the pedal input (0 dBFS = 1 V at 0 dB).
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kInputId, 1 }, "Input",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (db)));

    // Distortion and Output: pedal knobs, 0..10.
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kDistortionId, 1 }, "Distortion",
        juce::NormalisableRange<float> (0.0f, 10.0f, 0.01f), 5.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (knob)));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kOutputId, 2 }, "Output",
        juce::NormalisableRange<float> (0.0f, 10.0f, 0.01f), 7.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (knob)));

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { kDiodeId, 1 }, "Diode",
        juce::StringArray { "Si 1N914", "Ge 1N34A" }, 1));

    return layout;
}

void WDFDistortionProcessor::pushParametersToPedals() noexcept
{
    const double d = static_cast<double> (distortionKnob->load()) / 10.0;
    const double o = static_cast<double> (outputKnob->load()) / 10.0;
    const auto diode = diodeChoice->load() >= 0.5f ? wdf::DiodeType::Ge1N34A : wdf::DiodeType::Si1N914;

    for (auto& p : pedals)
    {
        p.setDistortion (d);
        p.setOutput (o);
        p.setDiode (diode);
    }
}

void WDFDistortionProcessor::prepareToPlay (double sampleRate, int)
{
    pushParametersToPedals();
    for (auto& p : pedals)
        p.prepare (sampleRate);

    inputGain.reset (sampleRate, pedal::DistortionPlus::kKnobRampSeconds);
    inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (static_cast<double> (inputDb->load())));

    setLatencySamples (0);
}

bool WDFDistortionProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return out == layouts.getMainInputChannelSet();
}

void WDFDistortionProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    const int numSamples = buffer.getNumSamples();

    for (auto ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    pushParametersToPedals();
    inputGain.setTargetValue (juce::Decibels::decibelsToGain (static_cast<double> (inputDb->load())));

    const int numChannels = std::min (numIn, kMaxChannels);

    // Hosts may send blocks larger than announced in prepareToPlay, so the
    // smoothed input gain is computed in fixed-size chunks (no allocation here).
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = std::min (kChunk, numSamples - start);

        for (int i = 0; i < n; ++i)
            inGainChunk[static_cast<size_t> (i)] = inputGain.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch, start);
            auto& p = pedals[static_cast<size_t> (ch)];

            for (int i = 0; i < n; ++i)
            {
                const double volts = static_cast<double> (data[i]) * inGainChunk[static_cast<size_t> (i)];
                data[i] = static_cast<float> (p.processSample (volts));
            }
        }
    }
}

juce::AudioProcessorEditor* WDFDistortionProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

void WDFDistortionProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void WDFDistortionProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WDFDistortionProcessor();
}
