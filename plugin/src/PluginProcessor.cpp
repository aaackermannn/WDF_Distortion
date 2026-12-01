// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#include "PluginProcessor.h"
#include "PluginEditor.h"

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
    oversamplingChoice = parameters.getRawParameterValue (kOversamplingId);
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

    // Oversampling of the whole pedal (FIR half-band, linear phase, integer latency).
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { kOversamplingId, 1 }, "Oversampling",
        juce::StringArray { "1x", "2x", "4x", "8x" }, 2));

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
    baseSampleRate = sampleRate;

    for (size_t i = 0; i < oversamplers.size(); ++i)
    {
        oversamplers[i] = std::make_unique<juce::dsp::Oversampling<float>> (
            static_cast<size_t> (kMaxChannels), i + 1,
            juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,
            true,  // maximum quality
            true); // integer latency
        oversamplers[i]->initProcessing (static_cast<size_t> (kChunk));
    }

    inputGain.reset (sampleRate, pedal::DistortionPlus::kKnobRampSeconds);
    inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (static_cast<double> (inputDb->load())));

    applyOversamplingChoice (requestedOversamplingIndex());
}

int WDFDistortionProcessor::requestedOversamplingIndex() const noexcept
{
    return juce::jlimit (0, kNumOversamplingChoices - 1, static_cast<int> (oversamplingChoice->load() + 0.5f));
}

// Prepares the pedals at the oversampled rate and reports the latency. Does not
// allocate, so it may run on the audio thread when the factor changes; the
// pedal states are reset, as after any change of sample rate.
void WDFDistortionProcessor::applyOversamplingChoice (int index) noexcept
{
    oversamplingIndex = index;
    const double factor = static_cast<double> (1 << index);

    pushParametersToPedals();
    for (auto& p : pedals)
        p.prepare (baseSampleRate * factor);

    int latency = 0;
    if (index > 0)
    {
        auto& os = *oversamplers[static_cast<size_t> (index - 1)];
        os.reset();
        latency = static_cast<int> (std::lround (os.getLatencyInSamples()));
    }
    setLatencySamples (latency);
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

    if (const int requested = requestedOversamplingIndex(); requested != oversamplingIndex)
        applyOversamplingChoice (requested);

    pushParametersToPedals();
    inputGain.setTargetValue (juce::Decibels::decibelsToGain (static_cast<double> (inputDb->load())));

    const int numChannels = std::min (numIn, kMaxChannels);
    if (numChannels == 0)
        return;
    juce::dsp::AudioBlock<float> fullBlock (buffer);
    float inPeak = 0.0f;

    // Processed in chunks of kChunk samples: hosts may send blocks larger than
    // announced, and the oversamplers are initialised for kChunk samples.
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = std::min (kChunk, numSamples - start);

        for (int i = 0; i < n; ++i)
            inGainChunk[static_cast<size_t> (i)] = inputGain.getNextValue();

        if (oversamplingIndex == 0)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* data = buffer.getWritePointer (ch, start);
                auto& p = pedals[static_cast<size_t> (ch)];

                for (int i = 0; i < n; ++i)
                {
                    const double volts = static_cast<double> (data[i]) * inGainChunk[static_cast<size_t> (i)];
                    inPeak = std::max (inPeak, static_cast<float> (std::abs (volts)));
                    data[i] = static_cast<float> (p.processSample (volts));
                }
            }
            continue;
        }

        // Input gain at the base rate, then the pedal at the oversampled rate.
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch, start);
            for (int i = 0; i < n; ++i)
            {
                data[i] = static_cast<float> (static_cast<double> (data[i]) * inGainChunk[static_cast<size_t> (i)]);
                inPeak = std::max (inPeak, std::abs (data[i]));
            }
        }

        auto block = fullBlock.getSubBlock (static_cast<size_t> (start), static_cast<size_t> (n))
                         .getSubsetChannelBlock (0, static_cast<size_t> (numChannels));
        auto& os = *oversamplers[static_cast<size_t> (oversamplingIndex - 1)];
        auto up = os.processSamplesUp (block);

        for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
        {
            auto* data = up.getChannelPointer (ch);
            auto& p = pedals[ch];
            for (size_t i = 0; i < up.getNumSamples(); ++i)
                data[i] = static_cast<float> (p.processSample (static_cast<double> (data[i])));
        }

        os.processSamplesDown (block);
    }

    // Peak levels for the editor's meters (the editor resets them when it reads).
    float outPeak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        outPeak = std::max (outPeak, buffer.getMagnitude (ch, 0, numSamples));
    inputPeak.store (std::max (inputPeak.load (std::memory_order_relaxed), inPeak), std::memory_order_relaxed);
    outputPeak.store (std::max (outputPeak.load (std::memory_order_relaxed), outPeak), std::memory_order_relaxed);
}

juce::AudioProcessorEditor* WDFDistortionProcessor::createEditor()
{
    return new WDFDistortionEditor (*this);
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
