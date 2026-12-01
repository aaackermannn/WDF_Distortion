// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Headless tests of the JUCE processor (no host, no GUI):
//  * the plugin equals the pedal core (pedal::DistortionPlus) bit for bit (0 dBFS = 1 V);
//  * changes of Input, Distortion, Output and Diode do not click, at
//    44.1 / 48 / 96 kHz and odd block sizes;
//  * a hard gain step is detected by the same click metric (negative control);
//  * oversampling: reported latency equals the real delay; switching factors;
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

static void setParam (WDFDistortionProcessor& p, const char* id, float value)
{
    auto* param = p.getParameters().getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

// Runs a stereo sine through the processor. onBlock(n) may change parameters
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
// change stays at ~1. (A second-difference metric was tried first: it also
// flags the harmless change of slope where a dB ramp starts, ~1.8 at 96 kHz.)
static double clickRatio (const std::vector<float>& y, double fs, int change)
{
    const int w = static_cast<int> (0.15 * fs);
    const double before = peakStep (y, change - w, change);
    const double during = peakStep (y, change, change + w);
    const double after = peakStep (y, change + 2 * w, change + 3 * w);
    return during / std::max (before, after);
}

static std::unique_ptr<WDFDistortionProcessor> makeProcessor (double fs, int blockSize,
                                                               const std::function<void (WDFDistortionProcessor&)>& init = {})
{
    auto p = std::make_unique<WDFDistortionProcessor>();
    if (init)
        init (*p);
    p->setPlayConfigDetails (2, 2, fs, blockSize);
    p->prepareToPlay (fs, blockSize);
    return p;
}

static void testMatchesCore()
{
    // Default settings (Input 0 dB, Distortion 5, Output 7, Ge) without
    // oversampling: the plugin must equal float(core(double(x))) exactly.
    const double fs = 96000.0;
    auto p = makeProcessor (fs, 512, [] (WDFDistortionProcessor& proc) {
        setParam (proc, WDFDistortionProcessor::kOversamplingId, 0.0f); // 1x
    });
    const auto y = run (*p, fs, 512, 0.5, 440.0, 0.2, {});

    pedal::DistortionPlus core;
    core.setDistortion (0.5);
    core.setOutput (0.7);
    core.setDiode (wdf::DiodeType::Ge1N34A);
    core.prepare (fs);
    double maxDiff = 0.0;
    for (size_t n = 0; n < y.size(); ++n)
    {
        const auto x = static_cast<float> (0.2 * std::sin (2.0 * kPi * 440.0 * static_cast<double> (n) / fs));
        const auto ref = static_cast<float> (core.processSample (static_cast<double> (x)));
        maxDiff = std::max (maxDiff, static_cast<double> (std::abs (y[n] - ref)));
    }
    std::printf ("plugin vs pedal core at default settings: max |diff| = %g\n", maxDiff);
    CHECK (maxDiff == 0.0);
}

struct ParamChange
{
    const char* name;
    const char* id;
    float from;
    float to;
};

static void testNoClicks()
{
    const ParamChange changes[] = {
        { "input  0 -> +6 dB  ", WDFDistortionProcessor::kInputId, 0.0f, 6.0f },
        { "distortion 2 -> 8  ", WDFDistortionProcessor::kDistortionId, 2.0f, 8.0f },
        { "output 7 -> 3      ", WDFDistortionProcessor::kOutputId, 7.0f, 3.0f },
        { "diode Ge -> Si     ", WDFDistortionProcessor::kDiodeId, 1.0f, 0.0f },
    };

    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        for (int bs : { 512, 37 })
        {
            const int change = static_cast<int> (0.5 * fs) / bs * bs; // a block boundary near 0.5 s

            for (const auto& c : changes)
            {
                auto p = makeProcessor (fs, bs, [&] (WDFDistortionProcessor& proc) { setParam (proc, c.id, c.from); });
                const auto y = run (*p, fs, bs, 1.2, 220.0, 0.05, [&] (int s) {
                    if (s == change)
                        setParam (*p, c.id, c.to);
                });
                const double r = clickRatio (y, fs, change);
                std::printf ("fs %6.0f  block %3d  %s: click ratio %.2f\n", fs, bs, c.name, r);
                CHECK (r < 1.1);
            }

            // Finite, bounded output at the extreme settings.
            {
                auto p = makeProcessor (fs, bs, [] (WDFDistortionProcessor& proc) {
                    setParam (proc, WDFDistortionProcessor::kInputId, 24.0f);
                    setParam (proc, WDFDistortionProcessor::kDistortionId, 10.0f);
                    setParam (proc, WDFDistortionProcessor::kOutputId, 10.0f);
                    setParam (proc, WDFDistortionProcessor::kDiodeId, 0.0f);
                });
                const auto y = run (*p, fs, bs, 0.3, 220.0, 1.0, {});
                bool finite = true;
                float peak = 0.0f;
                for (float v : y)
                {
                    finite = finite && std::isfinite (v);
                    peak = std::max (peak, std::abs (v));
                }
                CHECK (finite);
                CHECK (peak < 1.0f); // the diodes keep the pedal output below ~0.6 V
            }
        }
    }
}

static void testNegativeControl()
{
    // The click metric must flag a hard gain step: apply an unsmoothed
    // 1 -> 0.25 step to a steady output, and an unsmoothed x4 step to the
    // input of the pedal core.
    const double fs = 48000.0;
    const int change = 24000;

    auto p = makeProcessor (fs, 512);
    auto y = run (*p, fs, 512, 1.2, 220.0, 0.05, {});
    float peak = 0.0f;
    for (int n = change - 4800; n < change; ++n)
        peak = std::max (peak, std::abs (y[size_t (n)]));
    int at = change;
    while (std::abs (y[size_t (at)]) < 0.5f * peak)
        ++at;
    for (size_t n = size_t (at); n < y.size(); ++n)
        y[n] *= 0.25f;
    const double rOut = clickRatio (y, fs, change);

    // In the clipping region the pedal compresses an input step, so the input
    // control runs in the linear region (Distortion 0, 2 mV), and the step is
    // placed at a peak of the input sine.
    int atIn = change;
    while (std::sin (2.0 * kPi * 220.0 * atIn / fs) < 0.99)
        ++atIn;
    pedal::DistortionPlus core;
    core.setDistortion (0.0);
    core.setOutput (1.0);
    core.prepare (fs);
    std::vector<float> z (y.size());
    for (size_t n = 0; n < z.size(); ++n)
    {
        const double g = n >= size_t (atIn) ? 4.0 : 1.0;
        z[n] = static_cast<float> (core.processSample (g * 0.002 * std::sin (2.0 * kPi * 220.0 * double (n) / fs)));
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
        setParam (a, WDFDistortionProcessor::kDistortionId, 8.25f);
        setParam (a, WDFDistortionProcessor::kOutputId, 3.5f);
        setParam (a, WDFDistortionProcessor::kDiodeId, 0.0f);
        setParam (a, WDFDistortionProcessor::kOversamplingId, 3.0f);
        juce::MemoryBlock state;
        a.getStateInformation (state);

        WDFDistortionProcessor b;
        b.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        auto value = [&] (const char* id) { return b.getParameters().getRawParameterValue (id)->load(); };
        CHECK (std::abs (value (WDFDistortionProcessor::kInputId) - 12.5f) < 1e-4f);
        CHECK (std::abs (value (WDFDistortionProcessor::kDistortionId) - 8.25f) < 1e-4f);
        CHECK (std::abs (value (WDFDistortionProcessor::kOutputId) - 3.5f) < 1e-4f);
        CHECK (value (WDFDistortionProcessor::kDiodeId) == 0.0f);
        CHECK (value (WDFDistortionProcessor::kOversamplingId) == 3.0f);
    }

    // No latency without oversampling.
    {
        auto p = makeProcessor (44100.0, 128, [] (WDFDistortionProcessor& proc) {
            setParam (proc, WDFDistortionProcessor::kOversamplingId, 0.0f);
        });
        CHECK (p->getLatencySamples() == 0);
    }
}

static void testOversampling()
{
    const double fs = 48000.0;
    auto linearSettings = [] (int osIndex) {
        return [osIndex] (WDFDistortionProcessor& proc) {
            setParam (proc, WDFDistortionProcessor::kDistortionId, 0.0f);
            setParam (proc, WDFDistortionProcessor::kOutputId, 10.0f);
            setParam (proc, WDFDistortionProcessor::kDiodeId, 0.0f);
            setParam (proc, WDFDistortionProcessor::kOversamplingId, static_cast<float> (osIndex));
        };
    };

    // Reference: 1x, linear region (2 mV, 1 kHz).
    auto p1 = makeProcessor (fs, 512, linearSettings (0));
    CHECK (p1->getLatencySamples() == 0);
    const auto y1 = run (*p1, fs, 512, 0.5, 1000.0, 0.002, {});
    float peak = 0.0f;
    for (size_t n = y1.size() / 2; n < y1.size(); ++n)
        peak = std::max (peak, std::abs (y1[n]));

    for (int idx = 1; idx < WDFDistortionProcessor::kNumOversamplingChoices; ++idx)
    {
        auto p = makeProcessor (fs, 512, linearSettings (idx));
        const int latency = p->getLatencySamples();
        const auto y = run (*p, fs, 512, 0.5, 1000.0, 0.002, {});

        // The reported latency must be the real delay: y[n + latency] ~ y1[n].
        double maxDiff = 0.0;
        for (size_t n = y1.size() / 2; n + size_t (latency) < y.size(); ++n)
            maxDiff = std::max (maxDiff, static_cast<double> (std::abs (y[n + size_t (latency)] - y1[n])));
        std::printf ("oversampling %dx: latency %d samples, max |aligned diff| / peak = %.2e\n",
                     1 << idx, latency, maxDiff / peak);
        CHECK (latency > 0);
        CHECK (maxDiff < 0.01 * peak);
    }

    // Switching the factor while playing: finite output, latency follows.
    {
        auto p = makeProcessor (fs, 256);
        const auto y = run (*p, fs, 256, 1.0, 220.0, 0.1, [&] (int s) {
            if (s == 256 * 40)
                setParam (*p, WDFDistortionProcessor::kOversamplingId, 3.0f);
            if (s == 256 * 120)
                setParam (*p, WDFDistortionProcessor::kOversamplingId, 0.0f);
        });
        bool finite = true;
        for (float v : y)
            finite = finite && std::isfinite (v);
        CHECK (finite);
        CHECK (p->getLatencySamples() == 0);
    }

    // 8x with blocks much larger than announced.
    {
        auto p = makeProcessor (fs, 64, [] (WDFDistortionProcessor& proc) {
            setParam (proc, WDFDistortionProcessor::kOversamplingId, 3.0f);
        });
        const auto y = run (*p, fs, 2048, 0.3, 220.0, 0.5, {});
        bool finite = true;
        for (float v : y)
            finite = finite && std::isfinite (v);
        CHECK (finite);
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juce;

    testMatchesCore();
    testNoClicks();
    testNegativeControl();
    testOversampling();
    testHostQuirks();

    std::printf ("%d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
