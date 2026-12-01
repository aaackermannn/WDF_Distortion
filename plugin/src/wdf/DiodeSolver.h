// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

namespace wdf
{

// Shockley parameters of one diode of the antiparallel pair.
struct DiodeParams
{
    double Is  = 2.52e-9;   // saturation current [A]      (1N914, antiparallel_diodes.m)
    double eta = 1.752;     // ideality factor             (1N914, antiparallel_diodes.m)
    double Vt  = 25.864e-3; // thermal voltage at 27 degC  [V]
};

// Root of the WDF tree: maps the wave incident to the antiparallel diodes to
// the reflected wave, b = f(a), for a port resistance Z. Implementations are
// the nonlinear solvers compared in phase 6.
class DiodeSolver
{
public:
    virtual ~DiodeSolver() = default;

    // Called from prepare(), never from the audio thread's per-sample path.
    virtual void prepare (double portResistance, const DiodeParams& params) noexcept = 0;

    // Real-time safe: no allocation, no locks.
    virtual double reflect (double a) const noexcept = 0;
};

// Closed-form solution with the Lambert W function, as in
// reference/Code/antiparallel_diodes.m (Fritsch iteration for W).
class LambertWFritschSolver final : public DiodeSolver
{
public:
    void prepare (double portResistance, const DiodeParams& params) noexcept override;
    double reflect (double a) const noexcept override;

    // Above this exponent, exp() is replaced by the log-domain path
    // (exp overflows a double at ~709.78).
    static constexpr double kMaxExponent = 700.0;

private:
    double z_ = 1.0;
    double is_ = 0.0;
    double etaVt_ = 1.0;
    double zIsOverEtaVt_ = 0.0;
    double logZIsOverEtaVt_ = 0.0;
    double zIs_ = 0.0;
    double twoZIs_ = 0.0;
    double twoEtaVt_ = 0.0;
};

} // namespace wdf
