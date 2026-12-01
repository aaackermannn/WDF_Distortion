# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
"""Phase 6: accuracy and speed of the diode solvers.

Usage:
  python solvers.py <dir> [--plot]

<dir> holds the output of the C++ program wdf_bench_solvers (ref_<solver>.csv,
static.csv, dynamic.csv and, if it was run with --time, timing.csv).

For every solver: MSE and max |error| against the Simscape ground truth for the
reference signal (with and without the windows after exact zeros of the input,
where the Simscape output has its spikes, see reference_model/FINDINGS.md),
plus the static and dynamic errors against the exact Lambert W (Fritsch)
solver and the timing.

CTest check (without --plot): the Fritsch solver reproduces the published MSE
within 1 %; Newton-Raphson and the table match it within 1 %; the two Wright
Omega approximations stay below regression bounds (about twice the MSE
measured for this study).
"""

import csv
import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.path.insert(0, str(HERE.parent / "reference_model"))

from load_gt import load_gt  # noqa: E402

SOLVERS = ["lambert_fritsch", "omega3", "omega4", "newton", "table"]
LABELS = {
    "lambert_fritsch": "Lambert W (Fritsch)",
    "omega3": "Wright Omega ω3",
    "omega4": "Wright Omega ω4",
    "newton": "Newton–Raphson",
    "table": "Table (4096, linear)",
}
PUBLISHED_MSE = 2.0941e-07
WINDOW = 8


def spike_mask(n):
    """True inside the 8-sample windows after exact zeros of the 440 Hz input (n = 1200 k)."""
    m = np.zeros(n, bool)
    for k in range(0, n, 1200):
        m[k + 1:k + 1 + WINDOW] = True
    return m


def read_rows(path):
    if not path.exists():
        return {}
    with open(path, newline="") as fh:
        return {row["solver"]: row for row in csv.DictReader(fh)}


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    d = Path(sys.argv[1])
    do_plot = "--plot" in sys.argv[2:]

    _, gt = load_gt()
    spikes = spike_mask(gt.size)

    static = {}
    with open(d / "static.csv", newline="") as fh:
        for row in csv.DictReader(fh):
            key = row["solver"]
            static[key] = max(static.get(key, 0.0), float(row["max_abs_err_b"]))
    dynamic = read_rows(d / "dynamic.csv")
    timing = read_rows(d / "timing.csv")

    results = {}
    for s in SOLVERS:
        y = np.loadtxt(d / f"ref_{s}.csv", delimiter=",", skiprows=1)[:, 1]
        e = y - gt
        r = {
            "mse_vs_simscape": float(np.mean(e ** 2)),
            "mse_vs_simscape_outside_spikes": float(np.mean(e[~spikes] ** 2)),
            "max_abs_err_vs_simscape": float(np.max(np.abs(e))),
            "max_abs_err_vs_simscape_outside_spikes": float(np.max(np.abs(e[~spikes]))),
            "static_max_abs_err_b_vs_exact": static[s],
            "max_abs_err_vout_vs_exact_ref": float(dynamic[s]["max_abs_err_ref_si"]),
            "max_abs_err_vout_vs_exact_ge_drive": float(dynamic[s]["max_abs_err_ge_drive"]),
        }
        if s in timing:
            t = timing[s]
            r.update({
                "ns_per_reflect": float(t["ns_per_reflect"]),
                "ns_per_clipper_sample": float(t["ns_per_clipper_sample"]),
                "ns_per_pedal_sample_4x": float(t["ns_per_pedal_sample_4x"]),
            })
            if s == "newton":
                r["newton_mean_iterations"] = float(t["newton_mean_iterations"])
                r["newton_max_iterations"] = int(t["newton_max_iterations"])
        results[s] = r

    print(f"{'solver':22s} {'MSE vs gt':>11s} {'MSE w/o spk':>11s} {'max|e| gt':>10s} "
          f"{'static|db|':>10s} {'ref|dv|':>10s} {'Ge|dv|':>10s} {'ns/refl':>8s} {'ns/clip':>8s} {'ns/pedal4x':>10s}")
    for s, r in results.items():
        print(f"{LABELS[s]:22s} {r['mse_vs_simscape']:11.4e} {r['mse_vs_simscape_outside_spikes']:11.4e} "
              f"{r['max_abs_err_vs_simscape']:10.3e} {r['static_max_abs_err_b_vs_exact']:10.2e} "
              f"{r['max_abs_err_vout_vs_exact_ref']:10.2e} {r['max_abs_err_vout_vs_exact_ge_drive']:10.2e} "
              f"{r.get('ns_per_reflect', float('nan')):8.1f} {r.get('ns_per_clipper_sample', float('nan')):8.1f} "
              f"{r.get('ns_per_pedal_sample_4x', float('nan')):10.1f}")

    ok = True
    ref = results["lambert_fritsch"]["mse_vs_simscape"]
    if abs(ref - PUBLISHED_MSE) > 0.01 * PUBLISHED_MSE:
        print("FAIL: Fritsch solver does not reproduce the published MSE")
        ok = False
    # Exact solvers must match the reference; the approximations must not get
    # worse than measured when this study was made (regression bounds, ~2x margin).
    for s, r in results.items():
        if s in ("newton", "table") and abs(r["mse_vs_simscape"] - ref) > 0.01 * ref:
            print(f"FAIL: {s} MSE differs from the reference solver by more than 1 %")
            ok = False
    for s, bound in (("omega4", 1e-6), ("omega3", 1e-4)):
        if not results[s]["mse_vs_simscape"] < bound:
            print(f"FAIL: {s} MSE above its regression bound {bound:g}")
            ok = False

    if do_plot:
        plot(results)

    print("PASS" if ok else "FAILED")
    return 0 if ok else 1


def plot(results):
    import plot_style
    import matplotlib.pyplot as plt

    plot_style.apply()
    (HERE / "figures").mkdir(exist_ok=True)
    (HERE / "results").mkdir(exist_ok=True)
    (HERE / "results" / "solvers.json").write_text(json.dumps(results, indent=2))

    if "ns_per_reflect" not in results["table"]:
        return
    fig, ax = plt.subplots(figsize=(7.5, 4.2))
    floor = 1e-16
    for i, (s, r) in enumerate(results.items()):
        err = max(r["max_abs_err_vout_vs_exact_ge_drive"], floor)
        ax.loglog(r["ns_per_pedal_sample_4x"], err, "o", markersize=8, color=plot_style.SERIES[i % 4]
                  if i < 4 else "#e87ba4")
        dx, dy, ha = {"lambert_fritsch": (-8, 10, "right"), "newton": (8, 10, "left")}.get(s, (8, 0, "left"))
        ax.annotate(LABELS[s], (r["ns_per_pedal_sample_4x"], err), xytext=(dx, dy), ha=ha,
                    textcoords="offset points", va="center", fontsize=9, color=plot_style.INK_2)
    ax.axhline(floor, color=plot_style.MUTED, linewidth=0.6, linestyle=":")
    ax.annotate("exact (reference)", (22, floor), xytext=(0, 4), textcoords="offset points",
                fontsize=8, color=plot_style.MUTED)
    ax.set_xlim(15, 400)
    ticks = [20, 30, 50, 100, 200, 400]
    ax.set_xticks(ticks, [str(t) for t in ticks])
    ax.xaxis.set_minor_locator(plt.NullLocator())
    ax.set_ylim(3e-17, 0.1)
    ax.set_xlabel("Full pedal at 4x (192 kHz): ns per sample")
    ax.set_ylabel("max |vout − exact| [V], Ge, 4.5 V drive")
    ax.set_title("Diode solvers: cost vs accuracy")
    fig.tight_layout()
    fig.savefig(HERE / "figures" / "cost_vs_accuracy.png")
    plt.close(fig)


if __name__ == "__main__":
    sys.exit(main())
