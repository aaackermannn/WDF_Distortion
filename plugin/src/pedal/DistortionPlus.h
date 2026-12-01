// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "OpAmpStage.h"
#include "wdf/DiodeClipperWDF.h"
#include "wdf/DiodeModels.h"
#include "wdf/DiodeSolvers.h"

#include <array>
#include <cmath>

#ifndef WDF_DEFAULT_SOLVER
    #define WDF_DEFAULT_SOLVER 0
#endif

namespace pedal
{

// Diode solver used by the pedal, chosen at build time (CMake option
// WDF_DIODE_SOLVER, see plugin/CMakeLists.txt and analysis/solvers/README.md).
inline constexpr wdf::SolverType kDefaultSolver = static_cast<wdf::SolverType> (WDF_DEFAULT_SOLVER);

// Linear ramp towards a target over a fixed number of samples.
class LinearRamp
{
public:
    void setRampLength (int samples) noexcept { length_ = samples > 0 ? samples : 1; }
    void setImmediate (double v) noexcept { current_ = target_ = v; remaining_ = 0; }
    void setTarget (double v) noexcept
    {
        if (v == target_)
            return;
        target_ = v;
        remaining_ = length_;
        step_ = (target_ - current_) / static_cast<double> (length_);
    }
    bool isRamping() const noexcept { return remaining_ > 0; }
    double current() const noexcept { return current_; }
    double next() noexcept
    {
        if (remaining_ > 0)
            current_ = (--remaining_ == 0) ? target_ : current_ + step_;
        return current_;
    }

private:
    double current_ = 0.0, target_ = 0.0, step_ = 0.0;
    int remaining_ = 0, length_ = 1;
};

// One channel of the full MXR Distortion+:
//   guitar [V] -> input network + 741 gain stage (Distortion)
//              -> soft limit at the supply rails (+-4.5 V)
//              -> WDF clipping stage (C4, R5, C5, antiparallel diodes, 10k Output pot)
//              -> Output pot wiper (audio taper)
// Knob changes are ramped over 50 ms; a diode switch cross-fades over 20 ms
// between two clipper instances that start from the same capacitor states.
class DistortionPlus
{
public:
    DistortionPlus();

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    // Knob positions in [0, 1]. Applied with a ramp after prepare().
    void setDistortion (double d) noexcept { distortion_.setTarget (clamp01 (d)); }
    void setOutput (double o) noexcept { output_.setTarget (clamp01 (o)); }
    void setDiode (wdf::DiodeType t) noexcept { requestedDiode_ = t; }

    // Replaces the diode solver of both clipper instances. Allocates: not for
    // the audio thread. Call prepare() afterwards.
    void setSolverType (wdf::SolverType t);

    double processSample (double vin) noexcept;

    // Linear part only (no rail limit, no clipper), for frequency-response tests.
    OpAmpStage& opAmp() noexcept { return opAmp_; }
    wdf::DiodeType currentDiode() const noexcept { return diode_; }
    bool isSwitchingDiode() const noexcept { return fadeRemaining_ > 0; }

    static constexpr double kKnobRampSeconds = 0.05;
    static constexpr double kDiodeFadeSeconds = 0.02;
    static constexpr int kCoefficientInterval = 16; // samples between gain-stage updates while ramping

private:
    static double clamp01 (double x) noexcept { return x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x); }
    double softLimit (double v) const noexcept { return vsat_ * std::tanh (v / vsat_); }

    OpAmpStage opAmp_;
    double vsat_;
    std::array<wdf::DiodeClipperWDF, 2> clippers_;
    int active_ = 0;

    wdf::DiodeType diode_ = wdf::DiodeType::Ge1N34A;
    wdf::DiodeType requestedDiode_ = wdf::DiodeType::Ge1N34A;
    int fadeLength_ = 1;
    int fadeRemaining_ = 0;

    LinearRamp distortion_;
    LinearRamp output_;
    double outputGain_ = 0.0;
    int coefficientCountdown_ = 0;
};

} // namespace pedal
