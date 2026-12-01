// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ported from reference/Code/finalCode.m by Angelo Antona.

#include "DiodeClipperWDF.h"

namespace wdf
{

DiodeClipperWDF::DiodeClipperWDF (ClipperParams circuit, DiodeParams diode)
    : circuit_ (circuit), diode_ (diode), solver_ (std::make_unique<LambertWFritschSolver>())
{
    prepare (96000.0);
}

void DiodeClipperWDF::setSolver (std::unique_ptr<DiodeSolver> solver)
{
    if (solver != nullptr)
    {
        solver_ = std::move (solver);
        solver_->prepare (z_[1], diode_);
    }
}

void DiodeClipperWDF::setDiodeParams (const DiodeParams& diode) noexcept
{
    diode_ = diode;
    solver_->prepare (z_[1], diode_);
}

void DiodeClipperWDF::prepare (double sampleRate) noexcept
{
    const double ts = 1.0 / sampleRate;
    double* z = z_;

    // Adaptation conditions
    z[11] = circuit_.R1;
    z[12] = circuit_.Rin;
    z[9]  = ts / (2.0 * circuit_.C1);
    z[6]  = circuit_.Rout;
    z[5]  = ts / (2.0 * circuit_.C2);

    // Make the ports of the adaptors reflection-free
    z[4]  = (z[5] * z[6]) / (z[5] + z[6]);
    z[3]  = z[4];
    z[10] = z[11] + z[12];
    z[8]  = z[10];
    z[7]  = z[8] + z[9];
    z[2]  = z[7];
    z[1]  = (z[3] * z[2]) / (z[3] + z[2]);

    // Adaptor coefficients (finalCode.m: gammaSer1, gammaPar2, gammaPar1).
    // gammaSer2 only enters S2's backward scan, which does not affect vout.
    gSer1_ = z[8] / (z[8] + z[9]);
    oneMinusGSer1_ = 1.0 - gSer1_;
    gSer1MinusOne_ = gSer1_ - 1.0;

    gPar2_ = z[5] / (z[5] + z[6]);
    oneMinusGPar2_ = 1.0 - gPar2_;

    gPar1_ = z[2] / (z[2] + z[3]);
    oneMinusGPar1_ = 1.0 - gPar1_;
    gPar1MinusOne_ = gPar1_ - 1.0;

    solver_->prepare (z[1], diode_);
}

void DiodeClipperWDF::reset() noexcept
{
    b5_ = 0.0;
    b9_ = 0.0;
}

double DiodeClipperWDF::getPortResistance (int port) const noexcept
{
    return (port >= 1 && port <= 12) ? z_[port] : 0.0;
}

} // namespace wdf
