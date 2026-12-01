// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Phase 6: accuracy and speed of the diode solvers.
//
//   wdf_bench_solvers <output-dir> [--time]
//
// Writes, per solver:
//   ref_<solver>.csv   clipper output for the reference signal of finalCode.m
//                      (96 kHz, 440 Hz, 1.5 V, 1 s, Si 1N914) -> compared with
//                      Simscape by analysis/solvers/solvers.py
// and the summary files
//   static.csv   max |b - b_exact| of the scattering function on a dense grid
//   dynamic.csv  max |vout - vout_exact| for the reference signal and for a
//                strongly driven Ge clipper (4.5 V, 1 kHz, 192 kHz)
//   timing.csv   (--time) ns per reflect() on the reference wave sequence,
//                ns per clipper sample, ns per pedal sample at 4x (192 kHz)
// "exact" is the Lambert W (Fritsch) solver, the port of the reference code.

#include "pedal/DistortionPlus.h"
#include "wdf/DiodeClipperWDF.h"
#include "wdf/DiodeModels.h"
#include "wdf/DiodeSolvers.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
constexpr double kPi = 3.141592653589793;
const wdf::SolverType kSolvers[] = { wdf::SolverType::LambertWFritsch, wdf::SolverType::WrightOmega3,
                                     wdf::SolverType::WrightOmega4, wdf::SolverType::NewtonRaphson,
                                     wdf::SolverType::Table };

// Wraps a solver and records every incident wave (to get a realistic input
// sequence for the timing of reflect()).
class RecordingSolver final : public wdf::DiodeSolver
{
public:
    explicit RecordingSolver (std::vector<double>& out) : out_ (out) {}
    void prepare (double z, const wdf::DiodeParams& p) noexcept override { inner_.prepare (z, p); }
    double reflect (double a) const noexcept override
    {
        out_.push_back (a);
        return inner_.reflect (a);
    }

private:
    std::vector<double>& out_;
    wdf::LambertWFritschSolver inner_;
};

std::vector<double> sine (double fs, double f0, double amp, double seconds)
{
    const auto n = static_cast<size_t> (std::llround (seconds * fs)) + 1;
    std::vector<double> x (n);
    for (size_t k = 0; k < n; ++k)
        x[k] = amp * std::sin (2.0 * kPi * f0 * (static_cast<double> (k) * (1.0 / fs)));
    return x;
}

std::vector<double> runClipper (wdf::SolverType t, const wdf::DiodeParams& d, double fs, const std::vector<double>& x)
{
    wdf::DiodeClipperWDF c;
    c.setDiodeParams (d);
    c.setSolver (wdf::makeSolver (t));
    c.prepare (fs);
    c.reset();
    std::vector<double> y (x.size());
    for (size_t k = 0; k < x.size(); ++k)
        y[k] = c.processSample (x[k]);
    return y;
}

double maxAbsDiff (const std::vector<double>& a, const std::vector<double>& b)
{
    double m = 0.0;
    for (size_t k = 0; k < a.size(); ++k)
        m = std::max (m, std::abs (a[k] - b[k]));
    return m;
}

template <typename F>
double bestNs (F&& body, double count, int passes)
{
    double best = 1e30;
    for (int p = 0; p < passes; ++p)
    {
        const auto t0 = std::chrono::steady_clock::now();
        body();
        const auto t1 = std::chrono::steady_clock::now();
        best = std::min (best, std::chrono::duration<double, std::nano> (t1 - t0).count() / count);
    }
    return best;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::fprintf (stderr, "usage: wdf_bench_solvers <output-dir> [--time]\n");
        return 2;
    }
    const std::string dir = argv[1];
    const bool timeIt = argc > 2 && std::string (argv[2]) == "--time";

    // ---- Reference signal and exact (Fritsch) outputs --------------------------
    const auto xRef = sine (96e3, 440.0, 1.5, 1.0);
    const auto yRefExact = runClipper (wdf::SolverType::LambertWFritsch, wdf::kDiode1N914, 96e3, xRef);
    const auto xGe = sine (192e3, 1000.0, 4.5, 0.2);
    const auto yGeExact = runClipper (wdf::SolverType::LambertWFritsch, wdf::kDiode1N34A, 192e3, xGe);

    // Incident-wave sequence of the reference run, for timing reflect().
    std::vector<double> waves;
    waves.reserve (xRef.size());
    {
        wdf::DiodeClipperWDF c;
        c.setSolver (std::make_unique<RecordingSolver> (waves));
        c.prepare (96e3);
        c.reset();
        for (double v : xRef)
            c.processSample (v);
    }

    std::FILE* fs = std::fopen ((dir + "/static.csv").c_str(), "w");
    std::FILE* fd = std::fopen ((dir + "/dynamic.csv").c_str(), "w");
    std::FILE* ft = timeIt ? std::fopen ((dir + "/timing.csv").c_str(), "w") : nullptr;
    if (fs == nullptr || fd == nullptr)
        return 1;
    std::fprintf (fs, "solver,diode,fs,max_abs_err_b\n");
    std::fprintf (fd, "solver,max_abs_err_ref_si,max_abs_err_ge_drive\n");
    if (ft != nullptr)
        std::fprintf (ft, "solver,ns_per_reflect,ns_per_clipper_sample,ns_per_pedal_sample_4x,newton_mean_iterations,newton_max_iterations\n");

    for (auto t : kSolvers)
    {
        const std::string name = wdf::solverName (t);

        // Static accuracy of b(a), a in [-20, 20] V, for both diodes and two rates.
        for (auto diode : { wdf::DiodeType::Si1N914, wdf::DiodeType::Ge1N34A })
        {
            for (double rate : { 96e3, 384e3 })
            {
                wdf::DiodeClipperWDF c; // only used to get Z1 at this rate
                c.prepare (rate);
                const double z1 = c.getPortResistance (1);
                auto s = wdf::makeSolver (t);
                wdf::LambertWFritschSolver exact;
                s->prepare (z1, wdf::diodeParams (diode));
                exact.prepare (z1, wdf::diodeParams (diode));
                double m = 0.0;
                for (int i = -200000; i <= 200000; ++i)
                {
                    const double a = i * 1e-4;
                    m = std::max (m, std::abs (s->reflect (a) - exact.reflect (a)));
                }
                std::fprintf (fs, "%s,%s,%.0f,%.6e\n", name.c_str(),
                              diode == wdf::DiodeType::Si1N914 ? "si" : "ge", rate, m);
            }
        }

        // Reference render (written for the Simscape comparison) and Ge drive.
        const auto yRef = runClipper (t, wdf::kDiode1N914, 96e3, xRef);
        const auto yGe = runClipper (t, wdf::kDiode1N34A, 192e3, xGe);
        std::fprintf (fd, "%s,%.6e,%.6e\n", name.c_str(), maxAbsDiff (yRef, yRefExact), maxAbsDiff (yGe, yGeExact));

        std::FILE* fr = std::fopen ((dir + "/ref_" + name + ".csv").c_str(), "w");
        if (fr != nullptr)
        {
            std::fprintf (fr, "n,vout\n");
            for (size_t k = 0; k < yRef.size(); ++k)
                std::fprintf (fr, "%zu,%.17g\n", k, yRef[k]);
            std::fclose (fr);
        }

        if (ft != nullptr)
        {
            auto s = wdf::makeSolver (t);
            wdf::DiodeClipperWDF probe;
            probe.prepare (96e3);
            s->prepare (probe.getPortResistance (1), wdf::kDiode1N914);
            volatile double sink = 0.0;
            const double nsReflect = bestNs ([&] {
                double acc = 0.0;
                for (double a : waves)
                    acc += s->reflect (a);
                sink = sink + acc;
            }, static_cast<double> (waves.size()), 30);

            wdf::DiodeClipperWDF c;
            c.setSolver (wdf::makeSolver (t));
            c.prepare (96e3);
            const double nsClipper = bestNs ([&] {
                c.reset();
                double acc = 0.0;
                for (double v : xRef)
                    acc += c.processSample (v);
                sink = sink + acc;
            }, static_cast<double> (xRef.size()), 30);

            // Full pedal at 4x of 48 kHz, Distortion 10, Ge, guitar-level input.
            pedal::DistortionPlus p;
            p.setSolverType (t);
            p.setDiode (wdf::DiodeType::Ge1N34A);
            p.setDistortion (1.0);
            p.setOutput (1.0);
            p.prepare (192e3);
            const auto xPedal = sine (192e3, 220.0, 0.1, 0.5);
            const double nsPedal = bestNs ([&] {
                p.reset();
                double acc = 0.0;
                for (double v : xPedal)
                    acc += p.processSample (v);
                sink = sink + acc;
            }, static_cast<double> (xPedal.size()), 10);

            // Newton iterations on the reference wave sequence.
            double meanIt = 0.0;
            int maxIt = 0;
            if (t == wdf::SolverType::NewtonRaphson)
            {
                wdf::NewtonRaphsonSolver nr;
                nr.prepare (probe.getPortResistance (1), wdf::kDiode1N914);
                for (double a : waves)
                {
                    nr.reflect (a);
                    meanIt += nr.lastIterations();
                    maxIt = std::max (maxIt, nr.lastIterations());
                }
                meanIt /= static_cast<double> (waves.size());
            }

            std::fprintf (ft, "%s,%.2f,%.2f,%.2f,%.3f,%d\n", name.c_str(), nsReflect, nsClipper, nsPedal, meanIt, maxIt);
            std::printf ("%-16s reflect %6.1f ns   clipper %6.1f ns/sample   pedal@4x %6.1f ns/sample\n",
                         name.c_str(), nsReflect, nsClipper, nsPedal);
        }
    }

    std::fclose (fs);
    std::fclose (fd);
    if (ft != nullptr)
        std::fclose (ft);
    std::printf ("wrote solver results to %s\n", dir.c_str());
    return 0;
}
