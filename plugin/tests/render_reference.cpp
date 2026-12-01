// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Renders the reference test signal of finalCode.m (96 kHz, 440 Hz sine,
// 1.5 V, 1 s) through the C++ WDF and writes "n,vin,vout" as CSV with
// round-trip precision. compare_render.py checks it against the Python port
// and the Simscape ground truth.

#include "wdf/DiodeClipperWDF.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf (stderr, "usage: wdf_render <output.csv>\n");
        return 2;
    }

    constexpr double fs = 96e3;
    constexpr double stopTime = 1.0;
    constexpr double f0 = 440.0;
    constexpr double amplitude = 1.5;
    constexpr double pi = 3.141592653589793;

    const double ts = 1.0 / fs;
    const auto n = static_cast<std::size_t> (std::llround (stopTime / ts)) + 1;

    std::vector<double> vin (n), vout (n);
    for (std::size_t k = 0; k < n; ++k)
        vin[k] = amplitude * std::sin (2.0 * pi * f0 * (static_cast<double> (k) * ts));

    wdf::DiodeClipperWDF clipper;
    clipper.prepare (fs);
    clipper.reset();
    for (std::size_t k = 0; k < n; ++k)
        vout[k] = clipper.processSample (vin[k]);

    // Rough timing of the per-sample cost (best of several passes).
    double bestNs = 1e30;
    volatile double sink = 0.0;
    for (int pass = 0; pass < 20; ++pass)
    {
        clipper.reset();
        const auto t0 = std::chrono::steady_clock::now();
        double acc = 0.0;
        for (std::size_t k = 0; k < n; ++k)
            acc += clipper.processSample (vin[k]);
        const auto t1 = std::chrono::steady_clock::now();
        sink = sink + acc;
        bestNs = std::min (bestNs, std::chrono::duration<double, std::nano> (t1 - t0).count() / static_cast<double> (n));
    }

    std::FILE* f = std::fopen (argv[1], "w");
    if (f == nullptr)
    {
        std::fprintf (stderr, "cannot open %s\n", argv[1]);
        return 1;
    }
    std::fprintf (f, "n,vin,vout\n");
    for (std::size_t k = 0; k < n; ++k)
        std::fprintf (f, "%zu,%.17g,%.17g\n", k, vin[k], vout[k]);
    std::fclose (f);

    std::printf ("rendered %zu samples to %s\n", n, argv[1]);
    std::printf ("Z1 = %.12g Ohm\n", clipper.getPortResistance (1));
    std::printf ("processSample: %.1f ns/sample (best of 20 passes, Lambert W Fritsch)\n", bestNs);
    return 0;
}
