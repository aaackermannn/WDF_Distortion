// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "wdf/DiodeClipperWDF.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <vector>

// Phase 3 MVP: the WDF clipping stage of the MXR Distortion+ with Input and
// Output gain. Level convention: a full-scale digital sample (0 dBFS, |x| = 1)
// is 1 V at the input of the clipping stage.
class WDFDistortionProcessor final : public juce::AudioProcessor
{
public:
    // Parameter IDs (stable: they are stored in host sessions).
    static constexpr const char* kInputId = "input";
    static constexpr const char* kOutputId = "output";

    WDFDistortionProcessor();
    ~WDFDistortionProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    static constexpr int kMaxChannels = 2;
    static constexpr int kChunk = 256;          // gains are computed per chunk of samples
    static constexpr double kSmoothingSeconds = 0.05;

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float>* inputDb = nullptr;
    std::atomic<float>* outputDb = nullptr;

    std::array<wdf::DiodeClipperWDF, kMaxChannels> clippers;

    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Multiplicative> inputGain { 1.0 };
    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Multiplicative> outputGain { 1.0 };

    std::array<double, kChunk> inGainChunk {};
    std::array<double, kChunk> outGainChunk {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WDFDistortionProcessor)
};
