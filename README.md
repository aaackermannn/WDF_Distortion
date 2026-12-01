# MXR Distortion+ — WDF model → real-time plugin

A Wave Digital Filter (WDF) model of the MXR Distortion+ guitar pedal, extended from an offline MATLAB study into a real-time audio plugin.

![Analog circuit of the clipping stage](reference/ReadmeFiles/analogCircuit.png)

## Based on

This repository is a fork of **[AngeloAntona/WDF_Distortion](https://github.com/AngeloAntona/WDF_Distortion)** by **Angelo Antona**. That project is a homework for the *Sound Analysis, Synthesis and Processing* course at Politecnico di Milano. It models the **clipping stage** of the pedal in MATLAB and validates it against a Simscape simulation.

The original work is kept **unchanged** in [`reference/`](reference). Its own README with the WDF scheme, adaptation conditions and results is [`reference/README.md`](reference/README.md), and the full report is [`reference/HOMEWORK_SASP2.pdf`](reference/HOMEWORK_SASP2.pdf).

What is new in this fork is listed below and in [NOTICE.md](NOTICE.md).

## Repository layout

| Folder | Author | Contents |
|---|---|---|
| [`reference/`](reference) | Angelo Antona (original, unmodified) | MATLAB WDF model, Simscape ground truth, report |
| [`plugin/`](plugin) | aaackermannn | Real-time C++ / JUCE plugin (VST3, Standalone) |
| [`analysis/`](analysis) | aaackermannn | Validation, solver comparison, aliasing study, audio examples |

## Roadmap — contributions of this fork

1. **Real-time port.** Port the WDF clipping stage to C++ and wrap it in a JUCE plugin.
2. **Full pedal.** Add the op-amp gain stage with the *Distortion* control and an output level, beyond the clipping stage.
3. **Anti-aliasing.** Add oversampling and measure aliasing at several oversampling factors.
4. **Nonlinear solvers.** Compare Lambert W, Newton–Raphson and table lookup for accuracy against Simscape and for CPU cost.
5. **Validation.** Match the plugin's offline render to the MATLAB reference, and explain the periodic error spikes reported in the original.
6. **Sound examples.** Provide dry and processed guitar recordings.

Progress is tracked in [`plugin/README.md`](plugin/README.md) and [`analysis/README.md`](analysis/README.md).

## Running the reference model

Open MATLAB in `reference/Code/` and run `finalCode.m`. It loads `ssc_output.mat` from the same folder.

## License

GPL-3.0, the same as the original. See [LICENSE](LICENSE).
