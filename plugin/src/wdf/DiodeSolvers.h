// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "DiodeSolver.h"

#include <array>
#include <memory>

namespace wdf
{

// All solvers below solve the same equation as antiparallel_diodes.m: for a
// port resistance Z and incident wave a, the voltage v = (a + b) / 2 across
// the pair satisfies (|a| - |v|) / Z = Is (exp(|v| / (eta Vt)) - 1) with
// sign(v) = sign(a), i.e. only the forward-biased diode conducts. They differ
// only in how that equation is solved.

enum class SolverType
{
    LambertWFritsch = 0, // reference: Lambert W, Fritsch iteration (antiparallel_diodes.m)
    WrightOmega3,        // D'Angelo et al., DAFx-19, eq. (11), with their fast log2
    WrightOmega4,        // same + one Newton-Raphson step, eq. (12), with their fast exp
    NewtonRaphson,       // Newton-Raphson on the diode equation, bounded iterations
    Table,               // precomputed b(a), linear interpolation
};

const char* solverName (SolverType t) noexcept;

std::unique_ptr<DiodeSolver> makeSolver (SolverType t);

// ---- Wright Omega (S. D'Angelo, L. Gabrielli, L. Turchet, "Fast Approximation
// of the Lambert W Function for Virtual Analog Modelling", Proc. DAFx-19) ----
//
// W0(x) = omega(ln x). In this WDF, x = (Z Is / eta Vt) exp((Z Is + |a|) / eta Vt),
// so ln x is affine in |a| and no exponential is needed at audio rate.
namespace fastmath
{
    double log2Approx (double x) noexcept; // eq. (13)-(15), x > 0
    double logApprox (double x) noexcept;  // eq. (14)
    double exp2Approx (double y) noexcept; // eq. (16) and the 2^x spline
    double expApprox (double x) noexcept;
    double omega3 (double x) noexcept;     // eq. (11)
    double omega4 (double x) noexcept;     // eq. (12)
} // namespace fastmath

class WrightOmegaSolver final : public DiodeSolver
{
public:
    explicit WrightOmegaSolver (bool newtonStep) : newtonStep_ (newtonStep) {}
    void prepare (double portResistance, const DiodeParams& params) noexcept override;
    double reflect (double a) const noexcept override;

private:
    bool newtonStep_;
    double zIs_ = 0, twoZIs_ = 0, invEtaVt_ = 1, twoEtaVt_ = 0, logC_ = 0;
};

// ---- Newton-Raphson on g(v) = (|a| - v) / Z - Is (exp(v / eta Vt) - 1) ----
// g is decreasing and concave on [0, |a|]. Starting from the upper bound
// v0 = eta Vt ln(1 + |a| / (Z Is)) (the solution with the v term dropped), the
// iterates stay right of the root and converge monotonically, and exp() never
// exceeds 1 + |a| / (Z Is), so it cannot overflow.
class NewtonRaphsonSolver final : public DiodeSolver
{
public:
    static constexpr int kMaxIterations = 8;
    static constexpr double kTolerance = 1e-12; // volts

    void prepare (double portResistance, const DiodeParams& params) noexcept override;
    double reflect (double a) const noexcept override;

    // Iterations used by the last call to reflect() (diagnostics, not thread-safe).
    int lastIterations() const noexcept { return lastIterations_; }

private:
    double z_ = 1, is_ = 0, etaVt_ = 1, invZ_ = 1, isOverEtaVt_ = 0, invZIs_ = 0;
    mutable int lastIterations_ = 0;
};

// ---- Lookup table: b(a) for a in [0, kMaxWave] on a uniform grid, linear
// interpolation, odd symmetry b(-a) = -b(a). Outside the range, the exact
// Lambert W solver is used. The table is rebuilt in prepare() (no allocation:
// fixed-size storage), which costs kSize Lambert W evaluations.
class TableSolver final : public DiodeSolver
{
public:
    static constexpr int kSize = 4096;          // intervals
    static constexpr double kMaxWave = 8.0;     // volts

    void prepare (double portResistance, const DiodeParams& params) noexcept override;
    double reflect (double a) const noexcept override;

private:
    std::array<double, kSize + 1> table_ {};
    double step_ = kMaxWave / kSize;
    double invStep_ = kSize / kMaxWave;
    LambertWFritschSolver exact_;
};

} // namespace wdf
