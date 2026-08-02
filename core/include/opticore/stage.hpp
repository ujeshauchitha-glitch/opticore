#pragma once
// opticore/stage.hpp
//
// Every optical-compensation module (calibration, illumination estimation,
// glare reduction, ...) implements this interface. Compensator runs an
// ordered list of stages over each incoming frame.

#include "opticore/image.hpp"

namespace opticore {

class CompensationStage {
public:
    virtual ~CompensationStage() = default;

    // Human-readable name, used for logging/benchmarking.
    virtual const char* name() const = 0;

    // Runs in place: mutates `frame` to apply this stage's correction.
    // signal_confidence: 0-1, computed once by Compensator from the
    // ORIGINAL incoming frame (see opticore/signal.hpp) -- how much of the
    // frame is real detail vs. sensor noise floor. Stages that amplify
    // contrast or exposure should scale their correction by this so they
    // don't manufacture detail out of noise. Stages that don't need it
    // (e.g. OpticalCalibration) can ignore the parameter.
    virtual void apply(Image& frame, double signal_confidence) = 0;
};

}  // namespace opticore
