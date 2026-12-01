// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "PedalCircuit.h"

namespace pedal
{

// Analog transfer function of order <= 2: (b0 + b1 s + b2 s^2) / (a0 + a1 s + a2 s^2).
struct AnalogTF
{
    double b0 = 0, b1 = 0, b2 = 0;
    double a0 = 1, a1 = 0, a2 = 0;
};

// Biquad in transposed direct form II, coefficients from the bilinear
// transform s = 2 fs (1 - z^-1) / (1 + z^-1) (no pre-warping; see README).
class BilinearSection
{
public:
    void design (const AnalogTF& h, double sampleRate) noexcept;
    void reset() noexcept { s1_ = s2_ = 0.0; }

    double process (double x) noexcept
    {
        const double y = n0_ * x + s1_;
        s1_ = n1_ * x - d1_ * y + s2_;
        s2_ = n2_ * x - d2_ * y;
        return y;
    }

    double n0_ = 1, n1_ = 0, n2_ = 0, d1_ = 0, d2_ = 0;

private:
    double s1_ = 0.0, s2_ = 0.0;
};

// Input network + non-inverting 741 stage of the MXR Distortion+, as a linear
// transfer function from the guitar voltage to the op-amp output (AC part):
//
//   H(s) = H_in(s) * H_g(s)
//   H_in(s) = s C2 R2 / (1 + s (R2 C2 + R1 C1 + R1 C2) + s^2 R1 R2 C1 C2)
//   H_g(s)  = (1 + s C3 (R3 + RV + R4)) / (1 + s C3 (R3 + RV))
//
// H_in: guitar -> R1 -> node with C1 to ground -> C2 -> op-amp (+) input with
// R2 to the AC-grounded virtual ground (ideal op-amp, no input current).
// H_g: ideal non-inverting amplifier, 1 + R4 / Zg with Zg = R3 + RV + 1/(s C3).
class OpAmpStage
{
public:
    explicit OpAmpStage (PedalCircuit c = {}) : circuit_ (c) {}

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    // Knob position d in [0, 1]; recomputes the gain-stage coefficients.
    void setDistortion (double d) noexcept;

    double process (double vin) noexcept { return gain_.process (input_.process (vin)); }

    static AnalogTF inputNetwork (const PedalCircuit& c) noexcept;
    static AnalogTF gainStage (const PedalCircuit& c, double rv) noexcept;

    double getDistortionResistance() const noexcept { return rv_; }
    const PedalCircuit& getCircuit() const noexcept { return circuit_; }

private:
    PedalCircuit circuit_;
    double fs_ = 48000.0;
    double rv_ = 0.0;
    BilinearSection input_;
    BilinearSection gain_;
};

} // namespace pedal
