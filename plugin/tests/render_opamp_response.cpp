// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Measures the frequency response of the C++ op-amp stage (linear part of the
// pedal) from its impulse response, for several Distortion settings and sample
// rates, and writes "fs,d,f,re,im" as CSV. compare_opamp.py checks it against
// the analytic transfer function.

#include "pedal/OpAmpStage.h"

#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf (stderr, "usage: pedal_opamp_response <output.csv>\n");
        return 2;
    }

    std::FILE* f = std::fopen (argv[1], "w");
    if (f == nullptr)
        return 1;
    std::fprintf (f, "fs,d,f,re,im\n");

    constexpr double pi = 3.141592653589793;
    constexpr int numFreqs = 120;
    constexpr int length = 1 << 18; // long enough for the 3 Hz pole at minimum gain to decay

    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        for (double d : { 0.0, 0.25, 0.5, 0.75, 1.0 })
        {
            pedal::OpAmpStage stage;
            stage.prepare (fs);
            stage.setDistortion (d);
            stage.reset();

            std::vector<double> h (length);
            for (int n = 0; n < length; ++n)
                h[static_cast<size_t> (n)] = stage.process (n == 0 ? 1.0 : 0.0);

            const double fLo = 10.0, fHi = 0.45 * fs;
            for (int k = 0; k < numFreqs; ++k)
            {
                const double freq = fLo * std::pow (fHi / fLo, k / double (numFreqs - 1));
                const double w = 2.0 * pi * freq / fs;
                // H(e^jw) = sum h[n] e^{-jwn}, with the rotation recomputed every 4096 samples.
                std::complex<double> acc = 0.0;
                for (int n0 = 0; n0 < length; n0 += 4096)
                {
                    std::complex<double> rot = std::polar (1.0, -w * n0);
                    const std::complex<double> step = std::polar (1.0, -w);
                    for (int n = n0; n < n0 + 4096; ++n)
                    {
                        acc += h[static_cast<size_t> (n)] * rot;
                        rot *= step;
                    }
                }
                std::fprintf (f, "%.0f,%.2f,%.10g,%.17g,%.17g\n", fs, d, freq, acc.real(), acc.imag());
            }
        }
    }

    std::fclose (f);
    std::printf ("wrote %s\n", argv[1]);
    return 0;
}
