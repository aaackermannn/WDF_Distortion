# plugin/ — real-time VST3 plugin (C++ / JUCE)

Real-time C++ port of the WDF model in [`../reference/Code`](../reference/Code), packaged as a VST3 / Standalone plugin with JUCE.

**Status:** phase 0 done — pass-through skeleton builds as VST3 and Standalone.

## Building

Requirements: CMake ≥ 3.22, Visual Studio 2026 (MSVC). JUCE is pinned to tag `8.0.17-security`.

```
git submodule update --init --recursive
cmake -S plugin -B plugin/build
cmake --build plugin/build --config Release
```

Output: `plugin/build/WDFDistortionPlus_artefacts/Release/VST3/` and `.../Standalone/`.

On Windows, keep the repository at a short path: long paths are not enabled by default, and MSBuild/pip fail with `WinError 206` when a path exceeds 260 characters.

## Planned

- [x] CMake + JUCE project skeleton (JUCE as a git submodule in `lib/JUCE`)
- [ ] WDF clipping stage ported from `finalCode.m` (adaptors S1, S2, P1, P2, root = antiparallel diodes)
- [ ] Diode nonlinearity: Lambert W (as in the reference) + alternative solvers
- [ ] Op-amp gain stage with the *Distortion* control
- [ ] Output level, input/output trim
- [ ] Oversampling (1x / 2x / 4x / 8x) to reduce aliasing
- [ ] Parameter smoothing, sample-rate independence
- [ ] Unit test: offline render must match the MATLAB reference within a set MSE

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
