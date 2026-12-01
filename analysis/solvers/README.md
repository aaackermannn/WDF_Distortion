# Diode solvers: accuracy vs cost

Copyright (C) 2026 aaackermannn — SPDX-License-Identifier: GPL-3.0-or-later

The root of the WDF is the antiparallel diode pair. Every sample it maps the incident wave *a* to the reflected wave *b*. Phase 6 compares five ways of computing that map (`plugin/src/wdf/DiodeSolvers.*`).

All five solve **the same equation** as `reference/Code/antiparallel_diodes.m`. For a port resistance Z, the voltage v = (a + b)/2 satisfies (|a| − |v|)/Z = Is (e<sup>|v|/ηVt</sup> − 1), with sign(v) = sign(a): only the forward-biased diode conducts. So the comparison is between numerical methods, not between diode models.

| Solver | Method |
|---|---|
| **Lambert W (Fritsch)** | Closed form b = sign(a)(\|a\| + 2Z·Is − 2ηVt·W(x)), W by the Fritsch iteration. Port of the reference code, used as the exact solution. It always stops after 2 iterations on the reference signal (phase 1). |
| **Wright Omega ω3** | W(x) = ω(ln x), and ln x is affine in \|a\|, so no exponential is needed at audio rate. ω3 is the piecewise cubic / x − log x approximation with the fast log2 spline, after S. D'Angelo, L. Gabrielli, L. Turchet, *Fast Approximation of the Lambert W Function for Virtual Analog Modelling*, Proc. DAFx-19, eqs. (11), (13)–(15). |
| **Wright Omega ω4** | ω3 plus one Newton–Raphson step with the fast exp2 spline, eq. (12) and (16) of the same paper. |
| **Newton–Raphson** | Solves g(v) = (\|a\| − v)/Z − Is(e<sup>v/ηVt</sup> − 1) = 0 directly. Starts from the upper bound v₀ = ηVt·ln(1 + \|a\|/(Z·Is)). g is decreasing and concave, so the iterates converge monotonically from the right and e<sup>v/ηVt</sup> never overflows. At most 8 iterations, tolerance 1e-12 V. |
| **Table** | b(a) for a ∈ [0, 8 V] on 4096 uniform intervals (2 mV), filled by the exact solver in `prepare()`. Linear interpolation, odd symmetry, and the exact solver outside the range. |

## Method

`plugin/tests/bench_solvers.cpp` (CTest `wdf_solvers_render`, timing with `--time`) and `solvers.py` (CTest `wdf_solvers_accuracy`). The measurements are:

- **Against Simscape.** The clipping stage alone with the reference signal of `finalCode.m` (96 kHz, 440 Hz, 1.5 V, 1 s, Si 1N914), compared with `ssc_output.mat`. The MSE is reported over all samples and without the 8-sample windows after exact zeros of the input, where the Simscape output has its spikes (see [`../reference_model/FINDINGS.md`](../reference_model/FINDINGS.md)).
- **Against the exact solver:**
  - the static error of b(a) on a ∈ [−20, 20] V in 0.1 mV steps, for Si and Ge at 96 and 384 kHz;
  - the output error for the reference signal;
  - the output error for a strongly driven Ge clipper (4.5 V, 1 kHz, 192 kHz, the op-amp's rail limit).
- **Speed** (Release, MSVC 2026, x64, best of 30 passes, one machine; the runs differ by about ±5 %):
  - ns per `reflect()` call on the incident-wave sequence of the reference run;
  - ns per sample of the clipping stage;
  - ns per sample of the **full pedal at 4× (192 kHz)**: Ge, Distortion 10, guitar-level input. This is the cost that matters in the plugin.

## Results

| Solver | MSE vs Simscape | MSE vs Simscape, spikes removed | max \|b − b<sub>exact</sub>\| [V] | max \|v<sub>out</sub> − exact\|, ref. [V] | max \|v<sub>out</sub> − exact\|, Ge drive [V] | ns / reflect | ns / clipper sample | ns / pedal sample @4× |
|---|---|---|---|---|---|---|---|---|
| Lambert W (Fritsch) | 2.0941e-07 | 1.2916e-08 | 0 (reference) | 0 | 0 | 76.3 | 102.1 | 100.5 |
| Wright Omega ω3 | 3.1696e-05 | 3.1713e-05 | 2.4e-02 | 1.1e-02 | 1.3e-02 | 3.9 | 16.2 | 27.1 |
| Wright Omega ω4 | 5.4705e-07 | 3.5244e-07 | 4.1e-03 | 1.4e-03 | 2.2e-03 | 8.7 | 28.6 | 36.7 |
| Newton–Raphson | 2.0941e-07 | 1.2916e-08 | 1.8e-14 | 2.8e-16 | 3.1e-16 | 104.0 | 138.9 | 137.5 |
| **Table (4096, linear)** | **2.0955e-07** | **1.3060e-08** | **3.3e-06** | **2.6e-06** | **2.9e-06** | **2.2** | **14.7** | **23.1** |

Newton–Raphson needs 5.4 iterations on average (at most 7) on the reference signal.

![Cost vs accuracy](figures/cost_vs_accuracy.png)

**What the numbers say**
- **Newton–Raphson is as exact as Lambert W but slower.** Every iteration needs an `exp`, and it needs about 5 of them. The Fritsch iteration starts from a very good rational guess and stops after 2 iterations, with two `log` calls each.
- **The Wright Omega approximations are fast but visibly less accurate.** ω4 raises the MSE against Simscape 2.6×, and 27× once the Simscape spikes are removed. The error comes from the approximation of ω itself, not from the fast log / exp splines. With exact `log` and `exp`, ω4 still deviates by up to 0.045 from ω near x ≈ 7 (checked in Python), and that maps to the 4e-3 V seen in b (× 2ηVt). A second Newton step would be the obvious improvement; it was not tried.
- **The table is both the fastest and, after the exact methods, the most accurate.** Its 3e-6 V error is about −103 dB relative to the ±0.45 V output. That is far below the Simscape mismatch (MSE +0.07 %) and below the aliasing that remains even at 8× (−74 dBc, phase 5).

## Conclusion: default = table

The pedal uses the **table solver by default** (CMake option `WDF_DIODE_SOLVER=table`; the other values are `lambert_fritsch`, `omega3`, `omega4`, `newton`). It makes the full pedal at 4× **4.3× cheaper** than the reference solver: 23 instead of 100 ns per oversampled sample. Its error is invisible in every measurement made here.

With it, the plugin costs (stereo, 48 kHz, % of one core; same render as in phase 5):

| Oversampling | 1× | 2× | 4× | 8× |
|---|---|---|---|---|
| Lambert W (phase 5) | 1.07 | 2.71 | 5.36 | 10.44 |
| **Table (phase 6 default)** | **0.32** | **1.19** | **2.29** | **4.21** |

The aliasing levels of phase 5 are unchanged to 0.01 dB. From 2× up, the oversampling filters now cost more than the pedal itself.

**Costs of the table:**
- 4097 exact evaluations whenever the solver is prepared: at `prepareToPlay`, at an oversampling change, and on a diode switch, where it runs on the audio thread. That is about 0.3 ms per clipper instance.
- 32 KB of storage per instance.
- Linear interpolation leaves slope discontinuities every 2 mV. Their effect is bounded by the 3e-6 V error above.

The Lambert W solver stays the reference for validation. It is still the default of `wdf::DiodeClipperWDF` itself, so the bit-exact comparison with the Python port (phase 2) is unchanged. Only the pedal (`pedal::DistortionPlus`) switches to the table.

## Reproduce

```
cmake --build plugin/build --config Release
plugin/build/tests/Release/wdf_bench_solvers plugin/build/tests/solvers --time
analysis/.venv/Scripts/python analysis/solvers/solvers.py plugin/build/tests/solvers --plot
```
