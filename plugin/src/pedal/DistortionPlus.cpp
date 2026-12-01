// Copyright (C) 2026 aaackermannn
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DistortionPlus.h"

namespace pedal
{

DistortionPlus::DistortionPlus() : vsat_ (PedalCircuit {}.Vsat)
{
    distortion_.setImmediate (0.5);
    output_.setImmediate (0.7);
    for (auto& c : clippers_)
        c.setDiodeParams (wdf::diodeParams (diode_));
    setSolverType (kDefaultSolver);
    prepare (48000.0);
}

void DistortionPlus::setSolverType (wdf::SolverType t)
{
    for (auto& c : clippers_)
        c.setSolver (wdf::makeSolver (t));
}

void DistortionPlus::prepare (double sampleRate) noexcept
{
    opAmp_.prepare (sampleRate);

    // Jump to the targets: there is nothing to ramp from after (re)preparing.
    distortion_.setRampLength (static_cast<int> (kKnobRampSeconds * sampleRate));
    output_.setRampLength (static_cast<int> (kKnobRampSeconds * sampleRate));
    while (distortion_.isRamping())
        distortion_.next();
    while (output_.isRamping())
        output_.next();
    opAmp_.setDistortion (distortion_.current());
    outputGain_ = audioTaper (output_.current());

    diode_ = requestedDiode_;
    fadeRemaining_ = 0;
    fadeLength_ = static_cast<int> (kDiodeFadeSeconds * sampleRate);
    if (fadeLength_ < 1)
        fadeLength_ = 1;
    for (auto& c : clippers_)
    {
        c.prepare (sampleRate);
        c.setDiodeParams (wdf::diodeParams (diode_));
    }

    reset();
}

void DistortionPlus::reset() noexcept
{
    opAmp_.reset();
    for (auto& c : clippers_)
        c.reset();
}

double DistortionPlus::processSample (double vin) noexcept
{
    // Distortion knob: ramp, and redesign the gain stage every few samples.
    if (distortion_.isRamping())
    {
        const double d = distortion_.next();
        if (--coefficientCountdown_ <= 0 || ! distortion_.isRamping())
        {
            opAmp_.setDistortion (d);
            coefficientCountdown_ = kCoefficientInterval;
        }
    }

    if (output_.isRamping())
        outputGain_ = audioTaper (output_.next());

    // Op-amp stage, limited by the supply rails.
    const double vOpAmp = softLimit (opAmp_.process (vin));

    // Diode switch: start a cross-fade from the current clipper to the other one.
    if (requestedDiode_ != diode_ && fadeRemaining_ == 0)
    {
        auto& next = clippers_[static_cast<size_t> (1 - active_)];
        next.copyStateFrom (clippers_[static_cast<size_t> (active_)]);
        next.setDiodeParams (wdf::diodeParams (requestedDiode_));
        diode_ = requestedDiode_;
        fadeRemaining_ = fadeLength_;
    }

    double y = clippers_[static_cast<size_t> (active_)].processSample (vOpAmp);

    if (fadeRemaining_ > 0)
    {
        const double yNew = clippers_[static_cast<size_t> (1 - active_)].processSample (vOpAmp);
        const double w = 1.0 - static_cast<double> (fadeRemaining_) / static_cast<double> (fadeLength_);
        y = (1.0 - w) * y + w * yNew;
        if (--fadeRemaining_ == 0)
            active_ = 1 - active_;
    }

    // Output pot: the wiper takes a fraction of the voltage across the 10k pot.
    return y * outputGain_;
}

} // namespace pedal
