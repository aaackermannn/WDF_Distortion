# analysis/ — experiments, measurements, plots

Offline experiments that validate and compare the models. Each experiment gets its own folder with its script, figures and a short write-up of the results.

**Status:** environment ready; experiments not started.

## Environment

Python 3.14. Package versions are pinned in [`requirements.txt`](requirements.txt).

```
python -m venv analysis/.venv
analysis/.venv/Scripts/python -m pip install -r analysis/requirements.txt
```

`h5py` is needed because `reference/Code/ssc_output.mat` is saved as MATLAB v7.3 (HDF5), which `scipy.io.loadmat` cannot read.

- [x] **Environment** — venv with numpy, scipy, h5py, matplotlib, soundfile

## Planned experiments

- [ ] **Reference check** — re-run `../reference/Code/finalCode.m` and reproduce the published MSE against the Simscape ground truth
- [ ] **Error spikes** — explain the periodic error spikes (~every 12.57 ms) noted in the reference README
- [ ] **Nonlinear solvers** — Lambert W vs. Newton–Raphson vs. table lookup: accuracy against Simscape and CPU cost
- [ ] **Aliasing** — spectra of a high-frequency sine at 1x / 2x / 4x / 8x oversampling, aliasing level in dB
- [ ] **Plugin vs. reference** — the C++ plugin's offline render compared with the MATLAB output
- [ ] **Listening examples** — dry / processed guitar clips at several Distortion settings
