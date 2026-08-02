#pragma once
// opticore/algorithms/glare_reduction.hpp
//
// Roadmap: Year 2, Phase 13 — Glare Reduction module (v1).
//
// Per the literature survey (§4): specular highlights are a different
// physical phenomenon from general overexposure. Under the dichromatic
// reflection model, observed color = diffuse (the true surface color) +
// specular (a scaled copy of the light source color, usually near-white).
// A specular pixel is therefore BRIGHT and DESATURATED at the same time --
// unlike a genuinely saturated bright color (a red LED, a stop sign),
// which is bright but NOT desaturated. This module detects that specific
// signature and reduces it, leaving real saturated color alone.
//
// v1, heuristic: estimates the specular "white" component as the minimum
// channel value (the shared, achromatic part every channel has in common)
// and subtracts a fraction of it, weighted by how bright+desaturated the
// pixel is. This can only partially recover partially-specular pixels --
// a fully clipped (255,255,255) highlight has no diffuse information left
// to recover, consistent with the clipping finding from real-image testing.

#include <algorithm>
#include <cstdint>

#include "opticore/image.hpp"
#include "opticore/stage.hpp"

namespace opticore {

class GlareReduction : public CompensationStage {
public:
    // intensity_threshold: 0-255. Pixels dimmer than this are never
    //   treated as glare, regardless of saturation -- glare is a bright-
    //   pixel phenomenon.
    // strength: 0 = no correction, 1 = subtract the full estimated
    //   specular component. Partial strength avoids "black holes" where a
    //   highlight used to be.
    explicit GlareReduction(double intensity_threshold = 180.0, double strength = 0.6)
        : intensity_threshold_(intensity_threshold), strength_(strength) {}

    const char* name() const override { return "GlareReduction"; }

    void apply(Image& frame, double signal_confidence) override {
        if (frame.empty() || frame.channels() < 3 || signal_confidence <= 0.0) return;

        for (int y = 0; y < frame.height(); ++y) {
            for (int x = 0; x < frame.width(); ++x) {
                double r = frame.at(x, y, 0), g = frame.at(x, y, 1), b = frame.at(x, y, 2);
                double imax = std::max({r, g, b});
                double imin = std::min({r, g, b});

                if (imax < intensity_threshold_) continue;  // not bright enough to be glare

                double saturation = (imax > 1e-6) ? (imax - imin) / imax : 0.0;
                // Specular weight: high when bright AND desaturated (low saturation).
                // A real saturated bright color (high imax, high saturation) gets
                // weight ~0 here and is left alone.
                double brightness_term = (imax - intensity_threshold_) / (255.0 - intensity_threshold_);
                double specular_weight = std::clamp(brightness_term * (1.0 - saturation), 0.0, 1.0);

                double reduction = specular_weight * strength_ * signal_confidence * imin;
                if (reduction <= 0.0) continue;

                frame.at(x, y, 0) = static_cast<uint8_t>(std::clamp(r - reduction, 0.0, 255.0));
                frame.at(x, y, 1) = static_cast<uint8_t>(std::clamp(g - reduction, 0.0, 255.0));
                frame.at(x, y, 2) = static_cast<uint8_t>(std::clamp(b - reduction, 0.0, 255.0));
            }
        }
    }

private:
    double intensity_threshold_;
    double strength_;
};

}  // namespace opticore
