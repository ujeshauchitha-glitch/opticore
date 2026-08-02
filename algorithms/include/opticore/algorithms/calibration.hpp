#pragma once
// opticore/algorithms/calibration.hpp
//
// Roadmap: Year 1, Phase 7 — Optical Calibration module (v1).
//
// Two corrections a raw sensor frame typically needs before any estimation
// or vision code should touch it:
//   1. Black-level subtraction: sensors rarely report true 0 for "no light".
//   2. Gray-world white balance: assumes the average scene reflectance is
//      neutral gray, and rescales channels so their means agree.

#include <algorithm>
#include <array>
#include <cstdint>

#include "opticore/image.hpp"
#include "opticore/stage.hpp"

namespace opticore {

class OpticalCalibration : public CompensationStage {
public:
    // black_level: per-channel sensor floor to subtract before white balance.
    // enable_white_balance: toggle the gray-world correction.
    explicit OpticalCalibration(uint8_t black_level = 2, bool enable_white_balance = true)
        : black_level_(black_level), enable_white_balance_(enable_white_balance) {}

    const char* name() const override { return "OpticalCalibration"; }

    void apply(Image& frame, double /*signal_confidence*/) override {
        if (frame.empty()) return;
        subtract_black_level(frame);
        if (enable_white_balance_) {
            gray_world_white_balance(frame);
        }
    }

private:
    void subtract_black_level(Image& frame) {
        for (int y = 0; y < frame.height(); ++y) {
            for (int x = 0; x < frame.width(); ++x) {
                for (int c = 0; c < frame.channels(); ++c) {
                    uint8_t& v = frame.at(x, y, c);
                    v = (v > black_level_) ? static_cast<uint8_t>(v - black_level_) : 0;
                }
            }
        }
    }

    void gray_world_white_balance(Image& frame) {
        const int channels = frame.channels();
        if (channels < 3) return;  // gray-world assumption needs color channels

        std::array<double, 3> sum{0.0, 0.0, 0.0};
        const size_t pixel_count = static_cast<size_t>(frame.width()) * frame.height();

        for (int y = 0; y < frame.height(); ++y) {
            for (int x = 0; x < frame.width(); ++x) {
                for (int c = 0; c < 3; ++c) {
                    sum[c] += frame.at(x, y, c);
                }
            }
        }

        std::array<double, 3> mean{sum[0] / pixel_count, sum[1] / pixel_count, sum[2] / pixel_count};
        double gray = (mean[0] + mean[1] + mean[2]) / 3.0;
        if (gray < 1e-6) return;  // avoid divide-by-zero on a black frame

        std::array<double, 3> gain{gray / std::max(mean[0], 1.0),
                                    gray / std::max(mean[1], 1.0),
                                    gray / std::max(mean[2], 1.0)};

        for (int y = 0; y < frame.height(); ++y) {
            for (int x = 0; x < frame.width(); ++x) {
                for (int c = 0; c < 3; ++c) {
                    double corrected = frame.at(x, y, c) * gain[c];
                    frame.at(x, y, c) = static_cast<uint8_t>(
                        std::clamp(corrected, 0.0, 255.0));
                }
            }
        }
    }

    uint8_t black_level_;
    bool enable_white_balance_;
};

}  // namespace opticore
