# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
"""Phase 4: frequency response of the C++ op-amp stage vs the analytic transfer function.

Usage:
  python freq_response.py <opamp_response.csv> [--plot]

The CSV is written by the C++ test program pedal_opamp_response (impulse
response -> DFT). Checks:
  * C++ vs the bilinear transform of the analytic H(s): relative complex error
    below 1e-6 at every frequency (the implementation is exact);
  * C++ vs the analog H(s): magnitude error in dB, reported per sample rate
    and limited in the audio band (bilinear frequency warping is the only
    expected difference).
With --plot, writes figures/opamp_response.png and results/freq_response.json.
"""

import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent))

import circuit  # noqa: E402

TOL_REL_BILINEAR = 1e-6
# Max |dB error| vs the analog TF allowed below F_CHECK (warping grows towards Nyquist).
F_CHECK = 5000.0
TOL_DB_ANALOG = 0.2


def load(path):
    data = np.genfromtxt(path, delimiter=",", names=True)
    return data


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    data = load(sys.argv[1])
    do_plot = "--plot" in sys.argv[2:]

    ok = True
    summary = {"tolerances": {"rel_bilinear": TOL_REL_BILINEAR, "db_analog_below_hz": F_CHECK,
                              "db_analog": TOL_DB_ANALOG}, "cases": []}
    for fs in np.unique(data["fs"]):
        for d in np.unique(data["d"]):
            sel = (data["fs"] == fs) & (data["d"] == d)
            f = data["f"][sel]
            h_cpp = data["re"][sel] + 1j * data["im"][sel]
            h_bil = circuit.bilinear_response(d, f, fs)
            h_ana = circuit.analog_response(d, f)
            rel = float(np.max(np.abs(h_cpp - h_bil) / np.abs(h_bil)))
            db_err = 20 * np.log10(np.abs(h_cpp)) - 20 * np.log10(np.abs(h_ana))
            band = f <= F_CHECK
            case = {
                "fs": float(fs), "d": float(d),
                "rv_ohm": float(circuit.distortion_resistance(d)),
                "peak_gain_db": float(np.max(20 * np.log10(np.abs(h_cpp)))),
                "peak_freq_hz": float(f[np.argmax(np.abs(h_cpp))]),
                "max_rel_err_vs_bilinear": rel,
                "max_abs_db_err_vs_analog_below_5k": float(np.max(np.abs(db_err[band]))),
                "max_abs_db_err_vs_analog_full": float(np.max(np.abs(db_err))),
                "db_err_vs_analog_at_10k": float(np.interp(10e3, f, db_err)),
            }
            summary["cases"].append(case)
            flag = "ok"
            if rel >= TOL_REL_BILINEAR or case["max_abs_db_err_vs_analog_below_5k"] >= TOL_DB_ANALOG:
                flag = "FAIL"
                ok = False
            print(f"fs {fs:6.0f}  d {d:4.2f}  RV {case['rv_ohm']:9.0f}  peak {case['peak_gain_db']:6.2f} dB "
                  f"@ {case['peak_freq_hz']:7.1f} Hz  rel.err vs bilinear {rel:.1e}  "
                  f"|dB err| vs analog <5k {case['max_abs_db_err_vs_analog_below_5k']:.3f}, "
                  f"@10k {case['db_err_vs_analog_at_10k']:+.2f}, full {case['max_abs_db_err_vs_analog_full']:.2f}  {flag}")

    g_min, g_max = circuit.gain_limits()
    summary["hf_gain_limits"] = {"min": g_min, "min_db": 20 * np.log10(g_min), "max": g_max, "max_db": 20 * np.log10(g_max)}
    print(f"HF gain 1 + R4/(R3+RV): min {g_min:.3f} ({20 * np.log10(g_min):.2f} dB), max {g_max:.2f} ({20 * np.log10(g_max):.2f} dB)")

    if do_plot:
        plot(data, summary)

    print("PASS" if ok else "FAILED")
    return 0 if ok else 1


def plot(data, summary):
    import plot_style
    import matplotlib.pyplot as plt

    plot_style.apply()
    (HERE / "figures").mkdir(exist_ok=True)
    (HERE / "results").mkdir(exist_ok=True)
    (HERE / "results" / "freq_response.json").write_text(json.dumps(summary, indent=2))

    fs = 48000.0
    ds = np.unique(data["d"])
    colors = plot_style.SERIES + ["#e87ba4"]
    fig, (ax, ax2) = plt.subplots(2, 1, figsize=(8, 6.4), sharex=True, gridspec_kw={"height_ratios": [3, 1.4]})
    f_dense = np.logspace(1, np.log10(0.45 * fs), 400)
    for i, d in enumerate(ds):
        sel = (data["fs"] == fs) & (data["d"] == d)
        f = data["f"][sel]
        h_cpp = data["re"][sel] + 1j * data["im"][sel]
        ax.semilogx(f_dense, 20 * np.log10(np.abs(circuit.analog_response(d, f_dense))), color=colors[i],
                    linewidth=1.5, label=f"Distortion {10 * d:g}")
        ax.semilogx(f, 20 * np.log10(np.abs(h_cpp)), "o", color=colors[i], markersize=2.5)
    # The error hardly depends on the knob; show it per sample rate at Distortion 10.
    for j, rate in enumerate(np.unique(data["fs"])):
        sel = (data["fs"] == rate) & (data["d"] == ds[-1])
        f = data["f"][sel]
        h_cpp = data["re"][sel] + 1j * data["im"][sel]
        db_err = 20 * np.log10(np.abs(h_cpp)) - 20 * np.log10(np.abs(circuit.analog_response(ds[-1], f)))
        keep = f <= 0.45 * fs
        ax2.semilogx(f[keep], db_err[keep], color=plot_style.INK_2, linewidth=1.2,
                     linestyle=["-", "--", ":"][j % 3], label=f"{rate / 1000:g} kHz")
    ax.set_ylabel("Gain [dB]")
    ax.set_title("Op-amp stage at 48 kHz: analytic H(s) (lines) vs C++ (dots)")
    ax.legend(loc="upper left", fontsize=8, ncol=1)
    ax2.set_xlabel("Frequency [Hz]")
    ax2.set_ylabel("C++ − H(s) [dB]")
    ax2.set_xlim(10, 0.45 * fs)
    ax2.legend(loc="lower left", fontsize=8, title="C++ sample rate", title_fontsize=8)
    ax2.axvline(F_CHECK, color=plot_style.MUTED, linewidth=0.8, linestyle="--")
    fig.tight_layout()
    fig.savefig(HERE / "figures" / "opamp_response.png")
    plt.close(fig)


if __name__ == "__main__":
    sys.exit(main())
