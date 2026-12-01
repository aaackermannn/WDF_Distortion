// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Wright Omega approximations and the fast log2 / exp2 splines: formulas and
// constants from S. D'Angelo, L. Gabrielli, L. Turchet, "Fast Approximation of
// the Lambert W Function for Virtual Analog Modelling", Proc. DAFx-19,
// Birmingham, 2019 (CC BY 3.0), eqs. (11)-(16).

#include "DiodeSolvers.h"

#include <bit>
#include <cmath>
#include <cstdint>

namespace wdf
{

const char* solverName (SolverType t) noexcept
{
    switch (t)
    {
        case SolverType::LambertWFritsch: return "lambert_fritsch";
        case SolverType::WrightOmega3:    return "omega3";
        case SolverType::WrightOmega4:    return "omega4";
        case SolverType::NewtonRaphson:   return "newton";
        case SolverType::Table:           return "table";
    }
    return "unknown";
}

std::unique_ptr<DiodeSolver> makeSolver (SolverType t)
{
    switch (t)
    {
        case SolverType::LambertWFritsch: return std::make_unique<LambertWFritschSolver>();
        case SolverType::WrightOmega3:    return std::make_unique<WrightOmegaSolver> (false);
        case SolverType::WrightOmega4:    return std::make_unique<WrightOmegaSolver> (true);
        case SolverType::NewtonRaphson:   return std::make_unique<NewtonRaphsonSolver>();
        case SolverType::Table:           return std::make_unique<TableSolver>();
    }
    return std::make_unique<LambertWFritschSolver>();
}

// ---------------------------------------------------------------------------
namespace fastmath
{

double log2Approx (double x) noexcept
{
    // x = 2^E (1 + M): read E and 1 + M from the IEEE-754 bits (eq. 13).
    const auto bits = std::bit_cast<std::uint64_t> (x);
    const auto e = static_cast<int> ((bits >> 52) & 0x7FF) - 1023;
    const double m = std::bit_cast<double> ((bits & 0x000FFFFFFFFFFFFFull) | 0x3FF0000000000000ull);
    // log2(m), m in [1, 2): cubic spline with C1 continuity (eq. 15).
    constexpr double a = 0.1640425613334452, b = -1.098865286222744, c = 3.148297929334117, d = -2.213475204444817;
    return static_cast<double> (e) + ((a * m + b) * m + c) * m + d;
}

double logApprox (double x) noexcept
{
    constexpr double invLog2e = 0.6931471805599453; // 1 / log2(e) = ln 2 (eq. 14)
    return log2Approx (x) * invLog2e;
}

double exp2Approx (double y) noexcept
{
    // 2^y = 2^floor(y) * 2^(y - floor(y)) (eq. 16).
    if (y < -1022.0)
        return 0.0;
    const double fl = std::floor (y);
    const double f = y - fl;
    constexpr double a = 0.07944154167983575, b = 0.2274112777602189, c = 0.6931471805599453, d = 1.0;
    const double frac = ((a * f + b) * f + c) * f + d;
    const auto e = static_cast<std::uint64_t> (static_cast<std::int64_t> (fl) + 1023) << 52;
    return std::bit_cast<double> (e) * frac;
}

double expApprox (double x) noexcept
{
    constexpr double log2e = 1.4426950408889634; // 1 / ln 2
    return exp2Approx (x * log2e);
}

double omega3 (double x) noexcept
{
    constexpr double x1 = -3.341459552768620, x2 = 8.0;
    constexpr double a = -1.314293149877800e-3, b = 4.775931364975583e-2, c = 3.631952663804445e-1,
                     d = 6.313183464296682e-1;
    if (x <= x1)
        return 0.0;
    if (x < x2)
        return ((a * x + b) * x + c) * x + d;
    return x - logApprox (x);
}

double omega4 (double x) noexcept
{
    const double w = omega3 (x);
    return w - (w - expApprox (x - w)) / (w + 1.0);
}

} // namespace fastmath

// ---------------------------------------------------------------------------
void WrightOmegaSolver::prepare (double z, const DiodeParams& p) noexcept
{
    const double etaVt = p.eta * p.Vt;
    zIs_ = z * p.Is;
    twoZIs_ = 2.0 * z * p.Is;
    invEtaVt_ = 1.0 / etaVt;
    twoEtaVt_ = 2.0 * etaVt;
    logC_ = std::log (z * p.Is / etaVt); // control rate: exact log
}

double WrightOmegaSolver::reflect (double a) const noexcept
{
    const double absA = std::abs (a);
    const double x = logC_ + (zIs_ + absA) * invEtaVt_;
    const double w = newtonStep_ ? fastmath::omega4 (x) : fastmath::omega3 (x);
    const double sign = static_cast<double> ((a > 0.0) - (a < 0.0));
    return sign * (absA + twoZIs_ - twoEtaVt_ * w);
}

// ---------------------------------------------------------------------------
void NewtonRaphsonSolver::prepare (double z, const DiodeParams& p) noexcept
{
    z_ = z;
    is_ = p.Is;
    etaVt_ = p.eta * p.Vt;
    invZ_ = 1.0 / z;
    isOverEtaVt_ = p.Is / etaVt_;
    invZIs_ = 1.0 / (z * p.Is);
}

double NewtonRaphsonSolver::reflect (double a) const noexcept
{
    const double absA = std::abs (a);
    if (absA == 0.0)
    {
        lastIterations_ = 0;
        return 0.0;
    }

    // Upper bound of the root: drop the -v/Z term.
    double v = etaVt_ * std::log1p (absA * invZIs_);
    if (v > absA)
        v = absA;

    int it = 0;
    for (; it < kMaxIterations; ++it)
    {
        const double e = std::exp (v / etaVt_);
        const double g = (absA - v) * invZ_ - is_ * (e - 1.0);
        const double dg = -invZ_ - isOverEtaVt_ * e;
        const double dv = g / dg;
        v -= dv;
        if (std::abs (dv) < kTolerance)
        {
            ++it;
            break;
        }
    }
    lastIterations_ = it;

    const double sign = a > 0.0 ? 1.0 : -1.0;
    return sign * (2.0 * v - absA);
}

// ---------------------------------------------------------------------------
void TableSolver::prepare (double z, const DiodeParams& p) noexcept
{
    exact_.prepare (z, p);
    for (int i = 0; i <= kSize; ++i)
        table_[static_cast<size_t> (i)] = exact_.reflect (static_cast<double> (i) * step_);
}

double TableSolver::reflect (double a) const noexcept
{
    const double absA = std::abs (a);
    if (absA >= kMaxWave)
        return exact_.reflect (a);

    const double pos = absA * invStep_;
    const auto i = static_cast<int> (pos);
    const double frac = pos - static_cast<double> (i);
    const double y0 = table_[static_cast<size_t> (i)];
    const double y1 = table_[static_cast<size_t> (i + 1)];
    const double b = y0 + frac * (y1 - y0);
    return a < 0.0 ? -b : b;
}

} // namespace wdf
