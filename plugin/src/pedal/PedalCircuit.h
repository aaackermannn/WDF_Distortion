// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cmath>

namespace pedal
{

// Component values of the MXR Distortion+ (M-104), taken from:
//   ElectroSmash, "MXR Distortion + Analysis",
//   https://www.electrosmash.com/mxr-distortion-plus-analysis
//   (read from the Internet Archive snapshot of 2024-01-18:
//   https://web.archive.org/web/20240118234116/https://www.electrosmash.com/mxr-distortion-plus-analysis)
// Designators follow that page. The clipping stage (C4, R5, C5, diodes,
// Output pot) is the circuit of reference/Code/finalCode.m.
struct PedalCircuit
{
    // Input network (section 1.2)
    double R1 = 10e3;   // series input resistor
    double C1 = 1e-9;   // input cap to ground (RF / ESD)
    double C2 = 10e-9;  // input coupling cap
    double R2 = 1e6;    // bias resistor to the 4.5 V virtual ground

    // Non-inverting 741 gain stage: Gv = 1 + R4 / (R3 + RV)
    double R4 = 1e6;    // feedback resistor
    double R3 = 4.7e3;  // ground-leg resistor ("RV2" in the page's formula)
    double RV = 1e6;    // Distortion pot (total resistance)
    double C3 = 47e-9;  // ground-leg capacitor

    // Supply: 9 V, virtual ground 4.5 V (section 1.1). The op-amp output is
    // limited softly to +-4.5 V around the virtual ground (an ideal-rail
    // bound; the real 741 swing, gain-bandwidth and slew rate are not modelled).
    double Vsat = 4.5;
};

// Audio ("A", logarithmic) taper approximation: 10 % of the resistance at half
// rotation, tau(x) = (81^x - 1) / 80. The source does not state the tapers of
// the pots; this curve is a modelling choice (see analysis/pedal/README.md).
inline double audioTaper (double x) noexcept
{
    constexpr double base = 81.0;
    return (std::pow (base, x) - 1.0) / (base - 1.0);
}

// Distortion pot resistance in the ground leg for a knob position d in [0, 1].
// Turning the knob up reduces RV, so the gain in dB grows roughly linearly.
inline double distortionResistance (const PedalCircuit& c, double d) noexcept
{
    return c.RV * audioTaper (1.0 - d);
}

} // namespace pedal
