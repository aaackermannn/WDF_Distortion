# plugin/ — real-time VST3 plugin (C++ / JUCE)

Real-time C++ port of the WDF model in [`../reference/Code`](../reference/Code), packaged as a VST3 / Standalone plugin with JUCE.

**Status:** phase 3 — MVP plugin: the WDF clipping stage with Input and Output controls. Tested headless; the check in FL Studio is pending.

## Building

Requirements: CMake ≥ 3.22, Visual Studio 2026 (MSVC). JUCE is pinned to tag `8.0.17-security`.

```
git submodule update --init --recursive
cmake -S plugin -B plugin/build
cmake --build plugin/build --config Release
```

Output: `plugin/build/WDFDistortionPlus_artefacts/Release/VST3/` and `.../Standalone/`.

On Windows, keep the repository at a short path: long paths are not enabled by default, and MSBuild/pip fail with `WinError 206` when a path exceeds 260 characters.

## Using the plugin (phase 3 MVP)

**Level convention: 0 dBFS = 1 V.** A full-scale digital sample (|x| = 1.0) enters the clipping stage as 1 V when *Input* is at 0 dB. The stage halves the signal (R1 / Rout divider) and the 1N914 diodes limit it to about ±0.5 V. Measured peak compression of a 220 Hz sine at Input = 0 dB (`wdf_reference.py`):

| Input peak | −12 dBFS | −6 dBFS | −3 dBFS | 0 dBFS | +6 dBFS | +12 dBFS |
|---|---|---|---|---|---|---|
| Compression | 0.02 dB | 0.11 dB | 0.49 dB | 1.8 dB | 6.4 dB | 11.6 dB |

So a guitar track peaking around −12 dBFS passes almost clean at 0 dB. Turn *Input* up to drive the diodes. Phase 4 adds the op-amp gain stage of the real pedal in front of the clipper.

| Parameter | Range | Default | What it does |
|---|---|---|---|
| Input | −24 … +36 dB | 0 dB | gain from the digital signal to volts at the clipper input |
| Output | −36 … +12 dB | 0 dB | gain after the clipping stage |

- One `DiodeClipperWDF` per channel (mono or stereo, input layout = output layout). It is prepared at the host sample rate, so it is sample-rate independent.
- Both gains are smoothed over 50 ms (`juce::SmoothedValue`, multiplicative, i.e. linear in dB).
- No DC blocker: C1 is in series with the source and Rout returns the output node to ground, so the stage cannot pass DC, and the antiparallel diodes are symmetric.
- Latency: 0 samples. Editor: JUCE's generic editor for now.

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
| `wdf_plugin` | the JUCE processor without a host: equals the WDF core exactly at 0 dB / 0 dB; no clicks when Input or Output change at 44.1 / 48 / 96 kHz with block sizes 512 and 37 (largest sample step during the 50 ms ramp ≤ 1.1 × steady state; a hard gain step scores 7–15); blocks larger than announced; mono layout; state save / restore; zero latency |
| `wdf_matches_python_reference` | the render against `analysis/reference_model/wdf_reference.py` (max abs. error < 1e-9 V) and against Simscape (same MSE). Needs the venv in `analysis/.venv`; another interpreter can be set with `-DWDF_PYTHON=...` |

Result on the development machine (MSVC 2026, Release, x64): **96001 / 96001 samples bit-identical** to the Python port, MSE vs Simscape 2.094051e-07, about 99 ns/sample with the Lambert W (Fritsch) solver.

## WDF core

`src/wdf/` has no JUCE dependency and is built as the static library `wdf_core`.

- `DiodeClipperWDF` — the clipping stage with the fixed topology of `finalCode.m` (S2, S1, P2, P1, root = antiparallel diodes); `prepare(fs)`, `reset()`, `processSample(double)`. Waves that end in adapted resistors and are never read back in the MATLAB code (b8, b11, b12) are not computed.
- `DiodeSolver` — strategy interface for the nonlinear root. `LambertWFritschSolver` ports `antiparallel_diodes.m` and `Lambert_W_Fritsch.m`. `exp()` would overflow for incident waves above ~31.7 V, so above an exponent of 700 the solver switches to a log-domain Lambert W. That path is tested up to 1e5 V.
- Compiled with `/fp:precise` and without fast-math, so the arithmetic matches the reference bit for bit.

## Planned

- [x] CMake + JUCE project skeleton (JUCE as a git submodule in `lib/JUCE`)
- [x] WDF clipping stage ported from `finalCode.m` (adaptors S1, S2, P1, P2, root = antiparallel diodes)
- [x] Diode nonlinearity: Lambert W (as in the reference), with an overflow guard
- [ ] Alternative nonlinear solvers (phase 6)
- [ ] Op-amp gain stage with the *Distortion* control
- [x] Input / output trim (0 dBFS = 1 V)
- [ ] Output level of the pedal (phase 4)
- [ ] Oversampling (1x / 2x / 4x / 8x) to reduce aliasing
- [x] Parameter smoothing, sample-rate independence
- [ ] Listening check in FL Studio (phase 3, pending)
- [x] Unit test: offline render must match the MATLAB reference within a set MSE (CTest, bit-identical to the Python port)

## Layout (planned)

```
plugin/
  CMakeLists.txt
  lib/JUCE/            git submodule
  src/
    PluginProcessor.*  audio callback, parameters
    PluginEditor.*     GUI
    wdf/               WDF elements, adaptors, diode root
  tests/
```
