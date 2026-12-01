// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ported from reference/Code/finalCode.m by Angelo Antona.

#pragma once

#include "DiodeSolver.h"

#include <memory>

namespace wdf
{

// Component values of the clipping stage (finalCode.m).
struct ClipperParams
{
    double Rin  = 1.0;   // source resistance [Ohm]
    double R1   = 1e4;   // [Ohm]
    double Rout = 1e4;   // load [Ohm]
    double C1   = 1e-6;  // coupling capacitor [F]
    double C2   = 1e-9;  // capacitor across the diodes [F]
};

// WDF of the MXR Distortion+ clipping stage with a fixed, explicit topology,
// exactly as in finalCode.m:
//
//   root: antiparallel diodes (port 1)
//   P1 (ports 1,2,3): parallel adaptor, port 2 -> S1, port 3 -> P2
//   S1 (ports 7,8,9): series adaptor,   port 8 -> S2, port 9 -> C1
//   S2 (ports 10,11,12): series adaptor, port 11 -> R1, port 12 -> Vin + Rin
//   P2 (ports 4,5,6): parallel adaptor, port 5 -> C2, port 6 -> Rout
//
// Capacitors use the trapezoidal rule (Z = Ts / 2C). Output: voltage across
// Rout, vout = (a6 + b6) / 2. Everything is computed in double precision;
// processSample() does not allocate.
class DiodeClipperWDF
{
public:
    explicit DiodeClipperWDF (ClipperParams circuit = {}, DiodeParams diode = {});

    // Not real-time safe: replaces (and frees) the owned solver.
    void setSolver (std::unique_ptr<DiodeSolver> solver);

    // Updates the diode model (e.g. Si / Ge in phase 4) and the solver constants.
    void setDiodeParams (const DiodeParams& diode) noexcept;

    // Recomputes port resistances, adaptor coefficients and the solver constants.
    void prepare (double sampleRate) noexcept;

    // Clears the capacitor states.
    void reset() noexcept;

    // Copies the capacitor states (for an instance prepared at the same rate).
    // Used to switch diodes without a jump in the capacitor voltages.
    void copyStateFrom (const DiodeClipperWDF& other) noexcept
    {
        b5_ = other.b5_;
        b9_ = other.b9_;
    }

    // Input voltage [V] -> output voltage [V].
    double processSample (double vin) noexcept
    {
        // Adapted resistors (R1, Rout) reflect no wave: a11 = a6 = 0 for all n.

        // Dynamic elements (one-sample memory of the capacitors)
        const double a5 = b5_; // port 5 (P2) <-> C2
        const double a9 = b9_; // port 9 (S1) <-> C1

        // ------------ FORWARD SCAN ------------
        // Series adaptor S2: b10 = Sser2(1,:) * [0; a11; a12]
        const double a12 = vin;
        const double b10 = -a12;

        const double a8 = b10; // S1 <-> S2

        // Series adaptor S1: b7 = Sser1(1,:) * [0; a8; a9]
        const double b7 = -a8 - a9;

        // Parallel adaptor P2: b4 = Spar2(1,:) * [0; a5; a6]
        const double b4 = oneMinusGPar2_ * a5;

        const double a2 = b7; // P1 <-> S1
        const double a3 = b4; // P1 <-> P2

        // Parallel adaptor P1: b1 = Spar1(1,:) * [0; a2; a3]
        const double b1 = oneMinusGPar1_ * a2 + gPar1_ * a3;

        // --------- ANTIPARALLEL DIODES ---------
        const double a1 = solver_->reflect (b1);

        // ------------ BACKWARD SCAN ------------
        // Parallel adaptor P1
        const double b2 = a1 - gPar1_ * a2 + gPar1_ * a3;
        const double b3 = a1 + oneMinusGPar1_ * a2 + gPar1MinusOne_ * a3;

        const double a4 = b3; // P1 <-> P2
        const double a7 = b2; // P1 <-> S1

        // Series adaptor S1: b9 = Sser1(3,:) * [a7; a8; a9]
        b9_ = gSer1MinusOne_ * a7 + gSer1MinusOne_ * a8 + gSer1_ * a9;

        // b8 (-> a10) and S2's backward scan (b11, b12) are not computed: those
        // waves end in R1 and in the source, which are adapted and absorb them.
        // finalCode.m computes them but never reads them back.

        // Parallel adaptor P2
        b5_ = a4 - gPar2_ * a5;           // + gPar2 * a6, a6 = 0
        const double b6 = a4 + oneMinusGPar2_ * a5; // + (gPar2 - 1) * a6

        // Read output: (a6 + b6) / 2 with a6 = 0
        return b6 / 2.0;
    }

    double getPortResistance (int port) const noexcept;

private:
    ClipperParams circuit_;
    DiodeParams diode_;
    std::unique_ptr<DiodeSolver> solver_;

    double z_[13] {}; // port resistances, index = port number (z_[0] unused)

    double gSer1_ = 0.0, oneMinusGSer1_ = 0.0, gSer1MinusOne_ = 0.0;
    double gPar1_ = 0.0, oneMinusGPar1_ = 0.0, gPar1MinusOne_ = 0.0;
    double gPar2_ = 0.0, oneMinusGPar2_ = 0.0;

    double b5_ = 0.0; // wave from P2 towards C2 at n-1
    double b9_ = 0.0; // wave from S1 towards C1 at n-1
};

} // namespace wdf
