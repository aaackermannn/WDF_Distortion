# Notice — authorship and modifications

This repository is a modified version of
[AngeloAntona/WDF_Distortion](https://github.com/AngeloAntona/WDF_Distortion),
distributed under the GNU General Public License v3.0 (see [LICENSE](LICENSE)).

## Original authors

- **Angelo Antona** wrote the MATLAB WDF model of the MXR Distortion+ clipping stage, the Simscape reference, the report and the figures. All of these are in [`reference/`](reference). The work was produced for the *Sound Analysis, Synthesis and Processing* course at Politecnico di Milano.
- **F. Esqueda** wrote `reference/Code/Lambert_W_Fritsch.m`, based on D. Veberic, *Lambert W Function for Applications in Physics* (arXiv:1209.0735). Credit is given in the file header.

## Modifications (GPL-3.0 §5a)

All modifications are by **aaackermannn**.

| Date | Change |
|---|---|
| 2026-12-01 | Moved all original files, unmodified, into `reference/`. Added the `plugin/` and `analysis/` folders, a new top-level `README.md`, this `NOTICE.md` and a `.gitignore`. The original top-level README is preserved as `reference/README.md`. |
| 2026-12-01 | Phase 0 — environment. Added `docs/IMPLEMENTATION_PLAN.md`; the Python analysis environment (`analysis/requirements.txt`); JUCE 8.0.17-security as a git submodule in `plugin/lib/JUCE`; a pass-through VST3/Standalone plugin skeleton (`plugin/CMakeLists.txt`, `plugin/src/PluginProcessor.*`). |
| 2026-12-01 | Phase 1 — Python reference model in `analysis/reference_model/`: ports of `finalCode.m`, `antiparallel_diodes.m` (`wdf_reference.py`) and `Lambert_W_Fritsch.m` (`lambert_w.py`), with an added backward-Euler capacitor option; an HDF5 loader for `ssc_output.mat`; comparison and error-spike analysis scripts, figures and `FINDINGS.md`. |
| 2026-12-01 | Phase 2 — C++ WDF core in `plugin/src/wdf/` (static library `wdf_core`, no JUCE): `DiodeClipperWDF` ported from `finalCode.m`, `LambertWFritschSolver` ported from `antiparallel_diodes.m` and `Lambert_W_Fritsch.m`, with a log-domain overflow guard added; CTest suite in `plugin/tests/`. |
| 2026-12-01 | Phase 3 — plugin MVP: `plugin/src/PluginProcessor.*` runs one WDF clipping stage per channel with smoothed Input/Output gains (0 dBFS = 1 V) and state save/restore; headless processor tests in `plugin/tests/plugin_tests.cpp`. Listening check in FL Studio confirmed by aaackermannn. |
| 2026-12-01 | Phase 4 — full pedal: `plugin/src/pedal/` (op-amp input network and gain stage as bilinear-transformed transfer functions, rail limit, Output pot, `DistortionPlus`), `plugin/src/wdf/DiodeModels.h` (Si 1N914 from the reference, Ge 1N34A from B. H. Tongue's measurements), plugin parameters Distortion / Output / Diode, tests, and `analysis/pedal/` (analytic model, frequency-response comparison, sources). Component values from ElectroSmash's *MXR Distortion + Analysis*. |
| 2026-12-01 | Phase 5 — oversampling 1x/2x/4x/8x of the whole pedal (`juce::dsp::Oversampling`, latency reported to the host) in `plugin/src/PluginProcessor.*`; offline render and CPU timing program `plugin/tests/render_aliasing.cpp`; aliasing analysis, figures and README in `analysis/aliasing/`. |
| 2026-12-01 | Phase 6 — diode solvers in `plugin/src/wdf/DiodeSolvers.*`: Wright Omega ω3 / ω4 with the fast log / exp splines (formulas and constants from D'Angelo, Gabrielli, Turchet, DAFx-19, CC BY 3.0), Newton–Raphson, lookup table; build-time solver choice (`WDF_DIODE_SOLVER`, default table); benchmark `plugin/tests/bench_solvers.cpp`; comparison in `analysis/solvers/`. |
| 2026-12-01 | Phase 7 — custom editor `plugin/src/PluginEditor.*` (LookAndFeel, knobs, segmented switches, peak meters fed by the processor), offscreen snapshot / smoke test `plugin/tests/render_editor.cpp`, screenshot `docs/images/editor.png`. |
| 2026-12-01 | Phase 8 — documentation: new top-level `README.md` (results, build instructions, limitations, references, licenses); listening-example pipeline `plugin/tests/render_audio.cpp` and `analysis/audio_examples/make_examples.py`, with a generated (Karplus–Strong) example set; this third-party section. |
| 2026-12-01 | Phase 8 — listening examples from a real guitar DI signal (`analysis/audio_examples/freepats_di/`), assembled from FreePats CC0 single-note recordings. |

Files added later in `plugin/` and `analysis/` are original work by aaackermannn unless their header says otherwise. Any file ported from `reference/` names its source in its header.

## Third-party components and sources

| Component | Where | License / terms |
|---|---|---|
| JUCE 8.0.17 | `plugin/lib/JUCE` (git submodule, unmodified) | Dual-licensed AGPLv3 / commercial JUCE 8 licence. This project uses it under the **AGPLv3**, which is compatible with the GPL-3.0 (GPL-3.0 §13). Binaries of the plugin therefore combine GPL-3.0 and AGPL-3.0 code. |
| VST3 SDK (bundled with JUCE) | `plugin/lib/JUCE/modules/juce_audio_processors_headless/format_types/VST3_SDK` | MIT (Steinberg Media Technologies GmbH, 2025) |
| Other JUCE dependencies | see `plugin/lib/JUCE/LICENSE.md` | various permissive licenses (Apache 2.0, BSD, MIT, zlib, ISC) |
| Python packages (numpy, scipy, h5py, matplotlib, soundfile) | installed into `analysis/.venv` from `analysis/requirements.txt`, not redistributed | their own licenses |
| Wright Omega and fast log / exp approximations | `plugin/src/wdf/DiodeSolvers.cpp` (re-implemented from the paper's equations) | S. D'Angelo, L. Gabrielli, L. Turchet, DAFx-19, CC BY 3.0 |
| Pedal component values | `plugin/src/pedal/PedalCircuit.h`, `analysis/pedal/circuit.py` | from ElectroSmash, *MXR Distortion + Analysis* (the page states its material may be copied, shared and remixed) |
| Guitar DI notes used for `analysis/audio_examples/freepats_di/` | downloaded at build time into `plugin/build/` (not in the repository); only the processed examples are committed | *FSBS Electric Guitar Direct* by FreePats, CC0 1.0 (github.com/freepats/electric-guitar-FSBS-direct, commit 4c1d546) |
| 1N34A diode parameters | `plugin/src/wdf/DiodeModels.h` | measured values published by B. H. Tongue (Article #16), cited |

"MXR" and "Distortion+" are names of the original product, used here only to identify the circuit that is modelled. This project is not affiliated with their owners.
