# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
"""Load the Simscape ground truth from reference/Code/ssc_output.mat.

The file is MATLAB v7.3, i.e. HDF5, so it is read with h5py
(scipy.io.loadmat does not support v7.3). MATLAB stores arrays
column-major; h5py exposes them transposed. In MATLAB ``gt`` is 2 x N
(row 1 = time, row 2 = Vout); h5py returns it as N x 2.
"""

from pathlib import Path

import h5py
import numpy as np

REPO_ROOT = Path(__file__).resolve().parents[2]
GT_PATH = REPO_ROOT / "reference" / "Code" / "ssc_output.mat"


def load_gt(path=GT_PATH):
    """Return (t, vout) of the Simscape reference as 1-D float64 arrays."""
    with h5py.File(path, "r") as f:
        gt = np.asarray(f["gt"][()], dtype=np.float64)
    # Undo the v7.3 transposition: MATLAB 2 x N  ->  h5py N x 2.
    if gt.ndim != 2 or 2 not in gt.shape:
        raise ValueError(f"unexpected gt shape {gt.shape}")
    if gt.shape[0] != 2:
        gt = gt.T
    return gt[0].copy(), gt[1].copy()


if __name__ == "__main__":
    t, v = load_gt()
    dt = np.diff(t)
    print(f"samples: {t.size}, t = [{t[0]}, {t[-1]}] s")
    print(f"dt: min {dt.min():.12e}, max {dt.max():.12e} (1/96k = {1 / 96e3:.12e})")
    print(f"Vout range: [{v.min():.6f}, {v.max():.6f}] V")
