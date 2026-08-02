#pragma once
// opticore/compensator.hpp
//
// The core public API: opticore::Compensator.
//   opticore::Compensator compensator;
//   compensator.add_stage(std::make_unique<OpticalCalibration>());
//   Image corrected = compensator.process(image);
//
// Drop-in stage before OpenCV: consumes raw frames, returns corrected frames
// in the same in-memory shape — no change required downstream.

#include <memory>
#include <utility>
#include <vector>

#include "opticore/image.hpp"
#include "opticore/signal.hpp"
#include "opticore/stage.hpp"

namespace opticore {

class Compensator {
public:
    // Adds a stage to the end of the pipeline. Stages run in the order added.
    void add_stage(std::unique_ptr<CompensationStage> stage) {
        stages_.push_back(std::move(stage));
    }

    size_t stage_count() const { return stages_.size(); }

    // Runs every configured stage over a copy of `frame` and returns the
    // corrected result. The input is left untouched.
    //
    // Signal confidence is measured ONCE from the original input, before
    // any stage runs, and passed unchanged to every stage -- so an earlier
    // stage reshaping the frame's contrast (e.g. flattening a strong local
    // light source) can't fool a later stage's noise-vs-signal check.
    Image process(const Image& frame) const {
        double confidence = estimate_signal_confidence(frame);
        Image out = frame;
        for (const auto& stage : stages_) {
            stage->apply(out, confidence);
        }
        return out;
    }

private:
    std::vector<std::unique_ptr<CompensationStage>> stages_;
};

}  // namespace opticore
