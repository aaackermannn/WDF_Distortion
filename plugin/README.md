# plugin/ — real-time VST3 plugin (C++ / JUCE)

Real-time C++ port of the WDF model in [`../reference/Code`](../reference/Code), packaged as a VST3 / Standalone plugin with JUCE.

**Status:** not started.

## Planned

- [ ] CMake + JUCE project skeleton (JUCE as a git submodule in `lib/JUCE`)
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
