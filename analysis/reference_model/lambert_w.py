# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Ported from reference/Code/Lambert_W_Fritsch.m by Angelo Antona.
# That MATLAB function was written by F. Esqueda (2/10/17), after D. Veberic,
# "Lambert W Function for Applications in Physics", arXiv:1209.0735.
"""Upper branch of the Lambert W function, Fritsch iteration (scalar, real x >= 0)."""

import math

# The MATLAB source writes the threshold as 10e-12, which is 1e-11 (not 1e-12).
THRESH = 10e-12
MAX_ITER = 20


def lambert_w_fritsch(x, thresh=THRESH, max_iter=MAX_ITER, stats=None):
    """W0(x) for x >= 0, line-by-line port of Lambert_W_Fritsch.m.

    If ``stats`` is a dict, the number of iterations and the last relative
    correction |e| are stored in it (diagnostics only).
    """
    if x == 0:
        if stats is not None:
            stats["iters"] = 0
            stats["last_e"] = 0.0
        return 0.0

    # Initial guess
    if x < 0.14546954290661823:
        num = 1 + 5.931375839364438 * x + 11.39220550532913 * x**2 + 7.33888339911111 * x**3 + 0.653449016991959 * x**4
        den = 1 + 6.931373689597704 * x + 16.82349461388016 * x**2 + 16.43072324143226 * x**3 + 5.115235195211697 * x**4
        w = x * num / den
    elif x < 8.706658967856612:
        num = 1 + 2.4450530707265568 * x + 1.3436642259582265 * x**2 + 0.14844005539759195 * x**3 + 0.0008047501729130 * x**4
        den = 1 + 3.4447089864860025 * x + 3.2924898573719523 * x**2 + 0.9164600188031222 * x**3 + 0.05306864044833221 * x**4
        w = x * num / den
    else:
        a = math.log(x)
        b = math.log(a)
        ia = 1 / a
        w = a - b + (b * ia) + 0.5 * b * (b - 2) * (ia * ia) + (1 / 6) * (2 * b * b - 9 * b + 6) * (ia * ia * ia)

    # Fritsch iteration (limited to max_iter iterations)
    e = 0.0
    m = 0
    for m in range(1, max_iter + 1):
        w1 = w + 1
        z = math.log(x) - math.log(w) - w
        q = 2 * w1 * (w1 + (2 / 3) * z)
        e = (z / w1) * ((q - z) / (q - 2 * z))
        w = w * (1 + e)
        if abs(e) < thresh:
            break

    if stats is not None:
        stats["iters"] = m
        stats["last_e"] = abs(e)
    return w
