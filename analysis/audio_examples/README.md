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

- [`synthetic/`](synthetic) — a **generated** Karplus–Strong power-chord riff (E5 G5 A5 C5 D5 E5), 0.2 V peak at 48 kHz. It needs no third-party audio and is fully reproducible, but it is **not a real guitar**: there are no pickups and no playing dynamics. [`synthetic/waveforms.png`](synthetic/waveforms.png) shows the raw output levels of an excerpt.

## Reproduce / add a guitar DI

```
cmake --build plugin/build --config Release --target wdf_render_audio
analysis/.venv/Scripts/python analysis/audio_examples/make_examples.py --synthetic
analysis/.venv/Scripts/python analysis/audio_examples/make_examples.py <guitar_di.wav> <set-name>
```

A DI recording should be a clean, unprocessed guitar track at a realistic level, peaking around −20 … −10 dBFS, i.e. 0.1–0.3 V under the 0 dBFS = 1 V convention.
