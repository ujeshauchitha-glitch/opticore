#pragma once
// opticore/algorithms/illumination_estimation.hpp
//
// Roadmap: Year 1, Phase 8 — Illumination Estimation module (v1).
//
// Estimates overall scene luminance and applies an adaptive gamma correction
// toward a target mid-tone, so downstream frames arrive at consistent
// brightness regardless of ambient light. This is the estimation half of
// what the deck calls "Adaptive Exposure" (Year 2 folds it into the
// OpenCV-facing pipeline as a distinct stage).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "opticore/image.hpp"
#include "opticore/stage.hpp"

namespace opticore {

class IlluminationEstimation : public CompensationStage {
public:
    // target_mean: the mid-tone luminance (0-255) we adapt exposure toward.
    explicit IlluminationEstimation(double target_mean = 128.0)
        : target_mean_(target_mean) {}

    const char* name() const override { return "IlluminationEstimation"; }

    // Last estimated scene luminance, exposed for logging/benchmarking.
    double last_estimated_luminance() const { return last_luminance_; }

    void apply(Image& frame, double signal_confidence) override {
        if (frame.empty() || signal_confidence <= 0.0) return;

        last_luminance_ = estimate_luminance(frame);
        if (last_luminance_ < 1e-6) return;  // fully black frame, nothing to correct

        // Gamma chosen so that: target = 255 * (mean/255)^gamma
        double gamma = std::log(target_mean_ / 255.0) / std::log(last_luminance_ / 255.0);
        gamma = std::clamp(gamma, 0.3, 3.0);  // keep correction physically plausible

        apply_gamma(frame, gamma, signal_confidence);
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

    void apply_gamma(Image& frame, double gamma, double confidence) const {
        uint8_t lut[256];
        for (int i = 0; i < 256; ++i) {
            double normalized = i / 255.0;
            double gamma_corrected = std::pow(normalized, gamma) * 255.0;
            double blended = confidence * gamma_corrected + (1.0 - confidence) * i;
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
    double last_luminance_ = 0.0;
};

}  // namespace opticore
