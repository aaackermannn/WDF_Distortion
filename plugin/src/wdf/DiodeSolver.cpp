// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// LambertWFritschSolver ported from reference/Code/antiparallel_diodes.m by Angelo Antona.

#include "DiodeSolver.h"

#include "LambertW.h"

#include <cmath>

namespace wdf
{

void LambertWFritschSolver::prepare (double portResistance, const DiodeParams& p) noexcept
{
    z_ = portResistance;
    is_ = p.Is;
    etaVt_ = p.eta * p.Vt;
    // Same operation order as antiparallel_diodes.m, so results match bit for bit.
    zIsOverEtaVt_ = z_ * is_ / etaVt_;
    logZIsOverEtaVt_ = std::log (zIsOverEtaVt_);
    zIs_ = z_ * is_;
    twoZIs_ = 2.0 * z_ * is_;
    twoEtaVt_ = 2.0 * etaVt_;
}

double LambertWFritschSolver::reflect (double a) const noexcept
{
    // b = sign(a) * (|a| + 2 Z Is - 2 eta Vt W( Z Is/(eta Vt) * exp((Z Is + |a|)/(eta Vt)) ))
    const double absA = std::abs (a);
    const double exponent = (zIs_ + absA) / etaVt_;

    const double w = exponent < kMaxExponent
                         ? lambertWFritsch (zIsOverEtaVt_ * std::exp (exponent))
                         : lambertWFritschFromLog (logZIsOverEtaVt_ + exponent);

    const double sign = static_cast<double> ((a > 0.0) - (a < 0.0)); // MATLAB sign()
    return sign * (absA + twoZIs_ - twoEtaVt_ * w);
}

} // namespace wdf
