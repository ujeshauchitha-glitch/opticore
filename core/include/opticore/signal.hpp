#pragma once
// opticore/signal.hpp
//
// Shared "is there real signal here, or just sensor noise floor" check.
// Computed ONCE by Compensator from the original incoming frame, then
// passed to every stage -- not recomputed after each stage, since earlier
// stages (e.g. ReflectanceEstimation flattening a strong local light
// source) can legitimately change a frame's contrast in ways that would
// fool a stage-local noise check into under- or over-correcting.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "opticore/image.hpp"

namespace opticore {

// Returns 0 (treat as noise floor, skip/limit correction) to 1 (real
// detail, correct in full), ramped linearly between the two stddev
// thresholds. Defaults based on real test frames: a genuinely-flat
// near-black frame measured stddev ~3; every real dark scene with actual
// content (faces, edges, texture) measured stddev 20+ even in near-total
// darkness.
inline double estimate_signal_confidence(const Image& frame,
                                          double no_signal_stddev = 6.0,
                                          double full_signal_stddev = 15.0) {
    if (frame.empty()) return 0.0;

    const int channels = frame.channels();
    const size_t pixel_count = static_cast<size_t>(frame.width()) * frame.height();

    double sum = 0.0;
    for (int y = 0; y < frame.height(); ++y) {
        for (int x = 0; x < frame.width(); ++x) {
            if (channels >= 3) {
                sum += 0.299 * frame.at(x, y, 0) + 0.587 * frame.at(x, y, 1) + 0.114 * frame.at(x, y, 2);
            } else {
                sum += frame.at(x, y, 0);
            }
        }
    }
    double mean = sum / pixel_count;

    double var_sum = 0.0;
    for (int y = 0; y < frame.height(); ++y) {
        for (int x = 0; x < frame.width(); ++x) {
            double l = (channels >= 3)
                ? 0.299 * frame.at(x, y, 0) + 0.587 * frame.at(x, y, 1) + 0.114 * frame.at(x, y, 2)
                : frame.at(x, y, 0);
            var_sum += (l - mean) * (l - mean);
        }
    }
    double stddev = std::sqrt(var_sum / pixel_count);

    double range = std::max(full_signal_stddev - no_signal_stddev, 1e-6);
    return std::clamp((stddev - no_signal_stddev) / range, 0.0, 1.0);
}

}  // namespace opticore
