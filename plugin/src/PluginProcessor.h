// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "pedal/DistortionPlus.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <vector>

// The full MXR Distortion+ (op-amp gain stage + WDF clipping stage) with the
// pedal's Distortion and Output knobs, a diode switch and an Input trim.
// Level convention: a full-scale digital sample (0 dBFS, |x| = 1) is 1 V at
// the pedal input when Input is at 0 dB.
class WDFDistortionProcessor final : public juce::AudioProcessor
{
public:
    // Parameter IDs (stable: they are stored in host sessions).
    static constexpr const char* kInputId = "input";
    static constexpr const char* kDistortionId = "distortion";
    static constexpr const char* kOutputId = "output";
    static constexpr const char* kDiodeId = "diode";
    static constexpr const char* kOversamplingId = "oversampling";

    // Oversampling choices: index i -> factor 2^i (1x, 2x, 4x, 8x).
    static constexpr int kNumOversamplingChoices = 4;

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

    // Peak levels since the last read, for the editor's meters: the input in
    // volts after the Input trim, and the output in full scale. Read with
    // exchange (0) from the message thread.
    std::atomic<float> inputPeak { 0.0f };
    std::atomic<float> outputPeak { 0.0f };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    static constexpr int kMaxChannels = 2;
    static constexpr int kChunk = 256; // input gain is computed per chunk of samples

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float>* inputDb = nullptr;
    std::atomic<float>* distortionKnob = nullptr;
    std::atomic<float>* outputKnob = nullptr;
    std::atomic<float>* diodeChoice = nullptr;
    std::atomic<float>* oversamplingChoice = nullptr;

    std::array<pedal::DistortionPlus, kMaxChannels> pedals;

    // One oversampler per factor (2x, 4x, 8x), all allocated in prepareToPlay so
    // that switching the factor on the audio thread does not allocate.
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, kNumOversamplingChoices - 1> oversamplers;
    int oversamplingIndex = -1; // currently active choice
    double baseSampleRate = 44100.0;

    juce::SmoothedValue<double, juce::ValueSmoothingTypes::Multiplicative> inputGain { 1.0 };
    std::array<double, kChunk> inGainChunk {};

    void pushParametersToPedals() noexcept;
    void applyOversamplingChoice (int index) noexcept;
    int requestedOversamplingIndex() const noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WDFDistortionProcessor)
};
