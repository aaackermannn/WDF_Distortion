# analysis/ — experiments, measurements, plots

Offline experiments that validate and compare the models. Each experiment gets its own folder with its script, figures and a short write-up of the results.

**Status:** reference model reproduced and error spikes explained (phase 1); op-amp stage checked against its transfer function (phase 4); aliasing vs oversampling measured (phase 5); diode solvers compared (phase 6); listening examples, synthetic and from a real guitar DI (phase 8).

## Environment

Python 3.14. Package versions are pinned in [`requirements.txt`](requirements.txt).

```
python -m venv analysis/.venv
analysis/.venv/Scripts/python -m pip install -r analysis/requirements.txt
```

`h5py` is needed because `reference/Code/ssc_output.mat` is saved as MATLAB v7.3 (HDF5), which `scipy.io.loadmat` cannot read.

- [x] **Environment** — venv with numpy, scipy, h5py, matplotlib, soundfile

## Experiments

- [x] **Reference check** — [`reference_model/`](reference_model): Python port of `finalCode.m` reproduces the published MSE (2.094051e-07 vs 2.0941e-07, 0.002 %)
- [x] **Error spikes** — [`reference_model/FINDINGS.md`](reference_model/FINDINGS.md): the spikes come every 12.5 ms exactly and sit in the Simscape output (backward Euler, 1 Newton iteration), not in the WDF
- [x] **Op-amp stage** — [`pedal/`](pedal): C++ frequency response vs the analytic transfer function for 5 Distortion settings (error ≤ 0.031 dB below 5 kHz); circuit sources and modelling choices
- [x] **Nonlinear solvers** — [`solvers/`](solvers): Lambert W (Fritsch), Wright Omega ω3 / ω4, Newton–Raphson, table: MSE vs Simscape, errors vs the exact solver, ns per sample; the table is the default (2.6e-6 V error, 4.3x cheaper pedal at 4x)
- [x] **Aliasing** — [`aliasing/`](aliasing): 3109 Hz at Distortion 10, 48 kHz: aliasing −17 / −35 / −48 / −74 dBc (Si) at 1x / 2x / 4x / 8x for 1.1 / 2.7 / 5.4 / 10.4 % CPU (stereo); note on ADAA in WDFs
- [ ] **Plugin vs. reference** — the C++ plugin's offline render compared with the MATLAB output. *Done for the C++ WDF core (phase 2): bit-identical to the Python port, see `plugin/tests/compare_render.py`. Still open for the full plugin.*
- [x] **Listening examples (synthetic)** — [`audio_examples/`](audio_examples): render pipeline through the full plugin, loudness-matched FLAC; generated Karplus–Strong riff
- [x] **Listening examples (guitar DI)** — [`audio_examples/freepats_di/`](audio_examples/freepats_di): fragment from FreePats CC0 single-note DI recordings of a Fender guitar
