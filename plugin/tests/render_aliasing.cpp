// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Phase 5: offline render through the full plugin processor (with its
// oversampling) for the aliasing study in analysis/aliasing/.
//
//   pedal_aliasing_render <output-dir> [--cpu]
//
// For each diode (Si, Ge) and oversampling factor (1x, 2x, 4x, 8x): a 3109 Hz
// sine, 0.1 V (-20 dBFS), Distortion 10, Output 10, 48 kHz, 1.5 s, written
// as 32-bit float mono WAV "<diode>_<factor>x.wav". 3109 Hz is an integer
// number of Hz, so over a 1 s window every harmonic and every aliased
// component falls exactly on a 1 Hz FFT bin, and no alias lands within 150 Hz
// of a harmonic below the 139th.
// With --cpu, also times the processor (stereo, 512-sample blocks, 10 s of
// audio, best of 3) and writes cpu.csv.

#include "PluginProcessor.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
constexpr double kFs = 48000.0;
constexpr double kTone = 3109.0;
constexpr double kAmp = 0.1;
constexpr double kPi = 3.141592653589793;

void setParam (WDFDistortionProcessor& p, const char* id, float value)
{
    auto* param = p.getParameters().getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

std::unique_ptr<WDFDistortionProcessor> makeProcessor (int diode, int osIndex, int blockSize)
{
    auto p = std::make_unique<WDFDistortionProcessor>();
    setParam (*p, WDFDistortionProcessor::kInputId, 0.0f);
    setParam (*p, WDFDistortionProcessor::kDistortionId, 10.0f);
    setParam (*p, WDFDistortionProcessor::kOutputId, 10.0f);
    setParam (*p, WDFDistortionProcessor::kDiodeId, static_cast<float> (diode));
    setParam (*p, WDFDistortionProcessor::kOversamplingId, static_cast<float> (osIndex));
    p->setPlayConfigDetails (2, 2, kFs, blockSize);
    p->prepareToPlay (kFs, blockSize);
    return p;
}

void writeWavFloat (const std::string& path, const std::vector<float>& x, double fs)
{
    std::FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr)
        return;
    auto u32 = [f] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); };
    const auto dataBytes = static_cast<std::uint32_t> (x.size() * sizeof (float));
    std::fwrite ("RIFF", 1, 4, f);
    u32 (36 + dataBytes);
    std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16);
    u16 (3); // IEEE float
    u16 (1); // mono
    u32 (static_cast<std::uint32_t> (fs));
    u32 (static_cast<std::uint32_t> (fs) * 4);
    u16 (4);
    u16 (32);
    std::fwrite ("data", 1, 4, f);
    u32 (dataBytes);
    std::fwrite (x.data(), sizeof (float), x.size(), f);
    std::fclose (f);
}

// Processes `seconds` of the test tone in stereo; returns the left channel.
std::vector<float> render (WDFDistortionProcessor& p, int blockSize, double seconds)
{
    const int total = static_cast<int> (seconds * kFs);
    std::vector<float> out (static_cast<size_t> (total));
    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    for (int start = 0; start < total; start += blockSize)
    {
        const int n = std::min (blockSize, total - start);
        buffer.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i)
        {
            const auto x = static_cast<float> (kAmp * std::sin (2.0 * kPi * kTone * (start + i) / kFs));
            buffer.setSample (0, i, x);
            buffer.setSample (1, i, x);
        }
        p.processBlock (buffer, midi);
        for (int i = 0; i < n; ++i)
            out[static_cast<size_t> (start + i)] = buffer.getSample (0, i);
    }
    return out;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf (stderr, "usage: pedal_aliasing_render <output-dir> [--cpu]\n");
        return 2;
    }
    const std::string dir = argv[1];
    const bool timeIt = argc > 2 && std::string (argv[2]) == "--cpu";

    juce::ScopedJuceInitialiser_GUI juceInit;
    const char* diodeNames[] = { "si", "ge" };

    std::FILE* cpu = nullptr;
    if (timeIt)
    {
        cpu = std::fopen ((dir + "/cpu.csv").c_str(), "w");
        if (cpu != nullptr)
            std::fprintf (cpu, "diode,factor,latency_samples,seconds_per_second,ns_per_sample_per_channel\n");
    }

    for (int diode = 0; diode < 2; ++diode)
    {
        for (int osIndex = 0; osIndex < WDFDistortionProcessor::kNumOversamplingChoices; ++osIndex)
        {
            auto p = makeProcessor (diode, osIndex, 512);
            const auto y = render (*p, 512, 1.5);
            const int factor = 1 << osIndex;
            writeWavFloat (dir + "/" + diodeNames[diode] + "_" + std::to_string (factor) + "x.wav", y, kFs);

            if (cpu != nullptr)
            {
                constexpr double seconds = 10.0;
                double best = 1e30;
                for (int pass = 0; pass < 3; ++pass)
                {
                    auto q = makeProcessor (diode, osIndex, 512);
                    const auto t0 = std::chrono::steady_clock::now();
                    render (*q, 512, seconds);
                    const auto t1 = std::chrono::steady_clock::now();
                    best = std::min (best, std::chrono::duration<double> (t1 - t0).count());
                }
                // render() also generates the input sine; that cost is the same for all factors.
                const double perSecond = best / seconds;
                const double nsPerSample = best * 1e9 / (seconds * kFs * 2.0);
                std::fprintf (cpu, "%s,%d,%d,%.6f,%.1f\n", diodeNames[diode], factor, p->getLatencySamples(),
                              perSecond, nsPerSample);
                std::printf ("%s %dx: latency %d, %.2f %% of real time, %.0f ns/sample/channel\n",
                             diodeNames[diode], factor, p->getLatencySamples(), 100.0 * perSecond, nsPerSample);
            }
        }
    }

    if (cpu != nullptr)
        std::fclose (cpu);
    std::printf ("wrote renders to %s\n", dir.c_str());
    return 0;
}
