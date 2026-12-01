// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "DiodeSolver.h"

namespace wdf
{

enum class DiodeType
{
    Si1N914 = 0,
    Ge1N34A = 1,
};

// Silicon 1N914, exactly as in reference/Code/antiparallel_diodes.m (Angelo Antona):
// Is = 2.52e-9 A, eta = 1.752, Vt = 25.864 mV (27 degC).
inline constexpr DiodeParams kDiode1N914 { 2.52e-9, 1.752, 25.864e-3 };

// Germanium 1N34A. Source: Ben H. Tongue, "A Procedure for Measuring the
// Saturation Current and Ideality Factor of a Diode, along with Measurements on
// various diodes", Article #16 (published 03/28/01, revised 02/10/2004),
// Table 1, column "Blue Radio Shack 1N34A Ge diode having no nomenclature",
// row Id = 350k nA: n = 1.69, Is = 3200 nA. Measured at 25 degC; the article's
// Shockley equation uses Vt = 0.0256789 V.
// The 350 uA row is used because the clipping stage of the pedal drives the
// diodes with up to ~0.4 mA. The same diode measures n = 1.61..1.71 and
// Is = 2.55..3.5 uA between 177 and 710 uA, and germanium units vary a lot.
inline constexpr DiodeParams kDiode1N34A { 3200e-9, 1.69, 0.0256789 };

inline constexpr DiodeParams diodeParams (DiodeType t) noexcept
{
    return t == DiodeType::Ge1N34A ? kDiode1N34A : kDiode1N914;
}

} // namespace wdf
