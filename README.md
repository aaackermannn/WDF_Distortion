# WDF Distortion+ — a wave digital filter model of the MXR Distortion+, from MATLAB study to real-time plugin

A Wave Digital Filter (WDF) model of the MXR Distortion+ guitar pedal. It started as an offline MATLAB study of the clipping stage and was extended into a validated real-time VST3 / Standalone plugin (C++, JUCE 8). Every claim below is backed by a measurement or test in this repository.

![Plugin editor](docs/images/editor.png)

## Based on

This repository is a fork of **[AngeloAntona/WDF_Distortion](https://github.com/AngeloAntona/WDF_Distortion)** by **Angelo Antona**. That project is a homework for the *Sound Analysis, Synthesis and Processing* course at Politecnico di Milano. It models the **clipping stage** of the pedal in MATLAB and validates it against a Simscape simulation.

The original work is kept **unchanged** in [`reference/`](reference). Its README, with the WDF scheme, adaptation conditions and results, is [`reference/README.md`](reference/README.md), and the report is [`reference/HOMEWORK_SASP2.pdf`](reference/HOMEWORK_SASP2.pdf). Everything outside `reference/` is new work by aaackermannn; see [NOTICE.md](NOTICE.md).

## What this fork adds

| | Result | Details |
|---|---|---|
| 1 | Python port of the MATLAB model **reproduces the published MSE**: 2.094051e-07 vs 2.0941e-07. The periodic error spikes are **explained**: they come from the Simscape reference, not from the WDF. | [`analysis/reference_model/`](analysis/reference_model/FINDINGS.md) |
| 2 | C++ WDF core, **bit-identical to the reference** on all 96001 samples | [`plugin/`](plugin/README.md) |
| 3 | JUCE plugin, checked by ear in FL Studio | [`plugin/`](plugin/README.md) |
| 4 | **Full pedal**: input network, 741 gain stage with *Distortion*, *Output* pot, Si / Ge diode switch. Values taken from a cited schematic analysis; frequency response matches the analytic transfer function. | [`analysis/pedal/`](analysis/pedal/README.md) |
| 5 | **Oversampling** 1×–8×: aliasing measured per factor together with its CPU cost | [`analysis/aliasing/`](analysis/aliasing/README.md) |
| 6 | **Five diode solvers** compared for accuracy and speed; a lookup table makes the pedal 4.3× cheaper at no measurable error | [`analysis/solvers/`](analysis/solvers/README.md) |
| 7 | Custom editor with level meters | [`plugin/`](plugin/README.md) |
| 8 | Listening examples, this README | [`analysis/audio_examples/`](analysis/audio_examples) |

## Results

### 1. The reference model, and where its error really comes from

The Python port (`analysis/reference_model/wdf_reference.py`) uses the same parameters, matrices and scan order as `finalCode.m`. It gives **MSE = 2.094051e-07** against the Simscape ground truth; the published value is 2.0941e-07.

The original README reports error spikes "approximately every 0.01257 s". Analysis shows the following:
- **The period is exactly 12.5 ms (1200 samples).** One input period is 2400/11 samples, so a sample falls exactly on a zero of the input sine every 5.5 periods.
- **Every spike is the first sample after such an exact zero,** in all 79 cases. All 239 samples with |error| > 1 mV lie in these windows.
- **The spike is in the Simscape output.** The model file (`.slx`) shows that Simscape uses backward Euler (`ode1be`) with one Newton iteration per step. The spike decays by ×0.324 per sample, which is exactly the backward-Euler response 1/(1 + Ts/τ) of the output node.
- **These windows are 0.67 % of the samples but carry 94 % of the MSE.** Measured against a 16× oversampled WDF as a near-continuous reference, the 96 kHz WDF is about **430× closer to the continuous solution** than the Simscape reference outside the spikes.

The hypotheses from the plan (`sign(a)` near zero, the Lambert W convergence threshold) were tested and rejected. Full write-up: [`FINDINGS.md`](analysis/reference_model/FINDINGS.md).

<p float="left">
<img src="analysis/reference_model/figures/spike_zoom.png" width="49%">
<img src="analysis/reference_model/figures/discretization.png" width="49%">
</p>

### 2. Real-time C++ port

`plugin/src/wdf/DiodeClipperWDF` keeps the explicit topology of `finalCode.m` and computes in `double` without allocation. A CTest test renders the reference signal and compares it with the Python port. **All 96001 samples are bit-identical**, and the MSE against Simscape is the same.

`exp()` in the closed-form diode solution overflows for incident waves above ~31.7 V. The solver therefore switches to a log-domain Lambert W, which is tested up to 1e5 V.

### 3–4. The full pedal

The component values come from ElectroSmash's analysis of the pedal (see References); the clipping stage there is the circuit of `reference/`. The input network and the non-inverting 741 stage are modelled as their analytic transfer function H(s) and discretized with the bilinear transform. The C++ stage, measured from its impulse response, matches the bilinear transform of H(s) to **1.2e-9** relative error. It matches H(s) itself to **≤ 0.031 dB below 5 kHz** at every sample rate. The choice of a transfer function over a WDF with a nullor, the pot tapers and two arithmetic slips in the source are discussed in [`analysis/pedal/README.md`](analysis/pedal/README.md).

The germanium diode (1N34A) uses Is = 3.2 µA and n = 1.69, measured by B. H. Tongue at 350 µA, close to the pedal's diode current. These values come from one unit; germanium diodes vary a lot.

<img src="analysis/pedal/figures/opamp_response.png" width="70%">

### 5. Aliasing vs oversampling

A 3109 Hz tone at Distortion 10 was rendered through the whole plugin at 48 kHz. Every alias falls on its own FFT bin.

| Oversampling | Latency | Aliasing (Si) | Aliasing below f0 | CPU, stereo, % of one core |
|---|---|---|---|---|
| 1× | 0 | −17.2 dBc | −27.5 dBc | 0.32 |
| 2× | 49 | −34.6 dBc | −46.4 dBc | 1.19 |
| 4× (default) | 61 | −47.7 dBc | −57.3 dBc | 2.29 |
| 8× | 65 | −73.6 dBc | −82.8 dBc | 4.21 |

CPU is measured with the table solver of phase 6, on one machine (Release, MSVC). At 8× the strongest residue is the 117th harmonic folded around 384 kHz, i.e. true aliasing of the nonlinearity rather than leakage of the decimation filter. The README also explains why antiderivative antialiasing is harder to apply at the root of a WDF ([`analysis/aliasing/`](analysis/aliasing/README.md)).

<img src="analysis/aliasing/figures/aliasing_vs_factor.png" width="60%">

### 6. Diode solvers

| Solver | MSE vs Simscape | max \|error\| vs exact (Ge, 4.5 V) | Pedal at 4×, ns / sample |
|---|---|---|---|
| Lambert W, Fritsch (reference) | 2.0941e-07 | 0 | 100 |
| Newton–Raphson | 2.0941e-07 | 3e-16 | 137 |
| **Lookup table, 4096 points (default)** | **2.0955e-07** | **2.9e-06 V** | **23** |
| Wright Omega ω4 (D'Angelo et al.) | 5.47e-07 | 2.2e-03 V | 37 |
| Wright Omega ω3 | 3.17e-05 | 1.3e-02 V | 27 |

<img src="analysis/solvers/figures/cost_vs_accuracy.png" width="60%">

### Listening examples

The examples are in [`analysis/audio_examples/`](analysis/audio_examples). Each set has the dry signal and four presets (Ge at Distortion 3 / 6 / 10, Si at 6, all at 4×). They are loudness-matched to −20 dBFS RMS so that the settings can be compared by ear; the raw levels are listed in each `levels.csv`.

There are two sets:
- [`freepats_di/`](analysis/audio_examples/freepats_di) — **a real guitar DI signal**: a fragment assembled from single-note direct recordings of a Fender guitar (FreePats, CC0), scaled to 200 mVpp per note;
- [`synthetic/`](analysis/audio_examples/synthetic) — a generated Karplus–Strong riff, **not a real guitar**.

<img src="analysis/audio_examples/freepats_di/waveforms.png" width="60%">

## Building and testing

Requirements: Windows, Visual Studio 2026 (MSVC), CMake ≥ 3.22, Python 3.14 for the analysis. Keep the clone at a short path; long paths break MSBuild and pip on a default Windows install.

```
git clone --recurse-submodules https://github.com/aaackermannn/WDF_Distortion
cd WDF_Distortion
python -m venv analysis/.venv
analysis/.venv/Scripts/python -m pip install -r analysis/requirements.txt
cmake -S plugin -B plugin/build
cmake --build plugin/build --config Release
ctest --test-dir plugin/build -C Release --output-on-failure
```

- The plugin builds as VST3 and Standalone into `plugin/build/WDFDistortionPlus_artefacts/Release/`.
- `ctest` runs 11 tests: unit tests of the WDF core, the solvers and the pedal; the bit-exact comparison with the Python port; the frequency response against H(s); the aliasing study; the solver study; the headless processor tests (no clicks, latency, state); and an editor smoke test.
- The diode solver is chosen with `-DWDF_DIODE_SOLVER=table|lambert_fritsch|omega4|omega3|newton`.

Every analysis has its own README with the commands to regenerate its figures.

## Repository layout

| Folder | Author | Contents |
|---|---|---|
| [`reference/`](reference) | Angelo Antona (original, unmodified) | MATLAB WDF model, Simscape ground truth, report |
| [`plugin/`](plugin) | aaackermannn | C++ WDF core (`src/wdf`), full pedal (`src/pedal`), JUCE plugin, tests |
| [`analysis/`](analysis) | aaackermannn | Python reference model, validation, frequency response, aliasing, solvers, audio examples |
| [`docs/`](docs) | aaackermannn | implementation plan, editor screenshot |

## Limitations

- **The 741 is ideal apart from a soft limit at the ±4.5 V rails.** Its real output swing, gain-bandwidth and slew rate are not modelled.
- **The Ge diode parameters come from one measured 1N34A.** The original pedal used 1N270 diodes.
- **The pot tapers are assumed** (audio taper); the source does not give them.
- **The frequency response, aliasing and CPU figures come from one machine,** with one test tone for aliasing.
- **The Simscape reference is itself a discretization** (backward Euler, 96 kHz). It is not the analog circuit, so MSE values against it measure agreement with that simulation.

## References

1. A. Antona, *WDF modeling of the MXR Distortion+ clipping stage*, SASP homework, Politecnico di Milano. [`reference/`](reference)
2. A. Fettweis, "Wave digital filters: Theory and practice," *Proc. IEEE*, vol. 74, no. 2, pp. 270–327, 1986.
3. K. J. Werner, V. Nangia, A. Bernardini, J. O. Smith, A. Sarti, "An improved and generalized diode clipper model for wave digital filters," *AES Convention 139*, New York, 2015.
4. A. Bernardini, K. J. Werner, A. Sarti, J. O. Smith, "Modeling nonlinear wave digital elements using the Lambert function," *IEEE Trans. Circuits and Systems I*, vol. 63, no. 8, pp. 1231–1242, 2016.
5. K. J. Werner, W. R. Dunkel, M. Rest, M. J. Olsen, J. O. Smith, "Wave digital filter modeling of circuits with operational amplifiers," *Proc. EUSIPCO*, Budapest, 2016.
6. S. D'Angelo, L. Gabrielli, L. Turchet, "Fast approximation of the Lambert W function for virtual analog modelling," *Proc. DAFx-19*, Birmingham, 2019.
7. D. Albertini, A. Bernardini, A. Sarti, "Antiderivative antialiasing in nonlinear wave digital filters," *Proc. DAFx-20*, Vienna, 2020; and "Antiderivative antialiasing techniques in nonlinear wave digital structures," *J. Audio Eng. Soc.*, vol. 69, no. 7/8, pp. 448–464, 2021.
8. D. Veberič, "Lambert W function for applications in physics," *Computer Physics Communications*, vol. 183, no. 12, pp. 2622–2628, 2012 (arXiv:1209.0735).
9. F. N. Fritsch, R. E. Shafer, W. P. Crowley, "Algorithm 443: Solution of the transcendental equation w·e^w = x," *Comm. ACM*, vol. 16, pp. 123–124, 1973.
10. D. T. Yeh, J. S. Abel, J. O. Smith, "Simulation of the diode limiter in guitar distortion circuits by numerical solution of ordinary differential equations," *Proc. DAFx-07*, Bordeaux, 2007.
11. ElectroSmash, "MXR Distortion + Analysis," <https://www.electrosmash.com/mxr-distortion-plus-analysis> (read from the Internet Archive snapshot of 2024-01-18).
12. B. H. Tongue, "A Procedure for Measuring the Saturation Current and Ideality Factor of a Diode, along with Measurements on various diodes," Article #16, and "Measurement of the Sensitivity of a Crystal Radio Set …," Article #27. <https://njarc.org/archived_sites/bentongue.com/www.bentongue.com/xtalset/xtalset.html>
13. Microsemi, *Gold Bonded 1N34A Germanium Diodes*, datasheet.
14. K. Karplus, A. Strong, "Digital synthesis of plucked-string and drum timbres," *Computer Music Journal*, vol. 7, no. 2, 1983.
15. FreePats, *FSBS Electric Guitar Direct* (CC0 1.0), <https://freepats.zenvoid.org/ElectricGuitar/clean-electric-guitar.html>.

## License

**GPL-3.0-or-later**, the same as the original; see [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).

The plugin is built with **JUCE 8**, which is used here under the **AGPLv3**: it is dual-licensed AGPLv3 / commercial, and the AGPLv3 is compatible with the GPL-3.0. JUCE's bundled VST3 SDK is under the MIT license (Steinberg, 2025).

Binaries built from this repository therefore combine GPL-3.0 code with AGPL-3.0 code, and must be distributed with their complete source, which this repository provides.
