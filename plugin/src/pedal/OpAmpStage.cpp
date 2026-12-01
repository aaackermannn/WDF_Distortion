// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#include "OpAmpStage.h"

namespace pedal
{

void BilinearSection::design (const AnalogTF& h, double sampleRate) noexcept
{
    const double k = 2.0 * sampleRate;
    const double k2 = k * k;

    // Multiply numerator and denominator by (1 + z^-1)^2 after substituting s.
    const double n0 = h.b0 + h.b1 * k + h.b2 * k2;
    const double n1 = 2.0 * h.b0 - 2.0 * h.b2 * k2;
    const double n2 = h.b0 - h.b1 * k + h.b2 * k2;
    const double d0 = h.a0 + h.a1 * k + h.a2 * k2;
    const double d1 = 2.0 * h.a0 - 2.0 * h.a2 * k2;
    const double d2 = h.a0 - h.a1 * k + h.a2 * k2;

    n0_ = n0 / d0;
    n1_ = n1 / d0;
    n2_ = n2 / d0;
    d1_ = d1 / d0;
    d2_ = d2 / d0;
}

AnalogTF OpAmpStage::inputNetwork (const PedalCircuit& c) noexcept
{
    AnalogTF h;
    h.b0 = 0.0;
    h.b1 = c.C2 * c.R2;
    h.b2 = 0.0;
    h.a0 = 1.0;
    h.a1 = c.R2 * c.C2 + c.R1 * c.C1 + c.R1 * c.C2;
    h.a2 = c.R1 * c.R2 * c.C1 * c.C2;
    return h;
}

AnalogTF OpAmpStage::gainStage (const PedalCircuit& c, double rv) noexcept
{
    AnalogTF h;
    h.b0 = 1.0;
    h.b1 = c.C3 * (c.R3 + rv + c.R4);
    h.a0 = 1.0;
    h.a1 = c.C3 * (c.R3 + rv);
    return h;
}

void OpAmpStage::prepare (double sampleRate) noexcept
{
    fs_ = sampleRate;
    input_.design (inputNetwork (circuit_), fs_);
    gain_.design (gainStage (circuit_, rv_), fs_);
}

void OpAmpStage::reset() noexcept
{
    input_.reset();
    gain_.reset();
}

void OpAmpStage::setDistortion (double d) noexcept
{
    rv_ = distortionResistance (circuit_, d < 0.0 ? 0.0 : (d > 1.0 ? 1.0 : d));
    gain_.design (gainStage (circuit_, rv_), fs_);
}

} // namespace pedal
