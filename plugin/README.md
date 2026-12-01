# plugin/ — real-time VST3 plugin (C++ / JUCE)

Real-time C++ port of the WDF model in [`../reference/Code`](../reference/Code), packaged as a VST3 / Standalone plugin with JUCE.

**Status:** phases 0–8 done — custom editor; the full pedal (op-amp gain stage with *Distortion*, WDF clipping stage, *Output* pot, Si / Ge diode switch) with 1x / 2x / 4x / 8x oversampling and a choice of diode solvers (default: lookup table). Tested headless; frequency response, aliasing and solvers are measured in `analysis/`.

## Building

Requirements: CMake ≥ 3.22, Visual Studio 2026 (MSVC). JUCE is pinned to tag `8.0.17-security`.

```
git submodule update --init --recursive
cmake -S plugin -B plugin/build
cmake --build plugin/build --config Release
```

Output: `plugin/build/WDFDistortionPlus_artefacts/Release/VST3/` and `.../Standalone/`.

On Windows, keep the repository at a short path: long paths are not enabled by default, and MSBuild/pip fail with `WinError 206` when a path exceeds 260 characters.

## Using the plugin

The plugin models the whole MXR Distortion+ (see [`../analysis/pedal/README.md`](../analysis/pedal/README.md) for the circuit, the sources and the modelling choices):

```
guitar -> input network + 741 gain stage (Distortion) -> rail limit +-4.5 V
       -> WDF clipping stage (C4, R5, C5, diodes) -> Output pot
```

**Level convention: 0 dBFS = 1 V** at the pedal input when *Input* is at 0 dB. A guitar DI track peaking around −20 … −12 dBFS is therefore 0.1–0.25 V, a realistic pickup level.

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Input | −24 … +24 dB | 0 dB | digital level → volts at the pedal input |
| Distortion | 0 … 10 | 5 | Distortion pot (1 MΩ, audio taper): op-amp gain 6.0 … 46.6 dB |
| Output | 0 … 10 | 7 | Output pot (10 kΩ, audio taper): wiper fraction of the clipper output |
| Diode | Si 1N914 / Ge 1N34A | Ge 1N34A | clipping diodes; Si is the reference model, Ge is closer to the original pedal (1N270) |
| Oversampling | 1x / 2x / 4x / 8x | 4x | whole pedal runs at L·fs (JUCE half-band FIR, linear phase); latency 0 / 49 / 61 / 65 samples at 48 kHz, reported to the host |

- One `pedal::DistortionPlus` per channel (mono or stereo, input layout = output layout), prepared at the host sample rate.
- Input is smoothed over 50 ms (`juce::SmoothedValue`, multiplicative). Distortion and Output are ramped over 50 ms inside the pedal core. The Diode switch cross-fades over 20 ms between two clipper instances that start from the same capacitor states.
- The pedal output is a real pedal level: with the op-amp at its ±4.5 V limit the clipper output peaks at about 0.54 V with Si diodes (−5.4 dBFS) and 0.21 V with Ge (−13.5 dBFS), at Output 10. There is no extra makeup gain, so the Ge setting is clearly quieter, as on the real pedal with low-drop diodes.
- No DC blocker: C2 and C4 are in series with the signal path, so DC cannot reach the output.
- Latency: that of the oversampling filters, reported with `setLatencySamples`. Changing the factor re-prepares the pedal (its state resets, as after a sample-rate change). Aliasing and CPU cost per factor: [`../analysis/aliasing/README.md`](../analysis/aliasing/README.md).
- Editor (phase 7, `src/PluginEditor.*`): a custom `LookAndFeel` with three knobs (Input, Distortion, Output), segmented switches for the diodes and the oversampling factor, peak meters for the pedal input (in dBV, i.e. volts after the Input trim) and the output (dBFS), the reported latency and the diode solver the build uses. All controls are bound to the same parameters as the host automation. The design is the project's own and does not reproduce the look of the original pedal.

![Editor](../docs/images/editor.png)

### Loading it in FL Studio

The plugin is not copied into the system VST3 folder. Point FL Studio at the build folder instead:

1. *Options → Manage plugins → Plugin search paths*, add
   `C:\4 KURS\WDF_Distortion\plugin\build\WDFDistortionPlus_artefacts\Release\VST3`
2. Click *Find installed plugins*; **WDF Distortion+** (aaackermannn) appears under effects.
3. Put it in a mixer insert slot.

## Tests

```
ctest --test-dir plugin/build -C Release --output-on-failure
```

| Test | Checks |
|---|---|
| `wdf_unit` | Lambert W against scipy values, overflow guard up to \|a\| = 1e5 V, odd symmetry and monotonicity of the diode root, finite clipped output at 44.1–384 kHz and up to 1000 V input, no heap allocation in `processSample()` |
| `wdf_render_reference` | renders the reference signal of `finalCode.m` (96 kHz, 440 Hz, 1.5 V, 1 s) to CSV |
| `wdf_unit` (pedal part) | audio taper and pot mapping; the op-amp stage blocks DC; the full pedal stays finite and below 1 V for inputs up to 100 V at maximum Distortion, at 44.1 / 48 / 96 kHz, with Ge clipping lower than Si; small-signal gain at minimum Distortion; diode switch completes; no allocation while ramping or switching |
| `wdf_plugin` | the JUCE processor without a host: equals the pedal core bit for bit at default settings; no clicks when Input, Distortion, Output or Diode change at 44.1 / 48 / 96 kHz with block sizes 512 and 37 (largest sample step during the change ≤ 1.1 × steady state, measured 0.92–1.04; hard steps used as negative controls score 6.8 and 14.3); oversampling: reported latency equals the real delay (aligned difference ≤ 8e-4 of the peak), switching factors while playing, 8x with oversized blocks; blocks larger than announced; mono layout; state save / restore; zero latency at 1x |
| `wdf_unit` (solvers) | every solver against the exact one on \|a\| ≤ 20 V for Si and Ge at 44.1 and 192 kHz (bounds: table 1e-5 V, Newton 1e-12 V, ω4 1e-2 V, ω3 5e-2 V), odd symmetry, finite and plausible up to 1e5 V |
| `wdf_solvers_render` | renders the reference signal with every solver and measures static and dynamic errors (`--time` adds the speed benchmark) |
| `wdf_solvers_accuracy` | MSE vs Simscape per solver (`analysis/solvers/solvers.py`): Lambert W reproduces the published MSE, Newton and the table match it within 1 %, ω3 / ω4 stay below regression bounds |
| `pedal_aliasing_render` | renders a 3109 Hz sine at Distortion 10 through the processor at every factor and diode (`--cpu` also times it) |
| `pedal_aliasing_decreases` | aliasing falls with every doubling of the factor and is ≥ 40 dB lower at 8x than at 1x (`analysis/aliasing/aliasing.py`) |
| `pedal_opamp_render` | measures the response of the C++ op-amp stage from its impulse response (44.1 / 48 / 96 kHz, Distortion 0 … 10) |
| `pedal_opamp_matches_analytic` | that response against the analytic H(s) (`analysis/pedal/freq_response.py`): relative error vs the bilinear transform < 1e-6 (measured 1.2e-9), error vs H(s) < 0.2 dB below 5 kHz (measured ≤ 0.031 dB) |
| `wdf_editor_smoke` | creates the editor without a host, runs audio so that the meters move, renders it offscreen to PNG (`wdf_render_editor <file.png>`, which also produced `docs/images/editor.png`), changes parameters while it exists and destroys it |
| `wdf_matches_python_reference` | the render against `analysis/reference_model/wdf_reference.py` (max abs. error < 1e-9 V) and against Simscape (same MSE). Needs the venv in `analysis/.venv`; another interpreter can be set with `-DWDF_PYTHON=...` |

Result on the development machine (MSVC 2026, Release, x64): **96001 / 96001 samples bit-identical** to the Python port, MSE vs Simscape 2.094051e-07, about 99 ns/sample with the Lambert W (Fritsch) solver.

## WDF core

`src/wdf/` has no JUCE dependency and is built as the static library `wdf_core`.

- `DiodeClipperWDF` — the clipping stage with the fixed topology of `finalCode.m` (S2, S1, P2, P1, root = antiparallel diodes); `prepare(fs)`, `reset()`, `processSample(double)`. Waves that end in adapted resistors and are never read back in the MATLAB code (b8, b11, b12) are not computed.
- `DiodeSolver` — strategy interface for the nonlinear root. `LambertWFritschSolver` ports `antiparallel_diodes.m` and `Lambert_W_Fritsch.m`. `exp()` would overflow for incident waves above ~31.7 V, so above an exponent of 700 the solver switches to a log-domain Lambert W. That path is tested up to 1e5 V.
- `DiodeSolvers` — four more solvers of the same diode equation (phase 6): Wright Omega ω3 / ω4 (D'Angelo, Gabrielli, Turchet, DAFx-19), Newton–Raphson, and a 4096-point lookup table with linear interpolation. Comparison and choice: [`../analysis/solvers/README.md`](../analysis/solvers/README.md).
- The pedal's solver is chosen at build time: `cmake -S plugin -B plugin/build -DWDF_DIODE_SOLVER=table` (default) or `lambert_fritsch`, `omega3`, `omega4`, `newton`. `DiodeClipperWDF` on its own keeps the Lambert W solver of the reference.
- Compiled with `/fp:precise` and without fast-math, so the arithmetic matches the reference bit for bit.

## Planned

- [x] CMake + JUCE project skeleton (JUCE as a git submodule in `lib/JUCE`)
- [x] WDF clipping stage ported from `finalCode.m` (adaptors S1, S2, P1, P2, root = antiparallel diodes)
- [x] Diode nonlinearity: Lambert W (as in the reference), with an overflow guard
- [x] Alternative nonlinear solvers: Wright Omega, Newton–Raphson, table (phase 6)
- [x] Op-amp gain stage with the *Distortion* control (phase 4)
- [x] Input trim (0 dBFS = 1 V)
- [x] Output pot of the pedal (phase 4)
- [x] Diode switch Si 1N914 / Ge 1N34A (phase 4)
- [x] Oversampling (1x / 2x / 4x / 8x) to reduce aliasing (phase 5)
- [x] Parameter smoothing, sample-rate independence
- [x] Listening check in FL Studio (phase 3)
- [x] Custom editor: knobs, diode / oversampling switches, level meters (phase 7)
- [x] Unit test: offline render must match the MATLAB reference within a set MSE (CTest, bit-identical to the Python port)

## Layout

```
plugin/
  CMakeLists.txt
  lib/JUCE/            git submodule
  src/
    PluginProcessor.*  audio callback, parameters, oversampling, meters
    PluginEditor.*     GUI: LookAndFeel, knobs, switches, meters
    wdf/               WDF clipping stage, diode solvers, diode models
    pedal/             circuit values, op-amp stage, full pedal (DistortionPlus)
  tests/
```
