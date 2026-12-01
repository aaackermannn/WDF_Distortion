# plugin/ — real-time VST3 plugin (C++ / JUCE)

Real-time C++ port of the WDF model in [`../reference/Code`](../reference/Code), packaged as a VST3 / Standalone plugin with JUCE.

**Status:** phase 2 done — the C++ WDF core (`src/wdf/`) is bit-identical to the Python port of the MATLAB reference; the plugin itself is still a pass-through.

## Building

Requirements: CMake ≥ 3.22, Visual Studio 2026 (MSVC). JUCE is pinned to tag `8.0.17-security`.

```
git submodule update --init --recursive
cmake -S plugin -B plugin/build
cmake --build plugin/build --config Release
```

Output: `plugin/build/WDFDistortionPlus_artefacts/Release/VST3/` and `.../Standalone/`.

On Windows, keep the repository at a short path: long paths are not enabled by default, and MSBuild/pip fail with `WinError 206` when a path exceeds 260 characters.

## Tests

```
ctest --test-dir plugin/build -C Release --output-on-failure
```

| Test | Checks |
|---|---|
| `wdf_unit` | Lambert W against scipy values, overflow guard up to \|a\| = 1e5 V, odd symmetry and monotonicity of the diode root, finite clipped output at 44.1–384 kHz and up to 1000 V input, no heap allocation in `processSample()` |
| `wdf_render_reference` | renders the reference signal of `finalCode.m` (96 kHz, 440 Hz, 1.5 V, 1 s) to CSV |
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
- [ ] Output level, input/output trim
- [ ] Oversampling (1x / 2x / 4x / 8x) to reduce aliasing
- [ ] Parameter smoothing, sample-rate independence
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
