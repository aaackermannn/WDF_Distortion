// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ported from reference/Code/Lambert_W_Fritsch.m by Angelo Antona.
// That MATLAB function was written by F. Esqueda (2/10/17), after D. Veberic,
// "Lambert W Function for Applications in Physics", arXiv:1209.0735.

#pragma once

namespace wdf
{

// Upper branch W0(x) for real x >= 0, Fritsch iteration.
// Line-by-line port of Lambert_W_Fritsch.m: same initial guesses, same
// threshold (written 10e-12 in the source, i.e. 1e-11), at most 20 iterations.
double lambertWFritsch (double x) noexcept;

// Same function, but takes ln(x) instead of x. Used when x itself would
// overflow a double (ln x > ~709). Only the asymptotic initial guess is
// reachable there, and the iteration already works on ln(x).
double lambertWFritschFromLog (double lnX) noexcept;

} // namespace wdf
