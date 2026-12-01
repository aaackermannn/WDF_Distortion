# Listening examples

Copyright (C) 2026 aaackermannn — SPDX-License-Identifier: GPL-3.0-or-later

These are dry / processed examples rendered through the **full plugin processor** (`plugin/tests/render_audio.cpp`), with 4× oversampling and the latency compensated. Each set contains:

| File | Settings |
|---|---|
| `dry.flac` | the input, unprocessed |
| `ge_dist3.flac` | Ge 1N34A, Distortion 3, Output 10 |
| `ge_dist6.flac` | Ge 1N34A, Distortion 6, Output 10 |
| `ge_dist10.flac` | Ge 1N34A, Distortion 10, Output 10 |
| `si_dist6.flac` | Si 1N914, Distortion 6, Output 10 |

All files of a set are **loudness-matched to −20 dBFS RMS** (16-bit FLAC), so the presets can be compared by ear. The real pedal is not level-neutral: the Ge settings are much quieter than the Si one. `levels.csv` lists the raw peak and RMS levels of every render and the gain that was applied. Input level convention: 0 dBFS = 1 V at the pedal input.

## Sets

- [`freepats_di/`](freepats_di) — **real guitar DI**: a 12 s fragment (strum of the six open strings, an eighth-note riff on the low strings, final strum) assembled from single-note direct recordings of a Fender electric guitar. Source: *FSBS Electric Guitar Direct* by FreePats (<https://freepats.zenvoid.org/ElectricGuitar/clean-electric-guitar.html>), **CC0 1.0**, files `E2_s1_01`, `A2_s2_01`, `D3_s3_01`, `G3_s4_01`, `B3_s5_01`, `E4_s6_01` from <https://github.com/freepats/electric-guitar-FSBS-direct> at commit `4c1d54601836c3e1a262b0bb0f3dea0c0a881ad3`.
  - FreePats normalises every note to 0 dBFS, so each note was scaled to **0.1 V peak (200 mVpp)**. That is the upper end of the "standard guitar signal (100 - 200mVpp)" quoted in ElectroSmash's analysis of the pedal.
  - The fragment is built from separate notes, not played as one take. Strings therefore do not interact, and the rhythm is exact.
  - [`freepats_di/waveforms.png`](freepats_di/waveforms.png) shows the raw output levels of an excerpt.
- [`synthetic/`](synthetic) — a **generated** Karplus–Strong power-chord riff (E5 G5 A5 C5 D5 E5), 0.2 V peak at 48 kHz. It needs no third-party audio and is fully reproducible, but it is **not a real guitar**: there are no pickups and no playing dynamics. [`synthetic/waveforms.png`](synthetic/waveforms.png) shows the raw output levels of an excerpt.

## Reproduce / add a guitar DI

```
cmake --build plugin/build --config Release --target wdf_render_audio
analysis/.venv/Scripts/python analysis/audio_examples/make_examples.py --synthetic
analysis/.venv/Scripts/python analysis/audio_examples/make_examples.py --freepats <dir with the six FreePats notes>
analysis/.venv/Scripts/python analysis/audio_examples/make_examples.py <guitar_di.wav> <set-name>
```

A DI recording should be a clean, unprocessed guitar track at a realistic level, peaking around −20 … −10 dBFS, i.e. 0.1–0.3 V under the 0 dBFS = 1 V convention.
