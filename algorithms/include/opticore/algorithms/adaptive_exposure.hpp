#pragma once
// opticore/algorithms/adaptive_exposure.hpp
//
// Roadmap: Year 2, Phase 11 — Adaptive Exposure as a standalone, tunable
// stage (distinct from IlluminationEstimation's gamma-based correction).
//
// IlluminationEstimation uses gamma correction clamped to [0.3, 3.0] to
// stay "physically plausible" -- but that clamp under-corrects very dark
// real scenes (mean luminance <~10), confirmed on real test photos. This
// module uses linear gain instead: multiply every pixel by a factor,
// capped at `max_gain` rather than a gamma exponent. That cap is a direct,
// tunable dial on "how much can we brighten" instead of an indirect one,
// and doesn't compress shadow/highlight relationships the way gamma does.

#include <algorithm>
#include <cstdint>

#include "opticore/image.hpp"
#include "opticore/stage.hpp"

namespace opticore {

class AdaptiveExposure : public CompensationStage {
public:
    // target_mean: the mid-tone luminance (0-255) we adapt exposure toward.
    // max_gain: hard cap on the linear brightness multiplier (both up and
    //   down, via 1/max_gain). Tune this directly if a scene needs more
    //   correction range than the default allows -- unlike a gamma exponent,
    //   the effect of this cap is linear and easy to reason about.
    explicit AdaptiveExposure(double target_mean = 128.0, double max_gain = 8.0)
        : target_mean_(target_mean), max_gain_(max_gain) {}

    const char* name() const override { return "AdaptiveExposure"; }

    double last_gain() const { return last_gain_; }

    void apply(Image& frame, double signal_confidence) override {
        if (frame.empty() || signal_confidence <= 0.0) return;

        double mean = estimate_luminance(frame);
        if (mean < 1e-6) return;  // fully black, nothing to scale from

        double raw_gain = target_mean_ / mean;
        last_gain_ = std::clamp(raw_gain, 1.0 / max_gain_, max_gain_);

        apply_gain(frame, last_gain_, signal_confidence);
    }

private:
    double estimate_luminance(const Image& frame) const {
        double sum = 0.0;
        const int channels = frame.channels();
        const size_t pixel_count = static_cast<size_t>(frame.width()) * frame.height();
        for (int y = 0; y < frame.height(); ++y) {
            for (int x = 0; x < frame.width(); ++x) {
                if (channels >= 3) {
                    sum += 0.299 * frame.at(x, y, 0) + 0.587 * frame.at(x, y, 1) + 0.114 * frame.at(x, y, 2);
                } else {
                    sum += frame.at(x, y, 0);
                }
            }
        }
        return sum / pixel_count;
    }

    void apply_gain(Image& frame, double gain, double confidence) const {
        uint8_t lut[256];
        for (int i = 0; i < 256; ++i) {
            double gained = i * gain;
            double blended = confidence * gained + (1.0 - confidence) * i;
            lut[i] = static_cast<uint8_t>(std::clamp(blended, 0.0, 255.0));
        }
        for (int y = 0; y < frame.height(); ++y) {
            for (int x = 0; x < frame.width(); ++x) {
                for (int c = 0; c < frame.channels(); ++c) {
                    frame.at(x, y, c) = lut[frame.at(x, y, c)];
                }
            }
        }
    }

    double target_mean_;
    double max_gain_;
    double last_gain_ = 1.0;
};

}  // namespace opticore
