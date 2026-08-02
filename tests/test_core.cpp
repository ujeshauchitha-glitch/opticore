// tests/test_core.cpp
//
// Lightweight assert-based tests — no external test framework dependency,
// consistent with the core library's zero-heavyweight-dependency goal.

#include <cassert>
#include <iostream>
#include <memory>

#include "opticore/algorithms/adaptive_exposure.hpp"
#include "opticore/algorithms/calibration.hpp"
#include "opticore/algorithms/glare_reduction.hpp"
#include "opticore/algorithms/illumination_estimation.hpp"
#include "opticore/algorithms/low_light_enhancement.hpp"
#include "opticore/algorithms/reflectance_estimation.hpp"
#include "opticore/algorithms/spectral_normalization.hpp"
#include "opticore/compensator.hpp"
#include "opticore/image.hpp"
#include "opticore/signal.hpp"

using namespace opticore;

void test_image_roundtrip_ppm() {
    Image img(4, 3, 3);
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 4; ++x)
            for (int c = 0; c < 3; ++c)
                img.at(x, y, c) = static_cast<uint8_t>((x + y + c) * 10);

    img.save_ppm("/tmp/test_roundtrip.ppm");
    Image loaded = Image::load_ppm("/tmp/test_roundtrip.ppm");

    assert(loaded.width() == 4);
    assert(loaded.height() == 3);
    assert(loaded.channels() == 3);
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 4; ++x)
            for (int c = 0; c < 3; ++c)
                assert(loaded.at(x, y, c) == img.at(x, y, c));

    std::cout << "[PASS] test_image_roundtrip_ppm\n";
}

void test_black_level_subtracted() {
    Image img(2, 2, 3);
    for (size_t i = 0; i < img.size(); ++i) img.data()[i] = 5;

    OpticalCalibration calib(/*black_level=*/2, /*enable_white_balance=*/false);
    calib.apply(img, 1.0);

    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x)
            for (int c = 0; c < 3; ++c)
                assert(img.at(x, y, c) == 3);  // 5 - 2

    std::cout << "[PASS] test_black_level_subtracted\n";
}

void test_black_level_floor_at_zero() {
    Image img(1, 1, 3);
    img.at(0, 0, 0) = 1;

    OpticalCalibration calib(/*black_level=*/5, /*enable_white_balance=*/false);
    calib.apply(img, 1.0);

    assert(img.at(0, 0, 0) == 0);  // must clamp, not underflow
    std::cout << "[PASS] test_black_level_floor_at_zero\n";
}

void test_gray_world_balances_channel_means() {
    Image img(10, 10, 3);
    // Strong blue cast: B much brighter than R and G.
    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x < 10; ++x) {
            img.at(x, y, 0) = 40;
            img.at(x, y, 1) = 40;
            img.at(x, y, 2) = 160;
        }
    }

    OpticalCalibration calib(/*black_level=*/0, /*enable_white_balance=*/true);
    calib.apply(img, 1.0);

    // After gray-world correction, channel means should be much closer.
    double r = img.at(0, 0, 0), g = img.at(0, 0, 1), b = img.at(0, 0, 2);
    double spread = std::max({r, g, b}) - std::min({r, g, b});
    assert(spread < 5.0);  // was 120 before correction

    std::cout << "[PASS] test_gray_world_balances_channel_means\n";
}

void test_illumination_estimation_brightens_dark_frame_with_real_detail() {
    // A dark frame, but with real structure (checkerboard) -- stddev well
    // above the noise-floor guard, so full correction should still apply.
    Image img(16, 16, 3);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            uint8_t v = ((x / 4 + y / 4) % 2 == 0) ? 5 : 60;  // dark, but real contrast (stddev ~27)
            for (int c = 0; c < 3; ++c) img.at(x, y, c) = v;
        }

    IlluminationEstimation est(/*target_mean=*/128.0);
    double confidence = estimate_signal_confidence(img);
    est.apply(img, confidence);

    assert(confidence > 0.9);  // real detail -> full correction applied
    double mean_after = 0.0;
    for (size_t i = 0; i < img.size(); ++i) mean_after += img.data()[i];
    mean_after /= img.size();
    assert(mean_after > 100.0);  // frame overall should be brightened toward target

    std::cout << "[PASS] test_illumination_estimation_brightens_dark_frame_with_real_detail\n";
}

void test_illumination_estimation_skips_flat_noise_floor() {
    // A perfectly flat dark frame -- stddev is 0, indistinguishable from a
    // sensor noise floor with no real content. This should NOT get
    // amplified into gray fog; confidence should be ~0 and pixels should
    // stay close to their original (dark) value.
    Image img(8, 8, 3);
    for (size_t i = 0; i < img.size(); ++i) img.data()[i] = 4;  // flat, near-black

    IlluminationEstimation est(/*target_mean=*/128.0);
    double confidence = estimate_signal_confidence(img);
    est.apply(img, confidence);

    assert(confidence < 0.1);
    assert(img.at(0, 0, 0) < 15);  // should NOT have been pulled up toward 128

    std::cout << "[PASS] test_illumination_estimation_skips_flat_noise_floor\n";
}

void test_reflectance_estimation_flattens_lighting_gradient() {
    // Synthetic scene: a low-frequency left-to-right lighting gradient
    // (illumination) with a high-frequency 10px checkerboard stripe pattern
    // on top (reflectance/material detail). A good Retinex separation
    // should suppress the gradient far more than it suppresses the stripes.
    const int w = 100, h = 40;
    Image img(w, h, 3);
    auto pixel_value = [&](int x) {
        double gradient = 40.0 + (200.0 - 40.0) * (static_cast<double>(x) / w);
        double stripe = ((x / 10) % 2 == 0) ? 20.0 : -20.0;
        return std::clamp(gradient + stripe, 0.0, 255.0);
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < 3; ++c)
                img.at(x, y, c) = static_cast<uint8_t>(pixel_value(x));

    // Measure gradient strength before: mean of first 10 cols vs last 10 cols.
    auto column_band_mean = [&](const Image& im, int x_start, int x_end) {
        double sum = 0.0;
        int n = 0;
        for (int y = 0; y < h; ++y)
            for (int x = x_start; x < x_end; ++x) {
                sum += im.at(x, y, 0);
                ++n;
            }
        return sum / n;
    };

    double before_gap = column_band_mean(img, 90, 100) - column_band_mean(img, 0, 10);

    ReflectanceEstimation refl(/*sigma=*/40.0, /*strength=*/0.9);
    Image corrected = img;
    refl.apply(corrected, estimate_signal_confidence(img));

    double after_gap = column_band_mean(corrected, 90, 100) - column_band_mean(corrected, 0, 10);

    // The left-to-right gradient gap should shrink substantially.
    assert(std::abs(after_gap) < std::abs(before_gap) * 0.5);

    // But local stripe contrast (adjacent 10px blocks) should still be present
    // -- Retinex should preserve high-frequency detail, not just darken everything.
    double stripe_a = column_band_mean(corrected, 40, 50);
    double stripe_b = column_band_mean(corrected, 50, 60);
    assert(std::abs(stripe_a - stripe_b) > 5.0);

    std::cout << "[PASS] test_reflectance_estimation_flattens_lighting_gradient"
              << " (gap " << before_gap << " -> " << after_gap << ")\n";
}

void test_glare_reduction_dims_white_highlight() {
    Image img(2, 2, 3);
    for (int i = 0; i < 4; ++i) {
        img.at(i % 2, i / 2, 0) = 255;
        img.at(i % 2, i / 2, 1) = 255;
        img.at(i % 2, i / 2, 2) = 255;  // pure white specular highlight
    }

    GlareReduction glare;
    glare.apply(img, /*signal_confidence=*/1.0);

    assert(img.at(0, 0, 0) < 255);  // should be dimmed, not left blown-out white
    std::cout << "[PASS] test_glare_reduction_dims_white_highlight\n";
}

void test_glare_reduction_leaves_saturated_bright_color_alone() {
    Image img(2, 2, 3);
    for (int i = 0; i < 4; ++i) {
        img.at(i % 2, i / 2, 0) = 240;  // bright, but genuinely red -- not glare
        img.at(i % 2, i / 2, 1) = 20;
        img.at(i % 2, i / 2, 2) = 20;
    }

    GlareReduction glare;
    glare.apply(img, /*signal_confidence=*/1.0);

    // High saturation -> specular_weight ~0 -> should stay essentially unchanged.
    assert(img.at(0, 0, 0) > 230);
    std::cout << "[PASS] test_glare_reduction_leaves_saturated_bright_color_alone\n";
}

void test_glare_reduction_ignores_dim_pixels() {
    Image img(2, 2, 3);
    for (int i = 0; i < 4; ++i) {
        img.at(i % 2, i / 2, 0) = 60;
        img.at(i % 2, i / 2, 1) = 60;
        img.at(i % 2, i / 2, 2) = 60;  // dim and desaturated, but below intensity_threshold
    }

    GlareReduction glare;
    glare.apply(img, /*signal_confidence=*/1.0);

    assert(img.at(0, 0, 0) == 60);  // untouched -- glare requires brightness, not just low saturation
    std::cout << "[PASS] test_glare_reduction_ignores_dim_pixels\n";
}

void test_low_light_enhancement_reduces_noise_in_dark_frame() {
    // Dark base value (~20) with random per-pixel noise -- the scenario
    // where amplification (AdaptiveExposure) would otherwise blow noise up.
    Image img(24, 24, 3);
    unsigned seed = 42;
    auto next_rand = [&]() { seed = seed * 1103515245 + 12345; return static_cast<int>((seed / 65536) % 21) - 10; };
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 24; ++x) {
            uint8_t v = static_cast<uint8_t>(std::clamp(20 + static_cast<int>(next_rand()), 0, 255));
            for (int c = 0; c < 3; ++c) img.at(x, y, c) = v;
        }

    auto pixel_stddev = [&](const Image& im) {
        double sum = 0.0, n = im.size();
        for (size_t i = 0; i < im.size(); ++i) sum += im.data()[i];
        double mean = sum / n;
        double var = 0.0;
        for (size_t i = 0; i < im.size(); ++i) var += (im.data()[i] - mean) * (im.data()[i] - mean);
        return std::sqrt(var / n);
    };

    double before_stddev = pixel_stddev(img);

    LowLightEnhancement denoise;
    denoise.apply(img, /*signal_confidence=*/1.0);

    double after_stddev = pixel_stddev(img);
    assert(after_stddev < before_stddev * 0.7);  // meaningfully less noisy

    std::cout << "[PASS] test_low_light_enhancement_reduces_noise_in_dark_frame"
              << " (stddev " << before_stddev << " -> " << after_stddev << ")\n";
}

void test_low_light_enhancement_preserves_real_edges() {
    // A hard step edge (dark left half, less-dark right half), both sides
    // noisy. Denoising should smooth the noise without erasing the edge.
    Image img(20, 20, 3);
    unsigned seed = 7;
    auto next_rand = [&]() { seed = seed * 1103515245 + 12345; return static_cast<int>((seed / 65536) % 11) - 5; };
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 20; ++x) {
            int base = (x < 10) ? 15 : 60;  // clear step edge
            uint8_t v = static_cast<uint8_t>(std::clamp(base + static_cast<int>(next_rand()), 0, 255));
            for (int c = 0; c < 3; ++c) img.at(x, y, c) = v;
        }

    LowLightEnhancement denoise;
    denoise.apply(img, /*signal_confidence=*/1.0);

    double left = 0, right = 0;
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 5; ++x) left += img.at(x, y, 0);
        for (int x = 15; x < 20; ++x) right += img.at(x, y, 0);
    }
    left /= (20 * 5);
    right /= (20 * 5);
    assert(right - left > 30.0);  // step edge still clearly present

    std::cout << "[PASS] test_low_light_enhancement_preserves_real_edges (left=" << left << " right=" << right << ")\n";
}

void test_low_light_enhancement_leaves_bright_frame_alone() {
    Image img(8, 8, 3);
    for (size_t i = 0; i < img.size(); ++i) img.data()[i] = 200;  // already bright

    Image before = img;
    LowLightEnhancement denoise;
    denoise.apply(img, /*signal_confidence=*/1.0);

    assert(img.at(0, 0, 0) == before.at(0, 0, 0));  // darkness_factor ~0 -> no-op
    std::cout << "[PASS] test_low_light_enhancement_leaves_bright_frame_alone\n";
}

void test_spectral_normalization_identity_is_noop() {
    Image img(4, 4, 3);
    for (size_t i = 0; i < img.size(); ++i) img.data()[i] = static_cast<uint8_t>(i % 200 + 20);

    Image before = img;
    SpectralNormalization norm;  // defaults to identity
    norm.apply(img, 1.0);

    for (size_t i = 0; i < img.size(); ++i) assert(img.data()[i] == before.data()[i]);
    std::cout << "[PASS] test_spectral_normalization_identity_is_noop\n";
}

void test_spectral_normalization_applies_matrix() {
    Image img(2, 2, 3);
    for (int i = 0; i < 4; ++i) {
        img.at(i % 2, i / 2, 0) = 100;
        img.at(i % 2, i / 2, 1) = 50;
        img.at(i % 2, i / 2, 2) = 0;
    }

    // Matrix that swaps R and G, zeroes B.
    SpectralNormalization::Matrix3x3 swap_rg = {{{0, 1, 0}, {1, 0, 0}, {0, 0, 0}}};
    SpectralNormalization norm(swap_rg);
    norm.apply(img, 1.0);

    assert(img.at(0, 0, 0) == 50);   // new R = old G
    assert(img.at(0, 0, 1) == 100);  // new G = old R
    assert(img.at(0, 0, 2) == 0);    // new B = 0

    std::cout << "[PASS] test_spectral_normalization_applies_matrix\n";
}

void test_adaptive_exposure_corrects_beyond_gamma_clamp_limit() {
    // Same scenario that exposed IlluminationEstimation's gamma-clamp gap:
    // a very dark real scene (mean ~8) with real detail. Gamma clamped to
    // 0.3 under-corrected this to ~63; linear gain, capped at max_gain
    // instead of a gamma exponent, should get much closer to target.
    Image img(16, 16, 3);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            uint8_t v = ((x / 4 + y / 4) % 2 == 0) ? 4 : 12;  // mean ~8, real contrast
            for (int c = 0; c < 3; ++c) img.at(x, y, c) = v;
        }

    AdaptiveExposure exposure(/*target_mean=*/128.0, /*max_gain=*/20.0);
    exposure.apply(img, /*signal_confidence=*/1.0);

    double mean_after = 0.0;
    for (size_t i = 0; i < img.size(); ++i) mean_after += img.data()[i];
    mean_after /= img.size();
    assert(mean_after > 100.0);  // much closer to target than gamma clamp achieved (~63)

    std::cout << "[PASS] test_adaptive_exposure_corrects_beyond_gamma_clamp_limit (mean=" << mean_after << ")\n";
}

void test_adaptive_exposure_respects_max_gain_cap() {
    Image img(4, 4, 3);
    for (size_t i = 0; i < img.size(); ++i) img.data()[i] = 2;  // extremely dark

    AdaptiveExposure exposure(/*target_mean=*/128.0, /*max_gain=*/4.0);
    exposure.apply(img, /*signal_confidence=*/1.0);

    // Gain should be capped at 4.0, not the ~64x raw ratio (128/2) that
    // would otherwise be requested -- so output should be well below target.
    assert(exposure.last_gain() <= 4.0 + 1e-6);
    assert(img.at(0, 0, 0) <= 2 * 4 + 1);  // roughly 2*4=8, not pulled to 128

    std::cout << "[PASS] test_adaptive_exposure_respects_max_gain_cap\n";
}

void test_adaptive_exposure_does_no_harm_on_good_frame() {
    Image img(4, 4, 3);
    for (size_t i = 0; i < img.size(); ++i) img.data()[i] = 130;  // already near target

    AdaptiveExposure exposure(/*target_mean=*/128.0);
    exposure.apply(img, /*signal_confidence=*/1.0);

    assert(std::abs(static_cast<int>(img.at(0, 0, 0)) - 130) < 10);

    std::cout << "[PASS] test_adaptive_exposure_does_no_harm_on_good_frame\n";
}

void test_pipeline_does_not_harm_already_good_frame() {
    // A frame that's already well-exposed and color-balanced with real
    // detail should come out close to unchanged. A compensator that
    // "fixes" scenes that were never broken is a net negative.
    Image img(16, 16, 3);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            uint8_t v = ((x / 4 + y / 4) % 2 == 0) ? 110 : 145;  // balanced, real contrast
            for (int c = 0; c < 3; ++c) img.at(x, y, c) = v;
        }

    Compensator compensator;
    compensator.add_stage(std::make_unique<OpticalCalibration>());
    compensator.add_stage(std::make_unique<ReflectanceEstimation>());
    compensator.add_stage(std::make_unique<IlluminationEstimation>());

    Image out = compensator.process(img);

    double max_diff = 0.0;
    for (size_t i = 0; i < img.size(); ++i) {
        max_diff = std::max(max_diff, std::abs(static_cast<double>(out.data()[i]) - img.data()[i]));
    }
    assert(max_diff < 20.0);  // should stay close to original, not get reworked

    std::cout << "[PASS] test_pipeline_does_not_harm_already_good_frame (max_diff=" << max_diff << ")\n";
}

void test_full_pipeline_runs_end_to_end() {
    Image img(16, 16, 3);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            img.at(x, y, 0) = 30;
            img.at(x, y, 1) = 35;
            img.at(x, y, 2) = 70;
        }

    Compensator compensator;
    compensator.add_stage(std::make_unique<OpticalCalibration>());
    compensator.add_stage(std::make_unique<ReflectanceEstimation>());
    compensator.add_stage(std::make_unique<IlluminationEstimation>());

    Image out = compensator.process(img);
    assert(out.width() == img.width());
    assert(out.height() == img.height());
    assert(compensator.stage_count() == 3);

    std::cout << "[PASS] test_full_pipeline_runs_end_to_end\n";
}

int main() {
    test_image_roundtrip_ppm();
    test_black_level_subtracted();
    test_black_level_floor_at_zero();
    test_gray_world_balances_channel_means();
    test_illumination_estimation_brightens_dark_frame_with_real_detail();
    test_illumination_estimation_skips_flat_noise_floor();
    test_reflectance_estimation_flattens_lighting_gradient();
    test_glare_reduction_dims_white_highlight();
    test_glare_reduction_leaves_saturated_bright_color_alone();
    test_glare_reduction_ignores_dim_pixels();
    test_low_light_enhancement_reduces_noise_in_dark_frame();
    test_low_light_enhancement_preserves_real_edges();
    test_low_light_enhancement_leaves_bright_frame_alone();
    test_pipeline_does_not_harm_already_good_frame();
    test_spectral_normalization_identity_is_noop();
    test_spectral_normalization_applies_matrix();
    test_adaptive_exposure_corrects_beyond_gamma_clamp_limit();
    test_adaptive_exposure_respects_max_gain_cap();
    test_adaptive_exposure_does_no_harm_on_good_frame();
    test_full_pipeline_runs_end_to_end();
    std::cout << "\nAll tests passed.\n";
    return 0;
}
