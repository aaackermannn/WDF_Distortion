// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Phase 8: renders listening examples through the full plugin processor.
//
//   wdf_render_audio <input.wav> <output-dir>
//
// The input is mixed to mono and processed at its own sample rate with 4x
// oversampling for each preset below. The output is shifted by the reported
// latency so that it lines up with the dry signal, and written as 32-bit float
// WAV "<preset>.wav" next to "dry.wav". Levels are not normalised here
// (analysis/audio_examples/make_examples.py does that).

#include "PluginProcessor.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cstdio>
#include <memory>

namespace
{
struct Preset
{
    const char* name;
    float distortion;
    float output;
    int diode; // 0 = Si 1N914, 1 = Ge 1N34A
};

const Preset kPresets[] = {
    { "ge_dist3", 3.0f, 10.0f, 1 },
    { "ge_dist6", 6.0f, 10.0f, 1 },
    { "ge_dist10", 10.0f, 10.0f, 1 },
    { "si_dist6", 6.0f, 10.0f, 0 },
};

void setParam (WDFDistortionProcessor& p, const char* id, float value)
{
    auto* param = p.getParameters().getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& buffer, double fs)
{
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions {}
                             .withSampleRate (fs)
                             .withNumChannels (buffer.getNumChannels())
                             .withBitsPerSample (32)
                             .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
    auto writer = wav.createWriterFor (stream, options);
    if (writer == nullptr)
        return false;
    return writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf (stderr, "usage: wdf_render_audio <input.wav> <output-dir>\n");
        return 2;
    }

    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto inFile = cwd.getChildFile (juce::String (argv[1]));
    const auto outDir = cwd.getChildFile (juce::String (argv[2]));
    outDir.createDirectory();

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (inFile));
    if (reader == nullptr)
    {
        std::fprintf (stderr, "cannot read %s\n", inFile.getFullPathName().toRawUTF8());
        return 1;
    }

    const double fs = reader->sampleRate;
    const int length = static_cast<int> (reader->lengthInSamples);
    juce::AudioBuffer<float> source (static_cast<int> (reader->numChannels), length);
    reader->read (&source, 0, length, 0, true, true);

    // Mono mix.
    juce::AudioBuffer<float> dry (1, length);
    dry.clear();
    for (int ch = 0; ch < source.getNumChannels(); ++ch)
        dry.addFrom (0, 0, source, ch, 0, length, 1.0f / static_cast<float> (source.getNumChannels()));
    writeWav (outDir.getChildFile ("dry.wav"), dry, fs);

    constexpr int block = 512;
    for (const auto& preset : kPresets)
    {
        WDFDistortionProcessor p;
        setParam (p, WDFDistortionProcessor::kInputId, 0.0f);
        setParam (p, WDFDistortionProcessor::kDistortionId, preset.distortion);
        setParam (p, WDFDistortionProcessor::kOutputId, preset.output);
        setParam (p, WDFDistortionProcessor::kDiodeId, static_cast<float> (preset.diode));
        setParam (p, WDFDistortionProcessor::kOversamplingId, 2.0f); // 4x
        p.setPlayConfigDetails (1, 1, fs, block);
        p.prepareToPlay (fs, block);
        const int latency = p.getLatencySamples();

        // Process the input followed by `latency` samples of silence, then drop the first `latency` samples.
        juce::AudioBuffer<float> wet (1, length + latency);
        wet.clear();
        wet.copyFrom (0, 0, dry, 0, 0, length);
        juce::MidiBuffer midi;
        for (int start = 0; start < wet.getNumSamples(); start += block)
        {
            const int n = std::min (block, wet.getNumSamples() - start);
            juce::AudioBuffer<float> view (wet.getArrayOfWritePointers(), 1, start, n);
            p.processBlock (view, midi);
        }
        juce::AudioBuffer<float> aligned (1, length);
        aligned.copyFrom (0, 0, wet, 0, latency, length);

        const auto out = outDir.getChildFile (juce::String (preset.name) + ".wav");
        const bool ok = writeWav (out, aligned, fs);
        std::printf ("%-10s distortion %4.1f output %4.1f %s  latency %d  peak %.3f  %s\n", preset.name,
                     preset.distortion, preset.output, preset.diode == 1 ? "Ge" : "Si", latency,
                     aligned.getMagnitude (0, 0, length), ok ? "ok" : "WRITE FAILED");
    }
    return 0;
}
