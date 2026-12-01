# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
"""Phase 5: aliasing of the full plugin at 1x / 2x / 4x / 8x oversampling.

Usage:
  python aliasing.py <render-dir> [--plot]

<render-dir> holds the WAV files written by the C++ program
pedal_aliasing_render (and cpu.csv if it was run with --cpu): a 3109 Hz
sine, 0.1 V, Distortion 10, Output 10, at 48 kHz, through the plugin
processor including its oversampling.

The last 48000 samples (1 s, after all transients) are analysed with an FFT.
The tone and every aliased component are whole numbers of Hz, so the signal
is exactly periodic in the window: a rectangular window has no leakage, and
each component sits on one bin. Harmonic bins are k * 3109 Hz below Nyquist;
every other bin from 20 Hz up is counted as aliasing (non-harmonic) power.

Reported per diode and factor, relative to the total harmonic power (dBc):
total aliasing power, aliasing power below the fundamental (where it is not
masked by harmonics), and the strongest single aliased component.

As a CTest check (without --plot) the script requires the aliasing power to
fall with every doubling of the factor and to be at least 40 dB lower at 8x
than at 1x.
"""

import csv
import json
import sys
from pathlib import Path

import numpy as np
import soundfile as sf

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

FS = 48000
F0 = 3109
FACTORS = [1, 2, 4, 8]
DIODES = {"si": "Si 1N914", "ge": "Ge 1N34A"}


def analyse(path):
    x, fs = sf.read(path, dtype="float64")
    assert fs == FS
    seg = x[-FS:]
    p = np.abs(np.fft.rfft(seg)) ** 2
    f = np.arange(p.size)  # 1 Hz bins
    harm = np.zeros(p.size, bool)
    harm[np.arange(1, (FS // 2) // F0 + 1) * F0] = True
    alias = (f >= 20) & ~harm
    p_h = p[harm].sum()
    i_max = np.flatnonzero(alias)[np.argmax(p[alias])]
    below = alias & (f < F0)
    return {
        "harmonic_power_dbfs": float(10 * np.log10(p_h / (FS / 2) ** 2 * 2)),
        "aliasing_dbc": float(10 * np.log10(p[alias].sum() / p_h)),
        "aliasing_below_f0_dbc": float(10 * np.log10(p[below].sum() / p_h)),
        "strongest_alias_dbc": float(10 * np.log10(p[i_max] / p_h)),
        "strongest_alias_hz": int(f[i_max]),
    }, f, p, harm


def read_cpu(directory):
    path = Path(directory) / "cpu.csv"
    if not path.exists():
        return {}
    out = {}
    with open(path, newline="") as fh:
        for row in csv.DictReader(fh):
            out[(row["diode"], int(row["factor"]))] = {
                "latency_samples": int(row["latency_samples"]),
                "cpu_percent_realtime": 100 * float(row["seconds_per_second"]),
                "ns_per_sample_per_channel": float(row["ns_per_sample_per_channel"]),
            }
    return out


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    directory = Path(sys.argv[1])
    do_plot = "--plot" in sys.argv[2:]
    cpu = read_cpu(directory)

    results, spectra = {}, {}
    ok = True
    for d in DIODES:
        prev = None
        for L in FACTORS:
            r, f, p, harm = analyse(directory / f"{d}_{L}x.wav")
            r.update(cpu.get((d, L), {}))
            results[f"{d}_{L}x"] = r
            spectra[(d, L)] = (f, p, harm)
            line = (f"{DIODES[d]:9s} {L}x: aliasing {r['aliasing_dbc']:7.2f} dBc, below f0 "
                    f"{r['aliasing_below_f0_dbc']:7.2f} dBc, strongest {r['strongest_alias_dbc']:7.2f} dBc "
                    f"@ {r['strongest_alias_hz']} Hz")
            if "cpu_percent_realtime" in r:
                line += f", CPU {r['cpu_percent_realtime']:.2f} %, latency {r['latency_samples']}"
            print(line)
            if prev is not None and not r["aliasing_dbc"] < prev:
                print(f"FAIL: aliasing does not decrease from {L // 2}x to {L}x ({d})")
                ok = False
            prev = r["aliasing_dbc"]
        gain = results[f"{d}_1x"]["aliasing_dbc"] - results[f"{d}_8x"]["aliasing_dbc"]
        if gain < 40:
            print(f"FAIL: 8x reduces aliasing by only {gain:.1f} dB ({d})")
            ok = False

    if do_plot:
        plot(results, spectra)

    print("PASS" if ok else "FAILED")
    return 0 if ok else 1


def plot(results, spectra):
    import plot_style
    import matplotlib.pyplot as plt

    plot_style.apply()
    (HERE / "figures").mkdir(exist_ok=True)
    (HERE / "results").mkdir(exist_ok=True)
    (HERE / "results" / "aliasing.json").write_text(json.dumps(results, indent=2))

    # Spectra, Si diodes, one panel per factor.
    fig, axes = plt.subplots(len(FACTORS), 1, figsize=(8, 8.4), sharex=True)
    for ax, L in zip(axes, FACTORS):
        f, p, harm = spectra[("si", L)]
        ref = p[harm].max()
        db = 10 * np.log10(np.maximum(p / ref, 1e-30))
        alias = (f >= 20) & ~harm & (db > -160)
        ax.vlines(f[alias], -160, db[alias], color=plot_style.SERIES[1], linewidth=0.6, label="aliased")
        ax.vlines(f[harm], -160, db[harm], color=plot_style.SERIES[0], linewidth=1.6, label="harmonics")
        ax.set_ylim(-140, 5)
        ax.set_ylabel("dB")
        r = results[f"si_{L}x"]
        ax.set_title(f"{L}x oversampling: aliasing {r['aliasing_dbc']:.1f} dBc", fontsize=10)
    axes[0].legend(loc="upper right", fontsize=8)
    axes[-1].set_xlabel("Frequency [Hz]")
    axes[-1].set_xlim(0, FS / 2)
    fig.suptitle("3109 Hz, 0.1 V, Distortion 10, Si diodes, 48 kHz (re strongest harmonic)",
                 x=0.02, ha="left", fontsize=11, fontweight="bold")
    fig.tight_layout()
    fig.savefig(HERE / "figures" / "spectra_si.png")
    plt.close(fig)

    # Aliasing level vs factor.
    fig, ax = plt.subplots(figsize=(7, 3.6))
    for i, d in enumerate(DIODES):
        y = [results[f"{d}_{L}x"]["aliasing_dbc"] for L in FACTORS]
        ax.plot(FACTORS, y, "o-", color=plot_style.SERIES[i], markersize=6, label=DIODES[d])
        ax.annotate(f"{y[-1]:.1f}", (FACTORS[-1], y[-1]), xytext=(6, 0), textcoords="offset points",
                    color=plot_style.INK_2, fontsize=9, va="center")
    ax.set_xscale("log", base=2)
    ax.set_xticks(FACTORS, [f"{L}x" for L in FACTORS])
    ax.xaxis.set_minor_locator(plt.NullLocator())
    ax.set_xlabel("Oversampling factor")
    ax.set_ylabel("Aliasing power [dBc]")
    ax.set_title("Total aliasing power vs oversampling (3109 Hz, Distortion 10)")
    ax.legend(loc="upper right")
    fig.tight_layout()
    fig.savefig(HERE / "figures" / "aliasing_vs_factor.png")
    plt.close(fig)


if __name__ == "__main__":
    sys.exit(main())
