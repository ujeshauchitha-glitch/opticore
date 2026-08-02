#pragma once
// opticore/algorithms/reflectance_estimation.hpp
//
// Roadmap: Year 1, Phase 9 — Reflectance Estimation module (v1).
//
// IlluminationEstimation (phase 8) corrects *global* brightness — one gamma
// for the whole frame. It can't fix spatially-varying problems: a gradient
// of light across the scene, vignetting, or material/reflectance changes
// across a surface (slide 3: "surface reflectance", "material variation").
//
// This module implements single-scale Retinex (SSR): it estimates a local,
// low-frequency "illumination" component via a large-radius blur, then
// divides it out to recover the underlying reflectance — the part of the
// signal that doesn't change when the lighting does. That's normalized
// back into a displayable frame.
//
// Deliberately dependency-free like the rest of core: the blur is a
// separable box-blur pyramid (repeated box blur approximates Gaussian),
// not an OpenCV call — the real cv::GaussianBlur bridge is Year 2 (phase 15).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "opticore/image.hpp"
#include "opticore/stage.hpp"

namespace opticore {

class ReflectanceEstimation : public CompensationStage {
public:
    // sigma: blur radius (in pixels) used to estimate the local illumination
    //   field. Larger = treats more of the frame as "lighting", smaller =
    //   treats more of it as "reflectance detail". 30-60px is a reasonable
    //   default for VGA-ish frames.
    // strength: 0 = no correction (pass-through), 1 = full Retinex correction.
    //   Partial strength avoids the flat, washed-out look full Retinex can
    //   produce on frames that didn't actually have uneven lighting.
    explicit ReflectanceEstimation(double sigma = 40.0, double strength = 0.7)
        : sigma_(sigma), strength_(strength) {}

    const char* name() const override { return "ReflectanceEstimation"; }

    void apply(Image& frame, double signal_confidence) override {
        if (frame.empty() || strength_ <= 0.0) return;
        double effective_strength = strength_ * signal_confidence;
        if (effective_strength <= 0.0) return;  // pipeline-level: no real signal, skip

        const int w = frame.width();
        const int h = frame.height();
        const int channels = frame.channels();

        // Box-blur radius approximating the requested Gaussian sigma.
        // Three passes of box blur is a standard Gaussian approximation.
        int radius = std::max(1, static_cast<int>(sigma_ * 0.6));

        for (int c = 0; c < channels; ++c) {
            std::vector<double> channel(static_cast<size_t>(w) * h);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    channel[static_cast<size_t>(y) * w + x] = frame.at(x, y, c);

            std::vector<double> illumination = channel;
            box_blur_pass(illumination, w, h, radius);
            box_blur_pass(illumination, w, h, radius);
            box_blur_pass(illumination, w, h, radius);

            apply_retinex(frame, channel, illumination, w, h, c, effective_strength);
        }
    }

private:
    // Separable box blur, in place, on a flattened w*h buffer. Uses
    // border-replicate padding so the window size stays constant at the
    // edges -- without this, a shrinking edge window biases the estimated
    // illumination toward the frame border and under-corrects gradients
    // that run edge-to-edge (exactly the case this module targets).
    void box_blur_pass(std::vector<double>& buf, int w, int h, int radius) const {
        std::vector<double> tmp(buf.size());
        const int window = 2 * radius + 1;

        // Horizontal pass.
        std::vector<double> row_padded(w + 2 * radius);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < radius; ++x) row_padded[x] = buf[y * w + 0];
            for (int x = 0; x < w; ++x) row_padded[radius + x] = buf[y * w + x];
            for (int x = 0; x < radius; ++x) row_padded[radius + w + x] = buf[y * w + (w - 1)];

            double running = 0.0;
            for (int i = 0; i < window; ++i) running += row_padded[i];
            for (int x = 0; x < w; ++x) {
                tmp[y * w + x] = running / window;
                if (x + window < static_cast<int>(row_padded.size())) {
                    running += row_padded[x + window] - row_padded[x];
                }
            }
        }

        // Vertical pass.
        std::vector<double> col_padded(h + 2 * radius);
        for (int x = 0; x < w; ++x) {
            for (int y = 0; y < radius; ++y) col_padded[y] = tmp[0 * w + x];
            for (int y = 0; y < h; ++y) col_padded[radius + y] = tmp[y * w + x];
            for (int y = 0; y < radius; ++y) col_padded[radius + h + y] = tmp[(h - 1) * w + x];

            double running = 0.0;
            for (int i = 0; i < window; ++i) running += col_padded[i];
            for (int y = 0; y < h; ++y) {
                buf[y * w + x] = running / window;
                if (y + window < static_cast<int>(col_padded.size())) {
                    running += col_padded[y + window] - col_padded[y];
                }
            }
        }
    }

    void apply_retinex(Image& frame, const std::vector<double>& original,
                        const std::vector<double>& illumination,
                        int w, int h, int c, double effective_strength) const {
        constexpr double eps = 1.0;  // avoid divide-by-zero

        // Ratio correction: scale each pixel by (mean illumination / local
        // illumination), which only changes pixels where the local lighting
        // actually differs from the frame's average. Naturally a no-op when
        // illumination is already uniform -- unlike a min/max contrast
        // stretch, which rescales the whole frame regardless of whether it
        // needed it (that was the bug: it altered already-well-lit frames).
        double mean_illum = 0.0;
        for (double v : illumination) mean_illum += v;
        mean_illum /= illumination.size();

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                size_t i = static_cast<size_t>(y) * w + x;
                double ratio = (mean_illum + eps) / (illumination[i] + eps);
                double corrected = original[i] * ratio;
                double blended = effective_strength * corrected + (1.0 - effective_strength) * original[i];
                frame.at(x, y, c) = static_cast<uint8_t>(std::clamp(blended, 0.0, 255.0));
            }
        }
    }

    double sigma_;
    double strength_;
};

}  // namespace opticore
