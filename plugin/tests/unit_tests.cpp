// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Unit tests for the WDF core (no JUCE, no test framework).

#include "wdf/DiodeClipperWDF.h"
#include "wdf/LambertW.h"
#include "pedal/DistortionPlus.h"
#include "wdf/DiodeSolvers.h"

#include <string>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>

// ---- Allocation counter: processSample() must not allocate ------------------
static int gAllocations = 0;

void* operator new (std::size_t size)
{
    ++gAllocations;
    if (void* p = std::malloc (size == 0 ? 1 : size))
        return p;
    throw std::bad_alloc();
}

void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

// ---- Minimal checking --------------------------------------------------------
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

static bool closeRel (double a, double b, double tol)
{
    return std::abs (a - b) <= tol * std::max (std::abs (b), 1e-300);
}

// ---- Tests -------------------------------------------------------------------
static void testLambertW()
{
    // Reference values from scipy.special.lambertw (principal branch).
    struct Case { double x, w; };
    const Case cases[] = {
        { 1e-3, 0.000999001497338531 },
        { 0.1, 0.09127652716086226 },
        { 1.0, 0.5671432904097838 },
        { 2.718281828459045, 1.0 },
        { 5.0, 1.3267246652422002 },
        { 10.0, 1.7455280027406994 },
        { 100.0, 3.38563014029005 },
        { 1e6, 11.383358086140053 },
        { 1e300, 684.2472086297608 },
    };

    CHECK (wdf::lambertWFritsch (0.0) == 0.0);

    for (const auto& c : cases)
    {
        CHECK (closeRel (wdf::lambertWFritsch (c.x), c.w, 1e-13));
        CHECK (closeRel (wdf::lambertWFritschFromLog (std::log (c.x)), c.w, 1e-13));
    }

    // Log-domain path beyond the range of double: W(e^L) for L = 1000, 1e5.
    // W satisfies ln W + W = L.
    for (double lnX : { 1000.0, 1e5 })
    {
        const double w = wdf::lambertWFritschFromLog (lnX);
        CHECK (std::isfinite (w));
        CHECK (closeRel (std::log (w) + w, lnX, 1e-14));
    }
}

static void testDiodeSolver()
{
    wdf::DiodeClipperWDF clipper;
    clipper.prepare (96000.0);
    const double z1 = clipper.getPortResistance (1);

    wdf::LambertWFritschSolver s;
    s.prepare (z1, wdf::DiodeParams {});

    CHECK (s.reflect (0.0) == 0.0);

    // Odd symmetry, finite output and a plausible diode voltage v = (a + b) / 2
    // over a wide range, including the overflow guard (|a| > ~31.7 V).
    double previousV = 0.0;
    for (double a : { 1e-6, 1e-3, 0.1, 1.0, 5.0, 10.0, 31.0, 32.0, 100.0, 1e3, 1e5 })
    {
        const double b = s.reflect (a);
        const double v = 0.5 * (a + b);
        CHECK (std::isfinite (b));
        CHECK (s.reflect (-a) == -b);
        CHECK (v > 0.0 && v < 2.0);
        CHECK (v > previousV); // monotonic
        previousV = v;
    }

    // Continuity across the switch to the log-domain path.
    const double eta = wdf::DiodeParams {}.eta * wdf::DiodeParams {}.Vt;
    const double aSwitch = wdf::LambertWFritschSolver::kMaxExponent * eta - z1 * wdf::DiodeParams {}.Is;
    const double below = s.reflect (aSwitch * (1.0 - 1e-12));
    const double above = s.reflect (aSwitch * (1.0 + 1e-12));
    CHECK (std::abs (above - below) < 1e-9);
}

static double runSine (wdf::DiodeClipperWDF& c, double fs, double amp, int n, double* peak)
{
    double acc = 0.0;
    double pk = 0.0;
    for (int k = 0; k < n; ++k)
    {
        const double y = c.processSample (amp * std::sin (2.0 * 3.141592653589793 * 440.0 * k / fs));
        acc += y;
        pk = std::max (pk, std::abs (y));
        if (! std::isfinite (y))
            return NAN;
    }
    *peak = pk;
    return acc;
}

static void testClipper()
{
    wdf::DiodeClipperWDF c;

    // Silence in, silence out.
    c.prepare (48000.0);
    c.reset();
    for (int k = 0; k < 1000; ++k)
        CHECK (c.processSample (0.0) == 0.0);

    // reset() makes the output reproducible.
    double p1 = 0.0, p2 = 0.0;
    c.reset();
    const double r1 = runSine (c, 48000.0, 1.5, 4800, &p1);
    c.reset();
    const double r2 = runSine (c, 48000.0, 1.5, 4800, &p2);
    CHECK (r1 == r2);

    // Common sample rates and large inputs: finite, clipped output.
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0, 384000.0 })
    {
        for (double amp : { 0.01, 1.5, 9.0, 100.0, 1000.0 })
        {
            c.prepare (fs);
            c.reset();
            double peak = 0.0;
            const double r = runSine (c, fs, amp, static_cast<int> (fs / 10), &peak);
            CHECK (std::isfinite (r));
            CHECK (peak < 1.5); // the diodes keep the output below ~1 V
        }
    }

    // Small signals pass almost linearly through the R1 / Rout divider:
    // 10 mV at 440 Hz -> 10 mV * Rout / (Rin + R1 + Rout) = 5.000 mV in steady
    // state. The first 0.5 s are skipped: C1 charges with tau = C1 (R1 + Rout) = 20 ms.
    {
        c.prepare (96000.0);
        c.reset();
        double peak = 0.0;
        runSine (c, 96000.0, 0.01, 48000, &peak);
        runSine (c, 96000.0, 0.01, 9600, &peak); // continues the same phase (48000 = 220 periods)
        CHECK (peak > 0.00498 && peak < 0.00501);
    }

    // processSample() does not allocate.
    c.prepare (96000.0);
    c.reset();
    const int before = gAllocations;
    double peak = 0.0;
    runSine (c, 96000.0, 5.0, 96000, &peak);
    CHECK (gAllocations == before);
}

static double peakOfPedal (pedal::DistortionPlus& p, double fs, double amp, double freq, int n)
{
    double pk = 0.0;
    for (int k = 0; k < n; ++k)
    {
        const double y = p.processSample (amp * std::sin (2.0 * 3.141592653589793 * freq * k / fs));
        if (! std::isfinite (y))
            return NAN;
        if (k > n / 2)
            pk = std::max (pk, std::abs (y));
    }
    return pk;
}

static void testPedal()
{
    // Taper and pot mapping.
    CHECK (pedal::audioTaper (0.0) == 0.0);
    CHECK (std::abs (pedal::audioTaper (1.0) - 1.0) < 1e-15);
    CHECK (std::abs (pedal::audioTaper (0.5) - 0.1) < 1e-12);
    const pedal::PedalCircuit c;
    CHECK (std::abs (pedal::distortionResistance (c, 0.0) - 1e6) < 1e-6);
    CHECK (pedal::distortionResistance (c, 1.0) == 0.0);

    // Op-amp stage blocks DC.
    {
        pedal::OpAmpStage s;
        s.prepare (48000.0);
        s.setDistortion (1.0);
        s.reset();
        double y = 0.0;
        for (int k = 0; k < 48000 * 3; ++k)
            y = s.process (1.0);
        CHECK (std::abs (y) < 1e-6);
    }

    // Full pedal: finite and clipped at every extreme, Ge clips lower than Si.
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        double peakSi = 0.0, peakGe = 0.0;
        for (auto diode : { wdf::DiodeType::Si1N914, wdf::DiodeType::Ge1N34A })
        {
            for (double amp : { 0.1, 1.0, 100.0 })
            {
                pedal::DistortionPlus p;
                p.setDiode (diode);
                p.setDistortion (1.0);
                p.setOutput (1.0);
                p.prepare (fs);
                const double pk = peakOfPedal (p, fs, amp, 440.0, static_cast<int> (fs / 5));
                CHECK (std::isfinite (pk));
                CHECK (pk < 1.0);
                if (amp == 1.0)
                    (diode == wdf::DiodeType::Si1N914 ? peakSi : peakGe) = pk;
            }
        }
        CHECK (peakGe < peakSi);
        CHECK (peakGe > 0.1);
    }

    // Output knob at 0 mutes; small signals at minimum Distortion pass with the
    // stage's mid-band gain (about +6 dB) times the R5 / pot divider (about 1/2).
    {
        pedal::DistortionPlus p;
        p.setDistortion (0.0);
        p.setOutput (0.0);
        p.prepare (48000.0);
        CHECK (peakOfPedal (p, 48000.0, 0.5, 440.0, 9600) == 0.0);

        pedal::DistortionPlus q;
        q.setDiode (wdf::DiodeType::Si1N914);
        q.setDistortion (0.0);
        q.setOutput (1.0);
        q.prepare (96000.0);
        const double pk = peakOfPedal (q, 96000.0, 0.01, 1000.0, 96000);
        CHECK (pk > 0.0095 && pk < 0.0101); // 0.01 V * 1.99 * 0.5
    }

    // Diode switch cross-fades and completes; knob ramps; nothing allocates.
    {
        pedal::DistortionPlus p;
        p.setDiode (wdf::DiodeType::Si1N914);
        p.prepare (48000.0);
        const int before = gAllocations;
        peakOfPedal (p, 48000.0, 0.3, 220.0, 4800);
        p.setDiode (wdf::DiodeType::Ge1N34A);
        p.setDistortion (0.9);
        p.setOutput (0.3);
        double y = 0.0;
        for (int k = 0; k < 4800; ++k)
            y = p.processSample (0.3 * std::sin (0.03 * k));
        CHECK (std::isfinite (y));
        CHECK (p.currentDiode() == wdf::DiodeType::Ge1N34A);
        CHECK (! p.isSwitchingDiode());
        CHECK (gAllocations == before);
    }
}

static void testSolvers()
{
    // Error bounds vs the exact Lambert W (Fritsch) solver on |a| <= 20 V,
    // about twice what analysis/solvers measured.
    struct Bound { wdf::SolverType t; double maxErr; };
    const Bound bounds[] = {
        { wdf::SolverType::WrightOmega3, 5e-2 },
        { wdf::SolverType::WrightOmega4, 1e-2 },
        { wdf::SolverType::NewtonRaphson, 1e-12 },
        { wdf::SolverType::Table, 1e-5 },
    };

    for (double fs : { 44100.0, 192000.0 })
    {
        wdf::DiodeClipperWDF probe;
        probe.prepare (fs);
        const double z1 = probe.getPortResistance (1);

        for (auto diode : { wdf::DiodeType::Si1N914, wdf::DiodeType::Ge1N34A })
        {
            wdf::LambertWFritschSolver exact;
            exact.prepare (z1, wdf::diodeParams (diode));

            for (const auto& b : bounds)
            {
                auto s = wdf::makeSolver (b.t);
                s->prepare (z1, wdf::diodeParams (diode));
                CHECK (s->reflect (0.0) == 0.0 || std::abs (s->reflect (0.0)) < 1e-12);

                double maxErr = 0.0;
                bool odd = true;
                for (int i = -20000; i <= 20000; ++i)
                {
                    const double a = i * 1e-3;
                    const double y = s->reflect (a);
                    maxErr = std::max (maxErr, std::abs (y - exact.reflect (a)));
                    odd = odd && (s->reflect (-a) == -y);
                }
                CHECK (maxErr < b.maxErr);
                CHECK (odd);

                // Far outside the normal range: finite, and the diode voltage stays plausible.
                for (double a : { 50.0, 1e3, 1e5 })
                {
                    const double v = 0.5 * (a + s->reflect (a));
                    CHECK (std::isfinite (v));
                    CHECK (v > 0.0 && v < 3.0);
                }
            }
        }
    }

    // Names and factory cover every type.
    for (auto t : { wdf::SolverType::LambertWFritsch, wdf::SolverType::WrightOmega3, wdf::SolverType::WrightOmega4,
                    wdf::SolverType::NewtonRaphson, wdf::SolverType::Table })
        CHECK (wdf::makeSolver (t) != nullptr && std::string (wdf::solverName (t)) != "unknown");
}

int main()
{
    testLambertW();
    testDiodeSolver();
    testClipper();
    testPedal();
    testSolvers();

    std::printf ("%d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
