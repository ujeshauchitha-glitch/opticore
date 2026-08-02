// examples/demo.cpp
//
// Generates a synthetic "degraded" frame (dark + blue color cast, standing
// in for low-light + bad reflectance from slide 3), runs it through the
// three-line OptiCore pipeline from the deck, and writes both frames to
// disk as PPMs so the correction is visible.

#include <algorithm>
#include <iostream>
#include <memory>

#include "opticore/algorithms/calibration.hpp"
#include "opticore/algorithms/illumination_estimation.hpp"
#include "opticore/algorithms/reflectance_estimation.hpp"
#include "opticore/compensator.hpp"
#include "opticore/image.hpp"

opticore::Image make_synthetic_degraded_frame(int w, int h) {
    opticore::Image img(w, h, 3);
    // Dark, blue-cast scene (calibration's target) with TWO overlaid
    // patterns: a strong diagonal lighting gradient (uneven illumination --
    // what reflectance estimation targets) and a checkerboard "material"
    // pattern that should survive both corrections as real surface detail.
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            double grad = static_cast<double>(x + y) / (w + h);       // 0..1, diagonal
            double stripe = (((x / 20) + (y / 20)) % 2 == 0) ? 12.0 : -12.0;

            double r = 20 + grad * 60 + stripe;
            double g = 25 + grad * 60 + stripe;
            double b = 55 + grad * 70 + stripe;  // blue cast on top

            img.at(x, y, 0) = static_cast<uint8_t>(std::clamp(r, 0.0, 255.0));
            img.at(x, y, 1) = static_cast<uint8_t>(std::clamp(g, 0.0, 255.0));
            img.at(x, y, 2) = static_cast<uint8_t>(std::clamp(b, 0.0, 255.0));
        }
    }
    return img;
}

int main() {
    using namespace opticore;

    Image raw = make_synthetic_degraded_frame(320, 240);
    raw.save_ppm("raw_frame.ppm");

    // --- The pipeline: calibrate -> flatten uneven lighting -> fix global exposure ---
    Compensator compensator;
    compensator.add_stage(std::make_unique<OpticalCalibration>());
    compensator.add_stage(std::make_unique<ReflectanceEstimation>());
    compensator.add_stage(std::make_unique<IlluminationEstimation>());

    Image corrected = compensator.process(raw);
    corrected.save_ppm("corrected_frame.ppm");
    // --- end pipeline ---

    std::cout << "OptiCore demo\n";
    std::cout << "  stages run:      " << compensator.stage_count() << "\n";
    std::cout << "  raw_frame.ppm        -> before compensation\n";
    std::cout << "  corrected_frame.ppm  -> after compensation\n";
    return 0;
}
