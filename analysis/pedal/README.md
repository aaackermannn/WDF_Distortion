# Full pedal: circuit, sources and the op-amp stage

Copyright (C) 2026 aaackermannn — SPDX-License-Identifier: GPL-3.0-or-later

Phase 4 extends the clipping stage of `reference/` to the whole MXR Distortion+: the input network, the 741 gain stage with the *Distortion* pot, the clipping stage, and the *Output* pot. It also adds a diode switch.

## Sources

| What | Source |
|---|---|
| Schematic, component values, gain formula | ElectroSmash, *MXR Distortion + Analysis*, <https://www.electrosmash.com/mxr-distortion-plus-analysis>. The live page now returns 404, so it was read from the Internet Archive snapshot of 2024-01-18: <https://web.archive.org/web/20240118234116/https://www.electrosmash.com/mxr-distortion-plus-analysis>. The page states that its material may be copied, shared and remixed. |
| Si diode 1N914 | `reference/Code/antiparallel_diodes.m` (Angelo Antona): Is = 2.52 nA, η = 1.752, Vt = 25.864 mV |
| Ge diode 1N34A | Ben H. Tongue, *A Procedure for Measuring the Saturation Current and Ideality Factor of a Diode, along with Measurements on various diodes*, Article #16, published 03/28/01, revised 02/10/2004, Table 1. <https://njarc.org/archived_sites/bentongue.com/www.bentongue.com/xtalset/16MeaDio/16MeaDio.html> |
| 1N34A datasheet (bounds only) | Microsemi, *Gold Bonded 1N34A Germanium Diodes*: V<sub>F</sub> ≤ 1.0 V at 5 mA, I<sub>R</sub> ≤ 30 µA at 10 V. Not enough to fit a diode model, so it is only a sanity check. |

### Component values (ElectroSmash designators)

| Part | Value | Role |
|---|---|---|
| R1 | 10 kΩ | input series resistor |
| C1 | 1 nF | input to ground (RF / ESD) |
| C2 | 10 nF | input coupling capacitor |
| R2 | 1 MΩ | bias to the 4.5 V virtual ground |
| R6, R7, C6 | 1 MΩ, 1 MΩ, 1 µF | virtual-ground divider and decoupling (9 V supply) |
| IC | 741 | non-inverting amplifier |
| R4 | 1 MΩ | feedback resistor |
| R3 | 4.7 kΩ | ground-leg resistor (called "RV2" in the page's gain formula) |
| RV (Distortion) | 1 MΩ | ground-leg pot |
| C3 | 47 nF | ground-leg capacitor |
| C4 | 1 µF | coupling capacitor to the clipping stage |
| R5 | 10 kΩ | clipping-stage series resistor |
| C5 | 1 nF | across the diodes |
| D1, D2 | 1N270 Ge in the original | the page names 1N34A and 1N60 as common substitutes |
| RV-Output | 10 kΩ | output level pot |

The clipping stage (C4, R5, C5, diodes, 10 kΩ pot as the load) is exactly the circuit of `reference/Code/finalCode.m`: C1 = 1 µF, R1 = 10 kΩ, C2 = 1 nF, Rout = 10 kΩ there. The reference model's Rin = 1 Ω stands for the op-amp output resistance and is kept.

**Two arithmetic slips on the source page.** They are noted here so that nobody copies the page's numbers.
- *Minimum gain.* The page writes G<sub>v</sub>(min) = 1 + 1 MΩ / (4.7 kΩ + 1 MΩ) = "1.5 (3.5 dB)". With the page's own values the result is **1.995 (6.0 dB)**. The maximum, 213.8 (46.6 dB), is correct.
- *Input high-pass.* f<sub>c2</sub> is computed with Z<sub>in</sub> = 676 kΩ, while the same page derives Z<sub>in</sub> = 1176 kΩ a few lines earlier. The model here does not use either number. It computes the input network from R1, C1, C2 and R2 directly; the high-pass corner is then ≈ 16 Hz.

### Germanium diode parameters

The model uses **Is = 3.2 µA, n = 1.69 at 25 °C (Vt = 25.679 mV)**. This is Tongue's measurement of a blue Radio Shack 1N34A at a mean current of 350 µA.

That row was chosen because the clipping stage drives the diodes with up to ≈ 0.4 mA: the op-amp output is limited to ±4.5 V and R5 = 10 kΩ. The same unit measures n = 1.61…1.71 and Is = 2.55…3.5 µA between 177 and 710 µA. At µA currents it is very different: n ≈ 1.1, Is ≈ 0.7 µA (Article #27, Table 1). Germanium diodes vary a lot from unit to unit. Tongue's other 1N34A has Is = 167 nA at µA currents, and ElectroSmash quotes Vf = 0.3–0.45 V for germanium diodes.

**These are the parameters of one measured unit, not of "the" 1N34A.** With them, the diode drop is about 0.2 V at 350 µA, against about 0.45–0.5 V for the 1N914. The Ge pedal therefore clips lower and compresses more.

## Model of the op-amp stage

```
guitar ─ R1 ─┬─ C2 ─┬─ (+) 741 ──┬── out ─ C4 ─ R5 ─┬──────┬── Output pot (10k) ── wiper
             C1     R2           R4                 C5    D1‖D2
             ⏚      ⏚(4.5 V)     │                  ⏚      ⏚
                          (−) ───┴─ R3 ─ RV ─ C3 ─ ⏚
```

With an ideal op-amp and the virtual ground as AC ground, the stage is linear:

$$
H(s) = \underbrace{\frac{s C_2 R_2}{1 + s(R_2C_2 + R_1C_1 + R_1C_2) + s^2 R_1R_2C_1C_2}}_{H_{in}(s)}
\cdot
\underbrace{\frac{1 + s C_3 (R_3 + R_V + R_4)}{1 + s C_3 (R_3 + R_V)}}_{H_g(s)}
$$

At high frequencies H<sub>g</sub> tends to 1 + R4 / (R3 + RV), which is the page's gain formula. Its pole at 1 / (2π C3 (R3 + RV)) is the page's f<sub>c3</sub>: 720 Hz at maximum gain and 3.4 Hz at minimum.

**Why a transfer function and not a WDF with a nullor.** The op-amp output is a stiff voltage source driving C4 and R5. The stage therefore does not see the clipper: there is no loading and no feedback from the nonlinearity. Under the ideal-op-amp assumption, the cascade "linear filter → WDF clipper" is exact.

A WDF with a nullor (Werner et al., *Wave Digital Filter Modeling of Circuits with Operational Amplifiers*, EUSIPCO 2016) becomes necessary when the op-amp's own non-idealities have to sit inside the network. Examples are finite gain-bandwidth, output resistance interacting with the load, or a nonlinearity inside the feedback loop. None of these are in this model. A transfer function is cheaper and can be checked directly against the analytic H(s).

**Discretization.** H<sub>in</sub> (2nd order) and H<sub>g</sub> (1st order) are each mapped with the bilinear transform, s = 2f<sub>s</sub>(1 − z⁻¹)/(1 + z⁻¹), and run as transposed direct form II sections in double precision (`plugin/src/pedal/OpAmpStage.*`). The Distortion knob is ramped over 50 ms, and H<sub>g</sub> is redesigned every 16 samples during the ramp.

**No frequency pre-warping.** The only warped feature in the audio band is the R1·C1 low-pass near 16 kHz. Measured error against H(s) (below) is < 0.03 dB up to 5 kHz at every rate, −0.43 dB at 10 kHz at 48 kHz, and −0.36 dB at 15 kHz at 96 kHz. Phase 5 runs the pedal oversampled, which removes the remaining warping. A single pre-warp frequency cannot correct a 3rd-order response anyway.

**Supply rails.** The op-amp output is passed through 4.5 V · tanh(v / 4.5 V). The 9 V supply with a 4.5 V virtual ground gives an ideal swing of ±4.5 V; a real 741 cannot swing all the way to the rails. Its finite gain-bandwidth and its slew rate (0.5 V/µs per ElectroSmash) are **not modelled** either. All three are candidates for a later, more detailed op-amp model.

**Pot tapers.** The source does not give the tapers, so this is a modelling choice. Both pots use the audio-taper approximation τ(x) = (81<sup>x</sup> − 1) / 80, which gives 10 % at half rotation.
- **Distortion:** RV = 1 MΩ · τ(1 − d), so turning the knob up lowers RV. The gain in dB then grows roughly linearly with rotation: 6.0, 12.0, 20.4, 30.7 and 46.1 dB peak at knob 0, 2.5, 5, 7.5 and 10.
- **Output:** wiper fraction τ(o) of the voltage across the 10 kΩ pot.

**Diode switch.** The switch cross-fades over 20 ms between two clipper instances. The second one starts from the capacitor states of the first, so there is no jump in the circuit state.

## Results: frequency response of the C++ stage vs H(s)

`plugin/tests/render_opamp_response.cpp` measures the C++ stage's response from its impulse response (2¹⁸ samples, DFT at 120 frequencies). This is done at 44.1, 48 and 96 kHz for knob positions 0, 2.5, 5, 7.5 and 10. `freq_response.py` compares the result with H(s); the CTest test `pedal_opamp_matches_analytic` runs it.

| Check | Result |
|---|---|
| C++ vs bilinear transform of H(s) | max relative complex error **1.2e-9** (all 15 cases) |
| C++ vs H(s), up to 5 kHz | max \|error\| **0.031 dB** at 44.1 kHz, 0.027 dB at 48 kHz, 0.006 dB at 96 kHz |
| C++ vs H(s), at 10 kHz | −0.54 dB at 44.1 kHz, −0.43 dB at 48 kHz, −0.09 dB at 96 kHz |
| HF gain 1 + R4/(R3 + RV) | 1.995 (6.0 dB) … 213.8 (46.6 dB) |

| Distortion knob | RV | Peak gain | at (48 kHz run) |
|---|---|---|---|
| 0 | 1 MΩ | 5.9 dB | 512 Hz |
| 2.5 | 325 kΩ | 12.0 dB | 546 Hz |
| 5 | 100 kΩ | 20.4 dB | 754 Hz |
| 7.5 | 25 kΩ | 30.7 dB | 1.35 kHz |
| 10 | 0 Ω | 46.1 dB | 3.3 kHz |

![Op-amp stage response](figures/opamp_response.png)

To reproduce:

```
cmake --build plugin/build --config Release
ctest --test-dir plugin/build -C Release -R pedal_opamp
analysis/.venv/Scripts/python analysis/pedal/freq_response.py plugin/build/tests/opamp_response.csv --plot
```
