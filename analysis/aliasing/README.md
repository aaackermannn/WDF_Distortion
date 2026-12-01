# Aliasing vs oversampling

Copyright (C) 2026 aaackermannn — SPDX-License-Identifier: GPL-3.0-or-later

The clipping stage and the rail limit are nonlinear. They create harmonics far above Nyquist, and those fold back into the audio band as **aliased, non-harmonic components**. Phase 5 adds oversampling of the whole pedal and measures how much it helps and what it costs.

## Implementation

`juce::dsp::Oversampling<float>` is used with half-band equiripple FIR stages, maximum quality and integer latency. One oversampler per factor (2×, 4×, 8×) is allocated in `prepareToPlay`.

The *Oversampling* parameter switches between them on the audio thread without allocating. A switch re-prepares the pedal at the new rate, which resets its state, as any sample-rate change does, and reports the new latency with `setLatencySamples`.

Signal flow per 256-sample chunk:

```
input gain (base rate) -> upsample xL -> pedal at L*fs (op-amp TF + rail limit + WDF clipper + Output pot) -> downsample
```

The plugin test `wdf_plugin` checks that the reported latency is the real delay. In the linear region, the L× output shifted by the latency matches the 1× output to 1.3e-4 (2×), 5.1e-4 (4×) and 8.0e-4 (8×) of the peak.

## Method

`plugin/tests/render_aliasing.cpp` drives the **full plugin processor** offline:
- 48 kHz, a 3109 Hz sine at 0.1 V (−20 dBFS), Input 0 dB, Distortion 10, Output 10, 1.5 s;
- each factor and both diodes;
- result written as 32-bit float WAV.

`aliasing.py` takes the FFT of the last second (48000 samples). 3109 Hz is a whole number of Hz, so every harmonic and every aliased component is a whole number of Hz too. The window therefore holds an exact number of periods, a rectangular window has no leakage, and each component sits on its own 1 Hz bin.
- *Harmonic* bins are k·3109 Hz below Nyquist. Only odd ones are present, as expected from symmetric clipping.
- Every other bin from 20 Hz up counts as *aliasing*.
- Levels are in dBc, relative to the total harmonic power.

No alias lands within 150 Hz of a harmonic below the 139th harmonic. A Blackman–Harris window gives the same totals to 0.01 dB.

CPU is measured by the same program with `--cpu`:
- stereo, 512-sample blocks, 10 s of audio, best of 3 runs;
- Release build, MSVC 2026, x64, on the development machine;
- includes the oversampling filters and the generation of the test sine.

## Results

| Factor | Latency [samples @ 48 kHz] | Aliasing, Si [dBc] | Aliasing, Ge [dBc] | Below f0, Si [dBc] | Strongest alias, Si [dBc] | CPU, stereo [% of one core], Lambert W solver | ns / sample / channel | CPU with the table solver (phase 6 default) |
|---|---|---|---|---|---|---|---|---|
| 1× | 0 | **−17.2** | −17.7 | −27.5 | −21.5 @ 20019 Hz | **1.07** | 112 | 0.32 |
| 2× | 49 | **−34.6** | −29.8 | −46.4 | −39.0 @ 18275 Hz | **2.71** | 282 | 1.19 |
| 4× | 61 | **−47.7** | −48.9 | −57.3 | −54.0 @ 21005 Hz | **5.36** | 558 | 2.29 |
| 8× | 65 | **−73.6** | −79.6 | −82.8 | −80.9 @ 20247 Hz | **10.44** | 1087 | 4.21 |

*Below f0* is the aliasing power under the 3109 Hz fundamental. It is not masked by any harmonic, so it is the most audible part.

![Spectra, Si](figures/spectra_si.png)
![Aliasing vs factor](figures/aliasing_vs_factor.png)

**Reading the table**
- **Without oversampling, the aliasing is only 17 dB below the harmonics.** At 1× the strongest alias, 20019 Hz, is the 9th harmonic (27981 Hz) folded around 48 kHz.
- **Each doubling buys 12–31 dB and costs about 2× CPU (2.5× for the first doubling).** The CPU grows almost linearly with the factor, because the pedal runs at L·fs.
- **At 8× the residue is real aliasing of the nonlinearity, not a filter leak.** The strongest Si component, 20247 Hz, is the 117th harmonic folded around 384 kHz (8 × 48 kHz): 384000 − 117 × 3109 = 20247. JUCE's decimation filters reject at least 75 dB in the first stage at maximum quality, so they are not the limiting factor here.
- **Si and Ge differ by a few dB per factor, in both directions.** Ge is lower at 4× and 8× and higher at 2×. The reason was not investigated, so these differences should not be over-read.

**Default: 4×.** It brings the aliasing below the fundamental to −57 dBc for about 5 % of one core in stereo with the Lambert W solver, or 2.3 % with the table solver chosen in phase 6 ([`../solvers/README.md`](../solvers/README.md)). With the table solver, 8× costs 4.2 % and is affordable for mixing too. The aliasing levels do not change with the solver (to 0.01 dB).

**Limits of this measurement**
- One tone (3109 Hz) and one drive setting were measured. Lower notes alias much less, since fewer harmonics pass Nyquist with significant energy.
- The levels are in dBc, not perceptually weighted.
- The CPU figures are from one machine and include the test-signal generation. The phase-5 column was measured with the Lambert W solver; the last column was re-measured after phase 6, and `results/aliasing.json` holds that latest run.

## Why antiderivative antialiasing (ADAA) is not used here

ADAA replaces a memoryless nonlinearity y = f(x) by the difference quotient of its antiderivative, (F(x[n]) − F(x[n−1])) / (x[n] − x[n−1]). It suppresses aliasing at 1× without oversampling, at the cost of a half-sample delay and an ill-conditioned division when x[n] ≈ x[n−1].

In this WDF the nonlinearity is the root, b = f(a) in the wave domain. Its input *a* depends on the waves reflected from the capacitors in the previous sample, so the root sits inside a feedback loop through the reactive elements. That causes two problems:

1. **The half-sample delay that ADAA adds is inside that loop.** It changes the dynamics of the circuit (the effective capacitor timing) unless it is compensated.
2. **The antiderivative must be taken of the wave-domain scattering function.** Here that function is written with the Lambert W function. An antiderivative exists in closed form (∫W dx can be written with W itself), but it is a different function per diode model and per port resistance.

D. Albertini, A. Bernardini and A. Sarti address exactly this combination: *Antiderivative Antialiasing in Nonlinear Wave Digital Filters*, Proc. DAFx-20 (Vienna, 2020), and *Antiderivative Antialiasing Techniques in Nonlinear Wave Digital Structures*, J. Audio Eng. Soc. 69(7/8), 2021, pp. 448–464. Their formulation applies arbitrary-order ADAA to WDF models with one nonlinear element, and they give explicit wave-domain exponential diode models for first- and second-order ADAA.

Implementing it is left for later. This project uses oversampling, which works unchanged for any diode solver and is easy to verify.

## Reproduce

```
cmake --build plugin/build --config Release
ctest --test-dir plugin/build -C Release -R pedal_aliasing
plugin/build/tests/Release/pedal_aliasing_render plugin/build/tests/aliasing --cpu
analysis/.venv/Scripts/python analysis/aliasing/aliasing.py plugin/build/tests/aliasing --plot
```

The CTest check `pedal_aliasing_decreases` requires the aliasing to fall with every doubling of the factor and to be at least 40 dB lower at 8× than at 1×.
