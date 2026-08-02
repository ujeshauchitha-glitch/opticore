#pragma once
// opticore/algorithms/low_light_enhancement.hpp
//
// Roadmap: Year 2, Phase 14 — Low-Light Enhancement module.
//
// Per the literature survey (§3): brightening a dark sensor frame
// (AdaptiveExposure, IlluminationEstimation) amplifies its noise right
// along with the signal -- real low-light enhancement methods pair
// brightening with denoising for exactly this reason. Nothing built so
// far does that; this module is that missing piece.
//
// v1, heuristic bilateral-style filter: smooths pixels using both spatial
// AND intensity-difference weighting, so it denoises flat noisy regions
// without smearing real edges (a plain blur would do the latter). Strength
// scales with how dark the frame is -- a bright, clean frame gets left
// alone; a dark, noisy one gets denoised harder, since that's where
// amplified noise actually shows up.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "opticore/image.hpp"
#include "opticore/stage.hpp"

namespace opticore {

class LowLightEnhancement : public CompensationStage {
public:
    // radius: filter window radius in pixels (window is (2*radius+1)^2).
    //   Small on purpose -- this is O(w*h*window) per channel.
    // sigma_range: how different two pixel values can be and still be
    //   averaged together. Smaller = more edge-preserving, less denoising.
    // max_strength: denoising strength applied at full darkness (0-1).
    //   Actual strength also scales down as the frame gets brighter --
    //   see apply().
    explicit LowLightEnhancement(int radius = 2, double sigma_range = 25.0,
                                  double max_strength = 0.8)
        : radius_(radius), sigma_range_(sigma_range), max_strength_(max_strength) {}

    const char* name() const override { return "LowLightEnhancement"; }

    void apply(Image& frame, double signal_confidence) override {
        if (frame.empty() || signal_confidence <= 0.0) return;

        double mean = estimate_luminance(frame);
        // Darker frame -> more denoising. A frame already at/above mid-gray
        // gets ~0 strength (nothing to do -- noise isn't the problem there).
        double darkness_factor = std::clamp(1.0 - mean / 128.0, 0.0, 1.0);
        double strength = max_strength_ * darkness_factor * signal_confidence;
        if (strength <= 0.01) return;

        const int w = frame.width();
        const int h = frame.height();
        for (int c = 0; c < frame.channels(); ++c) {
            std::vector<double> channel(static_cast<size_t>(w) * h);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    channel[static_cast<size_t>(y) * w + x] = frame.at(x, y, c);

            bilateral_denoise(frame, channel, w, h, c, strength);
        }
    }

private:
    double estimate_luminance(const Image& frame) const {
        double sum = 0.0;
        const int channels = frame.channels();
        const size_t n = static_cast<size_t>(frame.width()) * frame.height();
        for (int y = 0; y < frame.height(); ++y)
            for (int x = 0; x < frame.width(); ++x)
                sum += (channels >= 3)
                    ? 0.299 * frame.at(x, y, 0) + 0.587 * frame.at(x, y, 1) + 0.114 * frame.at(x, y, 2)
                    : frame.at(x, y, 0);
        return sum / n;
    }

    void bilateral_denoise(Image& frame, const std::vector<double>& channel,
                            int w, int h, int c, double strength) const {
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                double center = channel[static_cast<size_t>(y) * w + x];
                double weighted_sum = 0.0, weight_total = 0.0;

                for (int dy = -radius_; dy <= radius_; ++dy) {
                    int ny = std::clamp(y + dy, 0, h - 1);
                    for (int dx = -radius_; dx <= radius_; ++dx) {
                        int nx = std::clamp(x + dx, 0, w - 1);
                        double neighbor = channel[static_cast<size_t>(ny) * w + nx];
                        double diff = neighbor - center;
                        double range_weight = std::exp(-(diff * diff) / (2.0 * sigma_range_ * sigma_range_));
                        weighted_sum += neighbor * range_weight;
                        weight_total += range_weight;
                    }
                }

                double denoised = (weight_total > 1e-6) ? weighted_sum / weight_total : center;
                double blended = strength * denoised + (1.0 - strength) * center;
                frame.at(x, y, c) = static_cast<uint8_t>(std::clamp(blended, 0.0, 255.0));
            }
        }
    }

    int radius_;
    double sigma_range_;
    double max_strength_;
};

}  // namespace opticore
