# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
"""Phase 8: listening examples (dry / processed) through the plugin processor.

Usage:
  python make_examples.py --synthetic            # generated plucked-string riff
  python make_examples.py --freepats <dir>       # fragment built from FreePats DI notes
  python make_examples.py <di.wav> <set-name>    # a guitar DI recording

Runs the C++ program wdf_render_audio (plugin/build/tests/Release), which
processes the input with four presets at 4x oversampling and compensates the
latency. The renders are then loudness-matched (same RMS, -20 dBFS) so that
the presets can be compared by ear without the level differences of the pedal
(the Ge settings are quieter), and saved as 16-bit FLAC in <set-name>/ with a
levels.csv that lists the raw levels and the applied gains.

The synthetic source is a Karplus-Strong plucked string (K. Karplus, A. Strong,
"Digital Synthesis of Plucked-String and Drum Timbres", Computer Music
Journal 7(2), 1983) playing power chords. It is generated here, so it carries
no third-party rights, but it is not a real guitar.

The FreePats source is a fragment assembled from single-note direct (DI)
recordings of a Fender electric guitar: "FSBS Electric Guitar Direct" by
FreePats (freepats.zenvoid.org), CC0 1.0, files <note>_01.wav of the six open
strings from github.com/freepats/electric-guitar-FSBS-direct. FreePats
normalises every note to 0 dBFS, so each note is scaled to 0.1 V peak
(200 mVpp), the upper end of the "standard guitar signal (100 - 200mVpp)"
quoted by ElectroSmash's analysis of the pedal.
"""

import csv
import subprocess
import sys
from pathlib import Path

import numpy as np
import soundfile as sf

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
RENDERER = REPO / "plugin" / "build" / "tests" / "Release" / "wdf_render_audio.exe"
WORK = REPO / "plugin" / "build" / "audio_examples"
PRESETS = {
    "dry": "input, unprocessed",
    "ge_dist3": "Ge 1N34A, Distortion 3, Output 10, 4x",
    "ge_dist6": "Ge 1N34A, Distortion 6, Output 10, 4x",
    "ge_dist10": "Ge 1N34A, Distortion 10, Output 10, 4x",
    "si_dist6": "Si 1N914, Distortion 6, Output 10, 4x",
}
TARGET_RMS_DBFS = -20.0


def karplus_strong(freq, seconds, fs, rng, decay=0.996):
    n = int(seconds * fs)
    period = int(round(fs / freq))
    buf = rng.uniform(-1, 1, period)
    buf = np.convolve(buf, np.ones(4) / 4, mode="same")  # softer pick
    out = np.zeros(n)
    for i in range(n):
        out[i] = buf[i % period]
        nxt = buf[(i + 1) % period]
        buf[i % period] = decay * 0.5 * (buf[i % period] + nxt)
    return out


def synthetic_riff(fs=48000):
    """Power chords E5, G5, A5, C5, D5, E5 (root + fifth + octave), 1 s each, plus a held E5."""
    rng = np.random.default_rng(2026)
    roots = [82.41, 98.00, 110.00, 130.81, 146.83, 82.41]
    total = np.zeros(int(8.0 * fs))
    for k, f in enumerate(roots):
        start = int(k * 1.0 * fs)
        dur = 2.2 if k == len(roots) - 1 else 1.0
        chord = sum(karplus_strong(f * r, dur, fs, rng) for r in (1.0, 1.5, 2.0))
        env = np.ones_like(chord)
        if k < len(roots) - 1:
            env[-int(0.03 * fs):] = np.linspace(1, 0, int(0.03 * fs))  # palm-muted release
        seg = chord * env
        total[start:start + seg.size] += seg[: total.size - start]
    return 0.2 * total / np.max(np.abs(total))  # 0.2 V peak: a single-coil-ish DI level


OPEN_STRINGS = ["E2_s1_01", "A2_s2_01", "D3_s3_01", "G3_s4_01", "B3_s5_01", "E4_s6_01"]
NOTE_PEAK_V = 0.1


def freepats_fragment(directory, fs=48000):
    """Strum of the six open strings, an eighth-note riff on the low strings, final strum (about 12 s)."""
    notes = {}
    for name in OPEN_STRINGS:
        x, rate = sf.read(Path(directory) / f"{name}.wav", dtype="float64")
        if rate != fs:
            raise SystemExit(f"{name}: expected {fs} Hz, got {rate}")
        notes[name[:2]] = NOTE_PEAK_V * x / np.max(np.abs(x))

    total = np.zeros(int(12.5 * fs))

    def place(note, t, length, fade=0.05):
        x = notes[note][: int(length * fs)].copy()
        n_fade = int(fade * fs)
        x[-n_fade:] *= np.linspace(1, 0, n_fade)
        a = int(t * fs)
        total[a:a + x.size] += x[: total.size - a]

    def strum(t, length, gap=0.012, order=("E2", "A2", "D3", "G3", "B3", "E4")):
        for k, note in enumerate(order):
            place(note, t + k * gap, length - k * gap, fade=0.3)

    strum(0.0, 3.0)
    riff = ["E2", "E2", "A2", "E2", "D3", "E2", "A2", "G3"]
    eighth = 0.25  # 120 BPM
    for rep in range(2):
        for k, note in enumerate(riff):
            place(note, 3.2 + (rep * len(riff) + k) * eighth, eighth * 0.92, fade=0.02)  # palm-muted
    strum(7.4, 5.0)
    return total


def main():
    args = sys.argv[1:]
    if len(args) == 2 and args[0] == "--freepats":
        name = "freepats_di"
        WORK.mkdir(parents=True, exist_ok=True)
        source = WORK / "freepats_fragment.wav"
        sf.write(source, freepats_fragment(args[1]), 48000, subtype="FLOAT")
    elif args and args[0] == "--synthetic":
        name = "synthetic"
        WORK.mkdir(parents=True, exist_ok=True)
        source = WORK / "synthetic_riff.wav"
        sf.write(source, synthetic_riff(), 48000, subtype="FLOAT")
    elif len(args) == 2:
        source, name = Path(args[0]).resolve(), args[1]
    else:
        print(__doc__)
        return 2

    render_dir = WORK / name
    subprocess.run([str(RENDERER), str(source), str(render_dir)], check=True)

    out_dir = HERE / name
    out_dir.mkdir(parents=True, exist_ok=True)
    rows = []
    for key, desc in PRESETS.items():
        x, fs = sf.read(render_dir / f"{key}.wav", dtype="float64")
        peak = float(np.max(np.abs(x)))
        rms = float(np.sqrt(np.mean(x ** 2)))
        gain_db = TARGET_RMS_DBFS - 20 * np.log10(rms)
        y = x * 10 ** (gain_db / 20)
        if np.max(np.abs(y)) > 0.99:  # keep headroom: lower the gain rather than clip
            gain_db += 20 * np.log10(0.99 / np.max(np.abs(y)))
            y = x * 10 ** (gain_db / 20)
        sf.write(out_dir / f"{key}.flac", y, fs, subtype="PCM_16")
        rows.append({"file": f"{key}.flac", "settings": desc, "raw_peak_dbfs": round(20 * np.log10(peak), 2),
                     "raw_rms_dbfs": round(20 * np.log10(rms), 2), "gain_applied_db": round(gain_db, 2)})
        print(f"{key:10s} raw peak {20 * np.log10(peak):6.1f} dBFS, raw RMS {20 * np.log10(rms):6.1f} dBFS, "
              f"gain {gain_db:+6.1f} dB")

    with open(out_dir / "levels.csv", "w", newline="") as fh:
        w = csv.DictWriter(fh, fieldnames=list(rows[0].keys()))
        w.writeheader()
        w.writerows(rows)
    plot_waveforms(render_dir, out_dir)
    return 0


def plot_waveforms(render_dir, out_dir):
    """Raw (not normalised) waveforms of a 25 ms excerpt: dry input vs two presets."""
    sys.path.insert(0, str(HERE.parent))
    import plot_style
    import matplotlib.pyplot as plt

    plot_style.apply()
    fig, ax = plt.subplots(figsize=(8, 3.6))
    for i, key in enumerate(["dry", "ge_dist10", "si_dist6"]):
        x, fs = sf.read(render_dir / f"{key}.wav", dtype="float64")
        a = int((4.0 if "freepats" in str(render_dir) else 0.75) * fs)
        seg = x[a:a + int(0.025 * fs)]
        t = np.arange(seg.size) / fs * 1e3
        ax.plot(t, seg, color=plot_style.SERIES[i], linewidth=1.3, label=PRESETS[key])
    ax.set_xlabel("Time [ms]")
    ax.set_ylabel("Voltage [V] (0 dBFS = 1 V)")
    ax.set_title("Raw output levels, 25 ms excerpt")
    ax.legend(loc="lower right", fontsize=8)
    fig.tight_layout()
    fig.savefig(out_dir / "waveforms.png")
    plt.close(fig)


if __name__ == "__main__":
    sys.exit(main())
