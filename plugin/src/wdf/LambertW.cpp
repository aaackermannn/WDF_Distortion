// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Ported from reference/Code/Lambert_W_Fritsch.m by Angelo Antona.
// That MATLAB function was written by F. Esqueda (2/10/17), after D. Veberic,
// "Lambert W Function for Applications in Physics", arXiv:1209.0735.

#include "LambertW.h"

#include <cmath>

namespace wdf
{

namespace
{
    constexpr double kThresh = 10e-12; // as written in the MATLAB source (= 1e-11)
    constexpr int kMaxIter = 20;

    // Asymptotic initial guess for large x, from a = ln(x).
    inline double asymptoticGuess (double a) noexcept
    {
        const double b = std::log (a);
        const double ia = 1.0 / a;
        return a - b + (b * ia) + 0.5 * b * (b - 2.0) * (ia * ia)
             + (1.0 / 6.0) * (2.0 * b * b - 9.0 * b + 6.0) * (ia * ia * ia);
    }

    // Fritsch iteration. lnX is ln(x); the MATLAB code recomputes log(x) in
    // every step, which gives the same value.
    inline double fritsch (double w, double lnX) noexcept
    {
        for (int m = 1; m <= kMaxIter; ++m)
        {
            const double w1 = w + 1.0;
            const double z = lnX - std::log (w) - w;
            const double q = 2.0 * w1 * (w1 + (2.0 / 3.0) * z);
            const double e = (z / w1) * ((q - z) / (q - 2.0 * z));
            w = w * (1.0 + e);

            if (std::abs (e) < kThresh)
                break;
        }
        return w;
    }
} // namespace

double lambertWFritsch (double x) noexcept
{
    if (x == 0.0)
        return 0.0;

    double w;

    // std::pow is kept (instead of Horner) so that the result matches the
    // MATLAB/Python ports to the last bit; speed is the topic of phase 6.
    if (x < 0.14546954290661823)
    {
        const double num = 1 + 5.931375839364438 * x + 11.39220550532913 * std::pow (x, 2)
                         + 7.33888339911111 * std::pow (x, 3) + 0.653449016991959 * std::pow (x, 4);
        const double den = 1 + 6.931373689597704 * x + 16.82349461388016 * std::pow (x, 2)
                         + 16.43072324143226 * std::pow (x, 3) + 5.115235195211697 * std::pow (x, 4);
        w = x * num / den;
    }
    else if (x < 8.706658967856612)
    {
        const double num = 1 + 2.4450530707265568 * x + 1.3436642259582265 * std::pow (x, 2)
                         + 0.14844005539759195 * std::pow (x, 3) + 0.0008047501729130 * std::pow (x, 4);
        const double den = 1 + 3.4447089864860025 * x + 3.2924898573719523 * std::pow (x, 2)
                         + 0.9164600188031222 * std::pow (x, 3) + 0.05306864044833221 * std::pow (x, 4);
        w = x * num / den;
    }
    else
    {
        w = asymptoticGuess (std::log (x));
    }

    return fritsch (w, std::log (x));
}

double lambertWFritschFromLog (double lnX) noexcept
{
    // ln(8.706658967856612) = 2.164...; below that, x is small enough to exponentiate.
    if (lnX < 2.1641)
        return lambertWFritsch (std::exp (lnX));

    return fritsch (asymptoticGuess (lnX), lnX);
}

} // namespace wdf
