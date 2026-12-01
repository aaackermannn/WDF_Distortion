# Reference model: reproduction and the periodic error spikes

Copyright (C) 2026 aaackermannn — SPDX-License-Identifier: GPL-3.0-or-later

All numbers below come from `compare.py` and `spikes.py` in this folder. They are saved in `results/compare.json` and `results/spikes.json`. To reproduce:

```
analysis/.venv/Scripts/python analysis/reference_model/compare.py
analysis/.venv/Scripts/python analysis/reference_model/spikes.py
```

## 1. Reproduction of the published result

`wdf_reference.py` is a one-to-one Python port of `reference/Code/finalCode.m`. It uses the same parameters, the same scattering matrices and the same scan order. `lambert_w.py` is a port of `Lambert_W_Fritsch.m`.

| Quantity | Value |
|---|---|
| MSE vs Simscape (this port) | **2.094051e-07 V²** |
| MSE published in the reference README | 2.0941e-07 V² |
| Relative difference | 0.002 % |
| Time grid: max \|t − t_gt\| | 0 s (96 001 samples, both at 1/96 kHz) |
| Max \|error\| | 14.605 mV |
| Lambert W port vs `scipy.special.lambertw` | max relative error 1.8e-15, for x ∈ [1.4e-4, 110] |

![Output comparison](figures/comparison.png)
![Error, first 5 periods](figures/error.png)

## 2. The spikes in short

- **The period is exactly 12.5 ms = 1200 samples, not "about 12.57 ms".** One period of the input is 96000 / 440 = 218.18 = 2400/11 samples. A sampling instant lands exactly on a zero of the input sine once every 11 half-periods, that is every 1200 samples = 5.5 periods = 12.5 ms.
- **Every spike is the first sample after such an exact zero.** The 1 s run has 80 exact zeros after the start. The last one is the final sample (n = 96000), so 79 spikes are visible, and each of those zeros produces one. The start at n = 0 produces a smaller one of 3.6 mV. All 239 samples with \|error\| > 1 mV lie within 8 samples after an exact zero. If the zero crossing falls between two samples, at any of the other 10 possible offsets, the error stays below 0.09 mV.
- **The spike is in the Simscape output, not in the WDF.** Around the zero the WDF output keeps a constant slope of about 21.5 mV per sample. The Simscape output lags by 14.6 mV on the next sample and then catches up.
- **The windows after exact zeros are 0.67 % of the samples but carry 93.9 % of the MSE.** Outside them, MSE = 1.29e-08 V² and max \|error\| = 0.33 mV.

![Spike zoom](figures/spike_zoom.png)
![Error vs crossing offset](figures/spike_vs_offset.png)

## 3. What the Simscape reference actually is

`spikes.py` reads the solver and diode settings from the XML inside `reference/Code/diode_clipper_SSC.slx`. It only reads the file and never modifies it.

| Setting | Value |
|---|---|
| Solver | `ode1be`: **backward Euler**, fixed step |
| Step | `1/96e3`, the same grid as the WDF |
| Newton iterations per step | **1** |
| Diode | exponential model, IS = 2.52e-9 A, N = 1.752, RS = 0, CJ = 0, Tmeas = 27 °C. These are the WDF values. |
| Source | AC voltage source, 1.5 V, 440 Hz |

So the "ground truth" is itself a discretization at 96 kHz. It uses a first-order integration rule and one Newton iteration per step. The WDF uses the trapezoidal rule, which is second order.

**The decay of a spike identifies the integration rule.** After the disturbance, the error shrinks by a constant factor per sample. With the diodes off and C1 acting as a short at these rates, the output node is C2 in parallel with Rout ‖ (R1 + Rin), so τ = 5.0 µs.

| | Factor per sample |
|---|---|
| Backward Euler prediction, 1 / (1 + Ts/τ) | **0.3243** |
| Trapezoidal prediction, (1 − Ts/2τ) / (1 + Ts/2τ) | −0.0204 (would flip sign every sample) |
| Measured: WDF with backward-Euler capacitors minus gt, mean over 79 spikes | **0.3241, 0.3241, 0.3230** |
| Measured: original trapezoidal WDF minus gt | 0.326, 0.330, 0.347 (the WDF's own baseline difference contaminates it) |

The disturbance therefore lives in the Simscape solution and is damped by Simscape's own backward-Euler dynamics.

## 4. Hypotheses from the plan

| # | Hypothesis | Test | Result | Verdict |
|---|---|---|---|---|
| 1 | The Simscape time grid differs from `t` (variable step, interpolation) | Compare the time vectors; read the solver settings | Identical grids. Fixed-step `ode1be` at exactly 1/96e3, so there is no variable step and no interpolation. | **Rejected** as stated. The *different integration rule* on the same grid does explain the shape of the spikes (section 3). |
| 2 | `sign(a)` at a ≈ 0 on the zero crossing | Wave b1 incident to the diodes at the spike samples; sign changes; continuity of the diode function | \|b1\| = 0.026–0.035 V at the spikes, far from 0. b1 changes sign 880 times, but there are only 80 spikes. The smallest nonzero \|b1\| (0.22 mV) gives an error of 0.014 mV. f(±1e-12) = ±1.0e-12, so the function is continuous. | **Rejected** |
| 3 | Lambert W convergence threshold | Replace the solver with `scipy.special.lambertw`, and with threshold 0 | The Fritsch iteration always stops after 2 iterations. Both replacements change vout by at most 2.2e-16 V. Side note: the source writes the threshold as `10e-12`, which is 1e-11, not 1e-12. | **Rejected** |
| 4 | *(added)* The WDF's own discretization error at 96 kHz | Re-run the WDF at L × 96 kHz with the analytic sine, read it back at the 96 kHz instants, and use L = 16 as the near-continuous reference | WDF at 96 kHz: MSE 3.0e-11 against the reference. The error drops by roughly 19–27× per doubling of L. Simscape gt: MSE 2.09e-07, or 1.30e-08 outside the spike windows. | The WDF at 96 kHz is **~430× closer** to the continuous solution than the Simscape reference outside the spikes, and **~7000×** closer overall. |

![Discretization](figures/discretization.png)

A WDF with backward-Euler capacitors at 96 kHz has MSE 1.68e-08 against the near-continuous reference. That is the same order as the Simscape baseline (1.30e-08). However, it differs from gt by 5.2e-08 outside the spike windows. So Simscape is **not** a bit-exact backward-Euler solution of the same equations. A likely reason is the single Newton iteration per step, but this was not verified.

## 5. Open point: what triggers the disturbance inside Simscape

**Established.** The trigger is a sampling instant that coincides with an exact zero of the source. In double precision, `sin(2π·440·n/96000)` is then about 1e-14 instead of 0. The result is a one-step error in the state, which is then damped by backward-Euler dynamics.

**Not verified, because MATLAB is not available on this machine.** The internal mechanism is still unknown. Candidates are mode or event handling in the Simscape network at that instant, and the single Newton iteration not converging on that step. A check with MATLAB would be:
1. shift the source phase by a tiny amount, e.g. `shift = 1e-6` deg. The spikes should vanish if the coincidence is the trigger;
2. raise the Newton iterations or switch to `ode14x`;
3. re-simulate and recompute the MSE.

## 6. Consequences for this project

- The published MSE of 2.09e-07 mostly measures the reference, not the WDF. The README of `reference/` describes the spikes as "approximately every 0.01257 s"; they are at exactly 12.5 ms and come from the Simscape output.
- Later phases will report the error against gt **both with and without the spike windows**, and will also compare against the Python port, aiming for bit-level agreement in phase 2. Where accuracy against the continuous circuit matters, as with the solvers in phase 6, the oversampled WDF is the better reference.
