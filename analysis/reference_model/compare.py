# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
"""Phase 1, step 3: reproduce the published MSE of the reference model and plot it.

Run from anywhere:  analysis/.venv/Scripts/python analysis/reference_model/compare.py
Writes figures/*.png and results/compare.json next to this script.
"""

import json
import math
import sys
from pathlib import Path

import numpy as np
from scipy.special import lambertw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent))

import plot_style  # noqa: E402
from lambert_w import lambert_w_fritsch  # noqa: E402
from load_gt import load_gt  # noqa: E402
from wdf_reference import ETA, F0, IS, VT, mse, reference_input, simulate  # noqa: E402

import matplotlib.pyplot as plt  # noqa: E402

PUBLISHED_MSE = 2.0941e-07
FIG = HERE / "figures"
RES = HERE / "results"


def main():
    plot_style.apply()
    FIG.mkdir(exist_ok=True)
    RES.mkdir(exist_ok=True)

    t, vin = reference_input()
    t_gt, v_gt = load_gt()
    if t.size != t_gt.size:
        raise SystemExit(f"length mismatch: {t.size} vs {t_gt.size}")

    vout, rec = simulate(vin, record=True)
    err = vout - v_gt
    m = mse(vout, v_gt)
    rel = abs(m - PUBLISHED_MSE) / PUBLISHED_MSE

    # Cross-check of the Lambert W port against scipy on every argument the run uses.
    z1 = rec["Z"][1]
    eta_vt = ETA * VT
    x = (z1 * IS / eta_vt) * np.exp((z1 * IS + np.abs(rec["b1"])) / eta_vt)
    w_fritsch = np.array([lambert_w_fritsch(xi) for xi in x])
    w_scipy = lambertw(x).real
    w_rel_err = float(np.max(np.abs(w_fritsch - w_scipy) / np.maximum(w_scipy, 1e-300)))

    out = {
        "samples": int(t.size),
        "fs_hz": 96000,
        "max_abs_time_mismatch_s": float(np.max(np.abs(t - t_gt))),
        "mse": m,
        "published_mse": PUBLISHED_MSE,
        "mse_relative_difference": rel,
        "max_abs_error_v": float(np.max(np.abs(err))),
        "rms_error_v": float(math.sqrt(m)),
        "Z1_ohm": z1,
        "lambert_x_range": [float(x.min()), float(x.max())],
        "lambert_fritsch_vs_scipy_max_rel_err": w_rel_err,
    }
    (RES / "compare.json").write_text(json.dumps(out, indent=2))

    print(f"MSE = {m:.6e}  (published {PUBLISHED_MSE:.4e}, rel. diff {rel * 100:.3f} %)")
    print(f"max |error| = {out['max_abs_error_v'] * 1e3:.3f} mV")
    print(f"Lambert W, Fritsch vs scipy: max rel. error {w_rel_err:.2e} over x in [{x.min():.3g}, {x.max():.3g}]")

    # --- Figures ----------------------------------------------------------------
    lim = 5 / F0
    sel = t <= lim

    fig, ax = plt.subplots(figsize=(8, 3.6))
    ax.plot(t[sel] * 1e3, v_gt[sel], color=plot_style.SERIES[0], label="Simscape (gt)")
    ax.plot(t[sel] * 1e3, vout[sel], color=plot_style.SERIES[1], linestyle=(0, (4, 3)), label="WDF (Python port)")
    ax.set_xlim(0, lim * 1e3)
    ax.set_xlabel("Time [ms]")
    ax.set_ylabel("$V_{out}$ [V]")
    ax.set_title("Output: WDF vs Simscape, first 5 periods (440 Hz, 1.5 V, 96 kHz)")
    ax.legend(loc="upper right")
    fig.tight_layout()
    fig.savefig(FIG / "comparison.png")
    plt.close(fig)

    fig, ax = plt.subplots(figsize=(8, 3.2))
    ax.plot(t[sel] * 1e3, err[sel] * 1e3, color=INK_LINE)
    ax.set_xlim(0, lim * 1e3)
    ax.set_xlabel("Time [ms]")
    ax.set_ylabel("Error [mV]")
    ax.set_title(f"Error WDF − Simscape, first 5 periods (MSE over 1 s = {m:.4e} V²)")
    fig.tight_layout()
    fig.savefig(FIG / "error.png")
    plt.close(fig)

    fig, ax = plt.subplots(figsize=(8, 3.2))
    ax.plot(t * 1e3, err * 1e3, color=INK_LINE, linewidth=0.8)
    ax.set_xlim(0, 1e3)
    ax.set_xlabel("Time [ms]")
    ax.set_ylabel("Error [mV]")
    ax.set_title("Error WDF − Simscape over the full 1 s: 79 spikes, one every 12.5 ms")
    fig.tight_layout()
    fig.savefig(FIG / "error_full.png")
    plt.close(fig)


INK_LINE = plot_style.INK_2

if __name__ == "__main__":
    main()
