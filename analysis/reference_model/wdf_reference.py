# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Ported from reference/Code/finalCode.m and reference/Code/antiparallel_diodes.m
# by Angelo Antona.
"""WDF model of the MXR Distortion+ clipping stage, a one-to-one port of finalCode.m.

Same parameters, same adaptation conditions, same scattering matrices and the
same order of the forward and backward scans as the MATLAB script. The
nonlinearity (antiparallel 1N914 diodes) is solved with the Lambert W function;
the default is the port of Lambert_W_Fritsch.m.
"""

import math

import numpy as np

from lambert_w import lambert_w_fritsch

# --- Reference setup (finalCode.m) -------------------------------------------
FS = 96e3
STOP_TIME = 1.0
F0 = 440.0
AMPLITUDE = 1.5

# Circuit parameters
RIN = 1.0
R1 = 1e4
ROUT = 1e4
C1 = 1e-6
C2 = 1e-9

# Diode parameters (antiparallel_diodes.m, 1N914)
VT = 25.864e-3   # thermal voltage at 27 degC
IS = 2.52e-9     # saturation current
ETA = 1.752      # ideality factor


def reference_input(fs=FS, stop_time=STOP_TIME, f0=F0, amplitude=AMPLITUDE):
    """t = 0:Ts:stop_time; vin = A*sin(2*pi*f0*t), as in finalCode.m."""
    ts = 1.0 / fs
    n = int(round(stop_time / ts)) + 1
    t = np.arange(n) * ts
    return t, amplitude * np.sin(2 * np.pi * f0 * t)


def antiparallel_diodes(a, z_diode, lambert_w=lambert_w_fritsch, vt=VT, i_s=IS, eta=ETA):
    """Reflected wave of the antiparallel diode pair (port of antiparallel_diodes.m)."""
    eta_vt = eta * vt
    w = lambert_w((z_diode * i_s / eta_vt) * math.exp((z_diode * i_s + abs(a)) / eta_vt))
    return _sign(a) * (abs(a) + 2 * z_diode * i_s - 2 * eta_vt * w)


def _sign(x):
    # MATLAB sign(): -1, 0 or +1.
    return (x > 0) - (x < 0)


def _row(m, i, x0, x1, x2):
    """Row i of a 3x3 scattering matrix times the column [x0; x1; x2]."""
    r = m[i]
    return r[0] * x0 + r[1] * x1 + r[2] * x2


def port_resistances(fs=FS, rin=RIN, r1=R1, rout=ROUT, c1=C1, c2=C2, cap_rule="trapezoidal"):
    """Adaptation conditions and reflection-free ports, exactly as in finalCode.m.

    ``cap_rule="backward_euler"`` is an addition of this fork (not in the
    original): capacitors are discretized with backward Euler, Z = Ts/C,
    which is the integration rule of the Simscape reference (solver ode1be).
    """
    ts = 1.0 / fs
    if cap_rule == "trapezoidal":
        k = 2.0
    elif cap_rule == "backward_euler":
        k = 1.0
    else:
        raise ValueError(f"unknown cap_rule {cap_rule!r}")
    z = {}
    z[11] = r1
    z[12] = rin
    z[9] = ts / (k * c1)
    z[6] = rout
    z[5] = ts / (k * c2)
    z[4] = (z[5] * z[6]) / (z[5] + z[6])
    z[3] = z[4]
    z[10] = z[11] + z[12]
    z[8] = z[10]
    z[7] = z[8] + z[9]
    z[2] = z[7]
    z[1] = (z[3] * z[2]) / (z[3] + z[2])
    return z


def scattering_matrices(z):
    """Sser2, Sser1, Spar2, Spar1 as in finalCode.m (row-major lists)."""
    g_ser2 = z[11] / (z[11] + z[12])
    s_ser2 = [[0, -1, -1],
              [-g_ser2, (1 - g_ser2), -g_ser2],
              [(g_ser2 - 1), (g_ser2 - 1), g_ser2]]

    g_ser1 = z[8] / (z[8] + z[9])
    s_ser1 = [[0, -1, -1],
              [-g_ser1, (1 - g_ser1), -g_ser1],
              [(g_ser1 - 1), (g_ser1 - 1), g_ser1]]

    g_par2 = z[5] / (z[5] + z[6])
    s_par2 = [[0, (1 - g_par2), g_par2],
              [1, -g_par2, g_par2],
              [1, (1 - g_par2), (g_par2 - 1)]]

    g_par1 = z[2] / (z[2] + z[3])
    s_par1 = [[0, (1 - g_par1), g_par1],
              [1, -g_par1, g_par1],
              [1, (1 - g_par1), (g_par1 - 1)]]

    return s_ser2, s_ser1, s_par2, s_par1


def simulate(vin, fs=FS, diode=antiparallel_diodes, record=False, cap_rule="trapezoidal", **circuit):
    """Run the WDF over the input samples ``vin`` and return vout.

    ``diode(a, Z1)`` is the root scattering function. With ``record=True``
    a dict with the wave incident to the diodes (b1) and the reflected wave
    (a1) is returned as well. ``cap_rule`` is described in port_resistances();
    the default reproduces finalCode.m.
    """
    backward_euler = cap_rule == "backward_euler"
    z = port_resistances(fs, cap_rule=cap_rule, **circuit)
    s_ser2, s_ser1, s_par2, s_par1 = scattering_matrices(z)
    z1 = z[1]

    # Initialization of waves
    a1 = a2 = a3 = b1 = b2 = b3 = 0.0
    a4 = a5 = a6 = b4 = b5 = b6 = 0.0
    a7 = a8 = a9 = b7 = b8 = b9 = 0.0
    a10 = a11 = a12 = b10 = b11 = b12 = 0.0

    n = len(vin)
    vout = np.zeros(n)
    if record:
        rec_b1 = np.zeros(n)
        rec_a1 = np.zeros(n)

    for k in range(n):
        # Dynamic elements
        if backward_euler:
            # Resistive voltage source (R = Ts/C, Vs = v[n-1]) reflects b = Vs.
            a5 = (a5 + b5) / 2
            a9 = (a9 + b9) / 2
        else:
            a5 = b5  # port 5 (P2) <-> C2
            a9 = b9  # port 9 (S1) <-> C1

        # ------------ FORWARD SCAN --------------
        # Series adapter S2
        a12 = float(vin[k])
        b10 = _row(s_ser2, 0, 0, a11, a12)

        a8 = b10  # S1 <-> S2

        # Series adapter S1
        b7 = _row(s_ser1, 0, 0, a8, a9)

        # Parallel adapter P2
        b4 = _row(s_par2, 0, 0, a5, a6)

        a2 = b7  # P1 <-> S1
        a3 = b4  # P1 <-> P2

        # Parallel adapter P1
        b1 = _row(s_par1, 0, 0, a2, a3)

        # --------- ANTIPARALLEL DIODES -----------
        a1 = diode(b1, z1)

        # ------------ BACKWARD SCAN --------------
        # Parallel adapter P1
        b2 = _row(s_par1, 1, a1, a2, a3)
        b3 = _row(s_par1, 2, a1, a2, a3)

        a4 = b3  # P1 <-> P2
        a7 = b2  # P1 <-> S1

        # Series adapter S1
        b8 = _row(s_ser1, 1, a7, a8, a9)
        b9 = _row(s_ser1, 2, a7, a8, a9)

        a10 = b8  # S1 <-> S2

        # Series adapter S2
        b11 = _row(s_ser2, 1, a10, a11, a12)
        b12 = _row(s_ser2, 2, a10, a11, a12)

        # Parallel adapter P2
        b5 = _row(s_par2, 1, a4, a5, a6)
        b6 = _row(s_par2, 2, a4, a5, a6)

        # Read output
        vout[k] = (a6 + b6) / 2

        if record:
            rec_b1[k] = b1
            rec_a1[k] = a1

    if record:
        return vout, {"b1": rec_b1, "a1": rec_a1, "Z": z}
    return vout


def mse(x, y):
    return float(np.mean((np.asarray(x) - np.asarray(y)) ** 2))


if __name__ == "__main__":
    from load_gt import load_gt

    t, vin = reference_input()
    vout = simulate(vin)
    t_gt, v_gt = load_gt()
    print(f"samples: {vout.size}, max |t - t_gt| = {np.max(np.abs(t - t_gt)):.3e} s")
    print(f"MSE vs Simscape = {mse(vout, v_gt):.6e}  (published: 2.0941e-07)")
