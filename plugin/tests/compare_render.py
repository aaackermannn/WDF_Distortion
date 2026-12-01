# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
"""CTest check: C++ render vs the Python reference port and vs Simscape.

Usage: python compare_render.py <render.csv>

Pass criteria (docs/IMPLEMENTATION_PLAN.md, phase 2):
  * max |vout_cpp - vout_python| < 1e-9 V, with the same input samples;
  * MSE of the C++ output vs Simscape equals the Python port's MSE
    (relative difference < 1e-6) and the published 2.0941e-07 within 1 %.
"""

import sys
from pathlib import Path

import numpy as np

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "analysis" / "reference_model"))

from load_gt import load_gt  # noqa: E402
from wdf_reference import mse, reference_input, simulate  # noqa: E402

PUBLISHED_MSE = 2.0941e-07
TOL_ABS = 1e-9


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        return 2

    data = np.loadtxt(sys.argv[1], delimiter=",", skiprows=1)
    vin_cpp, vout_cpp = data[:, 1], data[:, 2]

    _, vin_np = reference_input()
    _, gt = load_gt()

    # Same input samples for both implementations, so that only the WDF arithmetic is compared.
    vout_py = simulate(vin_cpp)
    vout_py_np = simulate(vin_np)

    d_in = float(np.max(np.abs(vin_cpp - vin_np)))
    d_out = float(np.max(np.abs(vout_cpp - vout_py)))
    bit_equal = int(np.sum(vout_cpp == vout_py))
    m_cpp = mse(vout_cpp, gt)
    m_py = mse(vout_py_np, gt)

    print(f"samples:                         {vout_cpp.size}")
    print(f"max |vin_cpp - vin_numpy|:       {d_in:.3e} V")
    print(f"max |vout_cpp - vout_python|:    {d_out:.3e} V  (limit {TOL_ABS:.0e})")
    print(f"bit-identical output samples:    {bit_equal} / {vout_cpp.size}")
    print(f"MSE C++ vs Simscape:             {m_cpp:.6e}")
    print(f"MSE Python vs Simscape:          {m_py:.6e}")
    print(f"MSE published:                   {PUBLISHED_MSE:.4e}")

    ok = True
    if vout_cpp.size != gt.size:
        print("FAIL: length differs from the ground truth")
        ok = False
    if not d_out < TOL_ABS:
        print("FAIL: C++ output differs from the Python port")
        ok = False
    if not abs(m_cpp - m_py) <= 1e-6 * m_py:
        print("FAIL: MSE differs from the Python port")
        ok = False
    if not abs(m_cpp - PUBLISHED_MSE) <= 0.01 * PUBLISHED_MSE:
        print("FAIL: MSE differs from the published value by more than 1 %")
        ok = False

    print("PASS" if ok else "FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
