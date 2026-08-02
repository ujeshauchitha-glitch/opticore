#pragma once
// opticore/algorithms/spectral_normalization.hpp
//
// Roadmap: Year 2, Phase 12 — Spectral Normalization module.
//
// Distinct from OpticalCalibration's gray-world white balance:
//   - Gray-world is content-adaptive -- it guesses the illuminant from
//     THIS frame's average color, and can be wrong (see the flashlight
//     scene finding: it treats real colored lighting as an error).
//   - Spectral normalization is a fixed, per-sensor color-correction
//     matrix (CCM) -- the kind a camera vendor characterizes once against
//     a reference color target, independent of scene content. It corrects
//     systematic channel crosstalk (e.g. the R filter passing a bit of
//     green light) that gray-world can't distinguish from real color.
//
// Default is the identity matrix (no-op) since we don't have a real
// per-sensor calibration; the point of this module is to have somewhere
// principled to put one once you calibrate an actual camera against a
// color checker.

#include <algorithm>
#include <array>
#include <cstdint>

#include "opticore/image.hpp"
#include "opticore/stage.hpp"

namespace opticore {

inline bool operator==(const std::array<std::array<double, 3>, 3>& a,
                        const std::array<std::array<double, 3>, 3>& b) {
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            if (a[i][j] != b[i][j]) return false;
    return true;
}

class SpectralNormalization : public CompensationStage {
public:
    using Matrix3x3 = std::array<std::array<double, 3>, 3>;

    static Matrix3x3 identity() {
        return {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    }

    // matrix: 3x3 color correction matrix, row-major, applied as
    //   [R']   [m00 m01 m02] [R]
    //   [G'] = [m10 m11 m12] [G]
    //   [B']   [m20 m21 m22] [B]
    // Defaults to identity (no-op) -- pass a real calibrated matrix once
    // you have one for the target sensor.
    explicit SpectralNormalization(Matrix3x3 matrix = identity())
        : matrix_(matrix) {}

    const char* name() const override { return "SpectralNormalization"; }

    void apply(Image& frame, double /*signal_confidence*/) override {
        if (frame.empty() || frame.channels() < 3) return;
        if (matrix_ == identity()) return;  // no-op fast path

        for (int y = 0; y < frame.height(); ++y) {
            for (int x = 0; x < frame.width(); ++x) {
                double r = frame.at(x, y, 0);
                double g = frame.at(x, y, 1);
                double b = frame.at(x, y, 2);

                double out_r = matrix_[0][0] * r + matrix_[0][1] * g + matrix_[0][2] * b;
                double out_g = matrix_[1][0] * r + matrix_[1][1] * g + matrix_[1][2] * b;
                double out_b = matrix_[2][0] * r + matrix_[2][1] * g + matrix_[2][2] * b;

                frame.at(x, y, 0) = static_cast<uint8_t>(std::clamp(out_r, 0.0, 255.0));
                frame.at(x, y, 1) = static_cast<uint8_t>(std::clamp(out_g, 0.0, 255.0));
                frame.at(x, y, 2) = static_cast<uint8_t>(std::clamp(out_b, 0.0, 255.0));
            }
        }
    }

private:
    Matrix3x3 matrix_;
};

}  // namespace opticore
