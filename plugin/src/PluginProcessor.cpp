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
    outputDb = parameters.getRawParameterValue (kOutputId);
}

juce::AudioProcessorValueTreeState::ParameterLayout WDFDistortionProcessor::createParameterLayout()
{
    auto db = [] (float v, int) { return juce::String (v, 1) + " dB"; };

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Input: scales the digital signal before the clipping stage (0 dBFS = 1 V at 0 dB).
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kInputId, 1 }, "Input",
        juce::NormalisableRange<float> (-24.0f, 36.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (db)));

    // Output: level after the clipping stage.
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { kOutputId, 1 }, "Output",
        juce::NormalisableRange<float> (-36.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (db)));

    return layout;
}

void WDFDistortionProcessor::prepareToPlay (double sampleRate, int)
{
    for (auto& c : clippers)
    {
        c.prepare (sampleRate);
        c.reset();
    }

    inputGain.reset (sampleRate, kSmoothingSeconds);
    outputGain.reset (sampleRate, kSmoothingSeconds);
    inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (static_cast<double> (inputDb->load())));
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (static_cast<double> (outputDb->load())));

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

    inputGain.setTargetValue (juce::Decibels::decibelsToGain (static_cast<double> (inputDb->load())));
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (static_cast<double> (outputDb->load())));

    const int numChannels = std::min (numIn, kMaxChannels);

    // Hosts may send blocks larger than announced in prepareToPlay, so the
    // smoothed gains are computed in fixed-size chunks (no allocation here).
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = std::min (kChunk, numSamples - start);

        for (int i = 0; i < n; ++i)
        {
            inGainChunk[static_cast<size_t> (i)] = inputGain.getNextValue();
            outGainChunk[static_cast<size_t> (i)] = outputGain.getNextValue();
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch, start);
            auto& clipper = clippers[static_cast<size_t> (ch)];

            for (int i = 0; i < n; ++i)
            {
                const double volts = static_cast<double> (data[i]) * inGainChunk[static_cast<size_t> (i)];
                const double out = clipper.processSample (volts) * outGainChunk[static_cast<size_t> (i)];
                data[i] = static_cast<float> (out);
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
