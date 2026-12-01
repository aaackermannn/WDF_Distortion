# Copyright (C) 2026 aaackermannn
# SPDX-License-Identifier: GPL-3.0-or-later
"""Analytic model of the MXR Distortion+ op-amp stage (input network + 741 gain stage).

Component values: ElectroSmash, "MXR Distortion + Analysis",
https://www.electrosmash.com/mxr-distortion-plus-analysis, read from the
Internet Archive snapshot of 2024-01-18:
https://web.archive.org/web/20240118234116/https://www.electrosmash.com/mxr-distortion-plus-analysis
Designators follow that page. The same values are in plugin/src/pedal/PedalCircuit.h.
"""

import numpy as np
from scipy import signal

# Input network
R1 = 10e3    # series input resistor
C1 = 1e-9    # input cap to ground
C2 = 10e-9   # input coupling cap
R2 = 1e6     # bias resistor to the 4.5 V virtual ground
# Non-inverting gain stage: Gv = 1 + R4 / (R3 + RV)
R4 = 1e6     # feedback resistor
R3 = 4.7e3   # ground-leg resistor
RV = 1e6     # Distortion pot
C3 = 47e-9   # ground-leg capacitor


def audio_taper(x):
    """Audio-taper approximation, 10 % at half rotation (modelling choice)."""
    return (81.0 ** np.asarray(x) - 1.0) / 80.0


def distortion_resistance(d):
    """Resistance of the Distortion pot in the ground leg for knob position d in [0, 1]."""
    return RV * audio_taper(1.0 - np.asarray(d))


def input_network_tf():
    """H_in(s) = s C2 R2 / (1 + s (R2 C2 + R1 C1 + R1 C2) + s^2 R1 R2 C1 C2), as (b, a), highest power first."""
    b = [0.0, C2 * R2, 0.0]
    a = [R1 * R2 * C1 * C2, R2 * C2 + R1 * C1 + R1 * C2, 1.0]
    return b, a


def gain_stage_tf(rv):
    """H_g(s) = (1 + s C3 (R3 + RV + R4)) / (1 + s C3 (R3 + RV))."""
    b = [C3 * (R3 + rv + R4), 1.0]
    a = [C3 * (R3 + rv), 1.0]
    return b, a


def opamp_stage_tf(d):
    """Full linear op-amp stage for knob position d, as one analog (b, a)."""
    bi, ai = input_network_tf()
    bg, ag = gain_stage_tf(float(distortion_resistance(d)))
    return np.polymul(bi, bg), np.polymul(ai, ag)


def analog_response(d, f):
    b, a = opamp_stage_tf(d)
    _, h = signal.freqs(b, a, worN=2 * np.pi * np.asarray(f))
    return h


def bilinear_response(d, f, fs):
    """Response of the bilinear-transformed sections (same mapping as the C++ code)."""
    bi, ai = input_network_tf()
    bg, ag = gain_stage_tf(float(distortion_resistance(d)))
    h = np.ones(len(f), dtype=complex)
    for b, a in ((bi, ai), (bg, ag)):
        bz, az = signal.bilinear(b, a, fs)
        _, hz = signal.freqz(bz, az, worN=np.asarray(f), fs=fs)
        h *= hz
    return h


def gain_limits():
    """High-frequency gain of the stage, 1 + R4 / (R3 + RV), at both knob ends."""
    g_min = 1 + R4 / (R3 + RV)
    g_max = 1 + R4 / R3
    return g_min, g_max
