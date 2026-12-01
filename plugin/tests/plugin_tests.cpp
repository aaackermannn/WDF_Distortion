// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Headless tests of the JUCE processor (no host, no GUI):
//  * at 0 dB / 0 dB the plugin equals the bare WDF core (0 dBFS = 1 V);
//  * parameter changes do not click, at 44.1 / 48 / 96 kHz and odd block sizes;
//  * a hard gain step is detected by the same click metric (negative control);
//  * blocks larger than announced, mono layout, state save / restore.

#include "PluginProcessor.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

static int gFailures = 0;
static int gChecks = 0;

#define CHECK(cond)                                                                   \
    do                                                                                \
    {                                                                                 \
        ++gChecks;                                                                    \
        if (! (cond))                                                                 \
        {                                                                             \
            ++gFailures;                                                              \
            std::printf ("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
        }                                                                             \
    } while (false)

static constexpr double kPi = 3.141592653589793;

static void setParam (WDFDistortionProcessor& p, const char* id, float valueDb)
{
    auto* param = p.getParameters().getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (valueDb));
}

// Runs a stereo sine through the processor. onSample(n) may change parameters
// at block boundaries (it is called with the index of the first sample of each block).
static std::vector<float> run (WDFDistortionProcessor& p, double fs, int blockSize, double seconds,
                               double freq, double amp, const std::function<void (int)>& onBlock)
{
    const int total = static_cast<int> (seconds * fs);
    std::vector<float> out (static_cast<size_t> (total));
    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;

    for (int start = 0; start < total; start += blockSize)
    {
        const int n = std::min (blockSize, total - start);
        buffer.setSize (2, n, false, false, true);
        for (int i = 0; i < n; ++i)
        {
            const auto x = static_cast<float> (amp * std::sin (2.0 * kPi * freq * (start + i) / fs));
            buffer.setSample (0, i, x);
            buffer.setSample (1, i, x);
        }
        if (onBlock)
            onBlock (start);
        p.processBlock (buffer, midi);
        for (int i = 0; i < n; ++i)
            out[static_cast<size_t> (start + i)] = buffer.getSample (0, i);
    }
    return out;
}

// Peak sample-to-sample step |y[n] - y[n-1]| in [from, to).
static double peakStep (const std::vector<float>& y, int from, int to)
{
    double pk = 0.0;
    for (int n = std::max (from, 1); n < to; ++n)
        pk = std::max (pk, std::abs (static_cast<double> (y[size_t (n)]) - y[size_t (n - 1)]));
    return pk;
}

// Click metric: the largest sample-to-sample step in the transition window,
// divided by the largest step in steady state before and after the change.
// A click is a jump in value, so it shows up as a ratio well above 1; a smooth
// gain ramp stays at ~1. (A second-difference metric was tried first: it also
// flags the harmless change of slope where a dB ramp starts, ~1.8 at 96 kHz.)
static double clickRatio (const std::vector<float>& y, double fs, int change)
{
    const int w = static_cast<int> (0.15 * fs);
    const double before = peakStep (y, change - w, change);
    const double during = peakStep (y, change, change + w);
    const double after = peakStep (y, change + 2 * w, change + 3 * w);
    return during / std::max (before, after);
}

static std::unique_ptr<WDFDistortionProcessor> makeProcessor (double fs, int blockSize)
{
    auto p = std::make_unique<WDFDistortionProcessor>();
    p->setPlayConfigDetails (2, 2, fs, blockSize);
    p->prepareToPlay (fs, blockSize);
    return p;
}

static void testMatchesCore()
{
    // 0 dB / 0 dB: output must equal float(WDF(double(x))) exactly.
    const double fs = 96000.0;
    auto p = makeProcessor (fs, 512);
    const auto y = run (*p, fs, 512, 0.5, 440.0, 1.5, {});

    wdf::DiodeClipperWDF core;
    core.prepare (fs);
    core.reset();
    double maxDiff = 0.0;
    for (size_t n = 0; n < y.size(); ++n)
    {
        const auto x = static_cast<float> (1.5 * std::sin (2.0 * kPi * 440.0 * static_cast<double> (n) / fs));
        const auto ref = static_cast<float> (core.processSample (static_cast<double> (x)));
        maxDiff = std::max (maxDiff, static_cast<double> (std::abs (y[n] - ref)));
    }
    std::printf ("plugin vs core at 0 dB / 0 dB: max |diff| = %g\n", maxDiff);
    CHECK (maxDiff == 0.0);
}

static void testNoClicks()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        for (int bs : { 512, 37 })
        {
            const int change = static_cast<int> (0.5 * fs) / bs * bs; // a block boundary near 0.5 s

            // Output step 0 dB -> -12 dB, input at 0 dB (almost sinusoidal output).
            {
                auto p = makeProcessor (fs, bs);
                const auto y = run (*p, fs, bs, 1.2, 220.0, 0.5, [&] (int s) {
                    if (s == change)
                        setParam (*p, WDFDistortionProcessor::kOutputId, -12.0f);
                });
                const double r = clickRatio (y, fs, change);
                std::printf ("fs %6.0f  block %3d  output 0 -> -12 dB: click ratio %.2f\n", fs, bs, r);
                CHECK (r < 1.1);
            }

            // Input step 0 dB -> +6 dB (drives the diodes harder).
            {
                auto p = makeProcessor (fs, bs);
                const auto y = run (*p, fs, bs, 1.2, 220.0, 0.5, [&] (int s) {
                    if (s == change)
                        setParam (*p, WDFDistortionProcessor::kInputId, 6.0f);
                });
                const double r = clickRatio (y, fs, change);
                std::printf ("fs %6.0f  block %3d  input  0 -> +6 dB : click ratio %.2f\n", fs, bs, r);
                CHECK (r < 1.1);
            }

            // Finite output at extreme settings.
            {
                auto p = makeProcessor (fs, bs);
                setParam (*p, WDFDistortionProcessor::kInputId, 36.0f);
                setParam (*p, WDFDistortionProcessor::kOutputId, 12.0f);
                const auto y = run (*p, fs, bs, 0.3, 220.0, 1.0, {});
                bool finite = true;
                float peak = 0.0f;
                for (float v : y)
                {
                    finite = finite && std::isfinite (v);
                    peak = std::max (peak, std::abs (v));
                }
                CHECK (finite);
                CHECK (peak < 4.0f); // ~0.8 V clipped * +12 dB
            }
        }
    }
}

static void testNegativeControl()
{
    // The click metric must flag a hard gain step: apply an unsmoothed
    // 0 -> -12 dB step to a steady output and to the WDF input.
    const double fs = 48000.0;
    const int change = 24000;

    auto p = makeProcessor (fs, 512);
    auto y = run (*p, fs, 512, 1.2, 220.0, 0.5, {});
    // Put the step where the signal is large, as a host automation jump would.
    int at = change;
    while (std::abs (y[size_t (at)]) < 0.15f)
        ++at;
    for (size_t n = size_t (at); n < y.size(); ++n)
        y[n] *= 0.25f;
    const double rOut = clickRatio (y, fs, change);

    wdf::DiodeClipperWDF core;
    core.prepare (fs);
    std::vector<float> z (y.size());
    for (size_t n = 0; n < z.size(); ++n)
    {
        const double g = n >= size_t (at) ? 2.0 : 1.0;
        z[n] = static_cast<float> (core.processSample (g * 0.5 * std::sin (2.0 * kPi * 220.0 * double (n) / fs)));
    }
    const double rIn = clickRatio (z, fs, change);

    std::printf ("negative control (hard step): output %.1f, input %.1f\n", rOut, rIn);
    CHECK (rOut > 3.0);
    CHECK (rIn > 3.0);
}

static void testHostQuirks()
{
    // Blocks larger than announced in prepareToPlay.
    {
        auto p = makeProcessor (48000.0, 64);
        const auto y = run (*p, 48000.0, 1000, 0.2, 220.0, 0.8, {});
        bool finite = true;
        for (float v : y)
            finite = finite && std::isfinite (v);
        CHECK (finite);
    }

    // Mono layout.
    {
        WDFDistortionProcessor p;
        juce::AudioProcessor::BusesLayout mono;
        mono.inputBuses.add (juce::AudioChannelSet::mono());
        mono.outputBuses.add (juce::AudioChannelSet::mono());
        CHECK (p.setBusesLayout (mono));
        p.prepareToPlay (44100.0, 256);
        juce::AudioBuffer<float> buffer (1, 256);
        juce::MidiBuffer midi;
        for (int i = 0; i < 256; ++i)
            buffer.setSample (0, i, 0.5f * std::sin (0.1f * float (i)));
        p.processBlock (buffer, midi);
        CHECK (std::isfinite (buffer.getSample (0, 255)));
    }

    // Unsupported layout is rejected.
    {
        WDFDistortionProcessor p;
        juce::AudioProcessor::BusesLayout bad;
        bad.inputBuses.add (juce::AudioChannelSet::mono());
        bad.outputBuses.add (juce::AudioChannelSet::stereo());
        CHECK (! p.checkBusesLayoutSupported (bad));
    }

    // State save / restore.
    {
        WDFDistortionProcessor a;
        setParam (a, WDFDistortionProcessor::kInputId, 12.5f);
        setParam (a, WDFDistortionProcessor::kOutputId, -7.0f);
        juce::MemoryBlock state;
        a.getStateInformation (state);

        WDFDistortionProcessor b;
        b.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        CHECK (std::abs (b.getParameters().getRawParameterValue (WDFDistortionProcessor::kInputId)->load() - 12.5f) < 1e-4f);
        CHECK (std::abs (b.getParameters().getRawParameterValue (WDFDistortionProcessor::kOutputId)->load() + 7.0f) < 1e-4f);
    }

    // No latency.
    {
        auto p = makeProcessor (44100.0, 128);
        CHECK (p->getLatencySamples() == 0);
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juce;

    testMatchesCore();
    testNoClicks();
    testNegativeControl();
    testHostQuirks();

    std::printf ("%d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
