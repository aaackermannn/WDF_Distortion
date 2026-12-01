# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
"""Phase 1, step 4: where do the periodic error spikes come from?

Tests the hypotheses listed in docs/IMPLEMENTATION_PLAN.md and a few more,
then writes results/spikes.json and figures/spike_*.png. The conclusions are
in FINDINGS.md.

Run:  analysis/.venv/Scripts/python analysis/reference_model/spikes.py
"""

import json
import math
import re
import sys
import zipfile
from pathlib import Path

import numpy as np
from scipy.special import lambertw

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent))

import plot_style  # noqa: E402
from lambert_w import lambert_w_fritsch  # noqa: E402
from load_gt import REPO_ROOT, load_gt  # noqa: E402
from wdf_reference import (  # noqa: E402
    C2, ETA, F0, FS, IS, R1, RIN, ROUT, VT, antiparallel_diodes, mse, reference_input, simulate)

import matplotlib.pyplot as plt  # noqa: E402

SLX = REPO_ROOT / "reference" / "Code" / "diode_clipper_SSC.slx"
FIG = HERE / "figures"
RES = HERE / "results"
WINDOW = 8          # samples after an exact source zero that count as "spike"
OS_FACTORS = [1, 2, 4, 8, 16]


def simscape_settings():
    """Read solver and diode settings from the .slx (a zip of XML files), read-only."""
    with zipfile.ZipFile(SLX) as z:
        cfg = z.read("simulink/configSet0.xml").decode("utf-8")
        root = z.read("simulink/systems/system_root.xml").decode("utf-8")

    def p(xml, name):
        m = re.search(rf'<P Name="{name}"[^>]*>([^<]*)</P>', xml)
        return m.group(1) if m else None

    d1 = re.search(r'<Block BlockType="Reference" Name="D1"(.*?)</Block>', root, re.S).group(1)
    src = re.search(r'<Block BlockType="Reference" Name="AC Voltage Source"(.*?)</Block>', root, re.S).group(1)
    return {
        "solver": p(cfg, "SolverName"),
        "fixed_step": p(cfg, "FixedStep"),
        "newton_iterations_per_step": p(cfg, "NumberNewtonIterations"),
        "diode_model": p(d1, "ModelType"),
        "diode_IS": p(d1, "IS"),
        "diode_N": p(d1, "ec"),
        "diode_RS": p(d1, "RS"),
        "diode_CJ": p(d1, "CJ"),
        "diode_Tmeas_degC": p(d1, "Tmeas"),
        "source_amp": p(src, "amp"),
        "source_frequency": p(src, "frequency"),
    }


def diode_scipy(a, z):
    eta_vt = ETA * VT
    x = (z * IS / eta_vt) * math.exp((z * IS + abs(a)) / eta_vt)
    w = lambertw(x).real
    return float(np.sign(a)) * (abs(a) + 2 * z * IS - 2 * eta_vt * w)


def diode_tight(a, z):
    return antiparallel_diodes(a, z, lambert_w=lambda x: lambert_w_fritsch(x, thresh=0.0))


def main():
    plot_style.apply()
    FIG.mkdir(exist_ok=True)
    RES.mkdir(exist_ok=True)
    out = {}

    t, vin = reference_input()
    t_gt, gt = load_gt()
    vout, rec = simulate(vin, record=True)
    err = vout - gt
    ts = 1 / FS

    # --- Simscape setup, read from the model file --------------------------------
    out["simscape"] = simscape_settings()

    # --- Where are the spikes? ---------------------------------------------------
    exact_all = np.flatnonzero(np.abs(vin) < 1e-12)   # includes n = 0 (start)
    exact = exact_all[exact_all > 0]
    spike_idx = exact + 1
    spike_idx = spike_idx[spike_idx < t.size]
    in_window = np.zeros(t.size, bool)
    for k in exact_all:
        in_window[k + 1:k + 1 + WINDOW] = True

    big = np.flatnonzero(np.abs(err) > 1e-3)       # |error| > 1 mV
    out["spikes"] = {
        "samples_per_period": FS / F0,
        "exact_source_zero_samples": int(exact.size),
        "spike_period_samples": sorted(set(np.diff(exact).tolist())),
        "spike_period_ms": float(np.diff(exact).mean() * ts * 1e3),
        "abs_error_at_spike_mV": [float(np.min(np.abs(err[spike_idx])) * 1e3),
                                  float(np.max(np.abs(err[spike_idx])) * 1e3)],
        "startup_error_n1_to_n4_mV": (err[1:5] * 1e3).tolist(),
        "samples_with_abs_error_over_1mV": int(big.size),
        "of_them_inside_spike_windows": int(in_window[big].sum()),
        "mse_all": mse(vout, gt),
        "mse_outside_spike_windows": mse(vout[~in_window], gt[~in_window]),
        "share_of_mse_from_spike_windows": float(np.sum(err[in_window] ** 2) / np.sum(err ** 2)),
        "share_of_samples_in_spike_windows": float(in_window.mean()),
        "max_abs_error_outside_windows_mV": float(np.max(np.abs(err[~in_window])) * 1e3),
    }

    # Error vs the position of the source zero crossing inside a sampling interval.
    # Zero crossings at t_c = j / (2 f0); the first sample at or after t_c is at
    # offset d = (ceil(t_c/Ts) - t_c/Ts) samples, d in [0, 1).
    j = np.arange(1, int(2 * F0 * t[-1]))
    tc = j / (2 * F0) / ts
    first = np.ceil(tc - 1e-9).astype(int)
    offset = first - tc
    peak = np.array([np.max(np.abs(err[f:f + WINDOW])) for f in first])
    offs_unique = np.unique(np.round(offset, 6))
    by_offset = {f"{o:.4f}": float(np.max(peak[np.isclose(offset, o, atol=1e-5)]) * 1e3) for o in offs_unique}
    out["spikes"]["max_abs_error_mV_by_zero_crossing_offset"] = by_offset

    # --- Decay of a spike: which integration rule does it follow? ----------------
    r_node = ROUT * (R1 + RIN) / (ROUT + R1 + RIN)   # diodes off, C1 ~ short at this rate
    tau = r_node * C2
    pred_be = 1 / (1 + ts / tau)
    pred_trap = (1 - ts / (2 * tau)) / (1 + ts / (2 * tau))
    vbe = simulate(vin, cap_rule="backward_euler")
    err_be = vbe - gt
    ratios_trap, ratios_be = [], []
    for k in exact[:-1]:
        s = k + 1
        ratios_trap.append(err[s + 1:s + 4] / err[s:s + 3])
        ratios_be.append(err_be[s + 1:s + 4] / err_be[s:s + 3])
    out["decay"] = {
        "tau_s": tau,
        "predicted_ratio_backward_euler": pred_be,
        "predicted_ratio_trapezoidal": pred_trap,
        "measured_ratio_err_wdf_trap_mean": np.mean(ratios_trap, axis=0).tolist(),
        "measured_ratio_err_wdf_be_mean": np.mean(ratios_be, axis=0).tolist(),
    }

    # --- H2: sign(a) near a = 0 ------------------------------------------------------
    b1 = rec["b1"]
    nz = np.flatnonzero(np.abs(b1) > 0)
    k_min = nz[np.argmin(np.abs(b1[nz]))]
    sign_changes = int(np.sum(np.signbit(b1[1:-1]) != np.signbit(b1[2:])))
    out["h_sign"] = {
        "abs_b1_at_spike_samples_V": [float(np.min(np.abs(b1[spike_idx]))), float(np.max(np.abs(b1[spike_idx])))],
        "sign_changes_of_b1": sign_changes,
        "smallest_nonzero_abs_b1_V": float(abs(b1[k_min])),
        "abs_error_at_that_sample_mV": float(abs(err[k_min]) * 1e3),
        "diode_continuity_f_of_plus_minus_1e-12": [antiparallel_diodes(1e-12, rec["Z"][1]),
                                                   antiparallel_diodes(-1e-12, rec["Z"][1])],
    }

    # --- H3: Lambert W convergence threshold ----------------------------------------
    v_scipy = simulate(vin, diode=diode_scipy)
    v_tight = simulate(vin, diode=diode_tight)
    eta_vt = ETA * VT
    z1 = rec["Z"][1]
    iters = []
    st = {}
    for a in b1:
        lambert_w_fritsch((z1 * IS / eta_vt) * math.exp((z1 * IS + abs(a)) / eta_vt), stats=st)
        iters.append(st["iters"])
    out["h_lambert"] = {
        "threshold_in_source": 10e-12,
        "iterations_histogram": {str(i): int(c) for i, c in enumerate(np.bincount(iters)) if c},
        "max_abs_dvout_fritsch_vs_scipy_V": float(np.max(np.abs(vout - v_scipy))),
        "max_abs_dvout_fritsch_vs_threshold0_V": float(np.max(np.abs(vout - v_tight))),
    }

    # --- H1 + extra: time grid and discretization error --------------------------------
    # The WDF is re-run with the analytic sine at L*96 kHz and read back at the
    # 96 kHz instants. L = 16 serves as the near-continuous reference.
    runs = {}
    for L in OS_FACTORS:
        _, vin_l = reference_input(fs=FS * L)
        runs[L] = simulate(vin_l, fs=FS * L)[::L]
    ref = runs[OS_FACTORS[-1]]
    out["h_timegrid"] = {
        "max_abs_t_minus_t_gt_s": float(np.max(np.abs(t - t_gt))),
        "gt_dt_min_s": float(np.diff(t_gt).min()),
        "gt_dt_max_s": float(np.diff(t_gt).max()),
    }
    out["discretization"] = {
        "reference": f"WDF trapezoidal at {OS_FACTORS[-1]}x96 kHz",
        "mse_wdf_Lx_vs_reference": {str(L): mse(runs[L], ref) for L in OS_FACTORS[:-1]},
        "mse_gt_vs_reference": mse(gt, ref),
        "mse_gt_vs_reference_outside_windows": mse(gt[~in_window], ref[~in_window]),
        "mse_wdf_be_96k_vs_reference": mse(vbe, ref),
        "mse_wdf_be_96k_vs_gt": mse(vbe, gt),
        "mse_wdf_be_96k_vs_gt_outside_windows": mse(vbe[~in_window], gt[~in_window]),
    }

    (RES / "spikes.json").write_text(json.dumps(out, indent=2, default=float))
    print(json.dumps(out, indent=2, default=float))

    # --- Figures -------------------------------------------------------------------------
    c = int(exact[0])
    n = np.arange(c - 6, c + 10)
    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(8, 5.6), sharex=True,
                                   gridspec_kw={"height_ratios": [3, 2]})
    ax1.plot(n, gt[n] * 1e3, "o-", color=plot_style.SERIES[0], markersize=4, label="Simscape (gt)")
    ax1.plot(n, vout[n] * 1e3, "s--", color=plot_style.SERIES[1], markersize=4, label="WDF")
    ax1.axvline(c, color=plot_style.MUTED, linewidth=0.8)
    ax1.annotate("input = 0 exactly", (c, ax1.get_ylim()[1]), xytext=(4, -12),
                 textcoords="offset points", color=plot_style.INK_2, fontsize=9)
    ax1.set_ylabel("$V_{out}$ [mV]")
    ax1.set_title(f"Spike at n = {c + 1}: Simscape lags one sample, then relaxes")
    ax1.legend(loc="upper right")

    s = np.arange(c + 1, c + 8)
    ax2.semilogy(s, np.abs(err_be[s]) * 1e3, "o", color=plot_style.SERIES[2], markersize=5,
                 label="|WDF(backward Euler) − gt|")
    ax2.semilogy(s, np.abs(err_be[c + 1]) * 1e3 * pred_be ** (s - c - 1), "-", color=plot_style.SERIES[2],
                 linewidth=1, label=f"backward-Euler decay, ×{pred_be:.3f} per sample")
    ax2.semilogy(s, np.abs(err[s]) * 1e3, "s", color=plot_style.SERIES[1], markersize=4,
                 label="|WDF(trapezoidal) − gt|")
    ax2.set_xlabel("Sample index n")
    ax2.set_ylabel("|error| [mV]")
    ax2.legend(loc="upper right", fontsize=8)
    fig.tight_layout()
    fig.savefig(FIG / "spike_zoom.png")
    plt.close(fig)

    fig, ax = plt.subplots(figsize=(8, 3.4))
    xs = [float(k) for k in by_offset]
    ys = list(by_offset.values())
    ax.semilogy(xs, ys, "o", color=plot_style.SERIES[0], markersize=7)
    ax.set_xlabel("Offset of the first sample after the source zero crossing [samples]")
    ax.set_ylabel("max |error| after crossing [mV]")
    ax.set_title("Only crossings that land exactly on a sample (offset 0) give a spike")
    ax.annotate(f"{ys[0]:.1f} mV", (xs[0], ys[0]), xytext=(8, -4), textcoords="offset points",
                color=plot_style.INK_2, fontsize=9)
    fig.tight_layout()
    fig.savefig(FIG / "spike_vs_offset.png")
    plt.close(fig)

    fig, ax = plt.subplots(figsize=(8, 3.6))
    ls = OS_FACTORS[:-1]
    ax.loglog(ls, [out["discretization"]["mse_wdf_Lx_vs_reference"][str(L)] for L in ls], "o-",
              color=plot_style.SERIES[1], markersize=6, label="WDF at L×96 kHz")
    ax.axhline(out["discretization"]["mse_gt_vs_reference"], color=plot_style.SERIES[0],
               label="Simscape gt (96 kHz, backward Euler)")
    ax.axhline(out["discretization"]["mse_gt_vs_reference_outside_windows"], color=plot_style.SERIES[0],
               linestyle="--", linewidth=1, label="Simscape gt, spike windows removed")
    ax.set_xticks(ls, [str(L) for L in ls])
    ax.xaxis.set_minor_locator(plt.NullLocator())
    ax.set_xlabel("Oversampling factor L")
    ax.set_ylabel(f"MSE vs WDF at {OS_FACTORS[-1]}×96 kHz [V²]")
    ax.set_title("Distance to the near-continuous solution")
    ax.legend(loc="center right", fontsize=8)
    fig.tight_layout()
    fig.savefig(FIG / "discretization.png")
    plt.close(fig)


if __name__ == "__main__":
    main()
