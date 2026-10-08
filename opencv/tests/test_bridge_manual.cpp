// opencv/tests/test_bridge_manual.cpp
//
// Run this on YOUR machine (needs real OpenCV) to verify bridge.hpp
// actually works -- it was written but never compiled in the sandbox
// this project was built in.
//
// Build:
//   g++ -std=c++17 `pkg-config --cflags --libs opencv4` \
//       -I../../core/include -I../include \
//       test_bridge_manual.cpp -o test_bridge_manual
// Run:
//   ./test_bridge_manual
//
// What it checks:
//   1. Numeric round-trip: opticore::Image -> cv::Mat -> opticore::Image
//      preserves exact pixel values (catches size/stride bugs).
//   2. Channel order: creates three solid-color patches (pure red, green,
//      blue, in OptiCore's RGB convention), writes them out as a real PNG
//      via OpenCV. OPEN test_bridge_colors.png AFTER RUNNING THIS -- if
//      the left patch looks BLUE instead of RED, the BGR<->RGB swap in
//      bridge.hpp is backwards. This is the single most important check;
//      a numeric assert can't catch "looks wrong to a human," and channel
//      swaps are exactly the kind of bug that's obvious by eye but easy
//      to miss in code review.

#include <cassert>
#include <iostream>
#include <opencv2/imgcodecs.hpp>

#include "opticore/image.hpp"
#include "opticore/opencv/bridge.hpp"

int main() {
    using namespace opticore;

    // --- Test 1: numeric round-trip ---
    Image img(6, 4, 3);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 6; ++x)
            for (int c = 0; c < 3; ++c)
                img.at(x, y, c) = static_cast<uint8_t>((x * 7 + y * 13 + c * 29) % 256);

    cv::Mat mat = cv_bridge::to_mat(img);
    Image roundtrip = cv_bridge::from_mat(mat);

    assert(roundtrip.width() == img.width());
    assert(roundtrip.height() == img.height());
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 6; ++x)
            for (int c = 0; c < 3; ++c)
                assert(roundtrip.at(x, y, c) == img.at(x, y, c));
    std::cout << "[PASS] numeric round-trip preserves pixel values\n";

    // --- Test 2: visual channel-order check ---
    Image colors(90, 30, 3);
    for (int y = 0; y < 30; ++y) {
        for (int x = 0; x < 90; ++x) {
            int patch = x / 30;  // 0=left(red), 1=middle(green), 2=right(blue)
            colors.at(x, y, 0) = (patch == 0) ? 255 : 0;  // R
            colors.at(x, y, 1) = (patch == 1) ? 255 : 0;  // G
            colors.at(x, y, 2) = (patch == 2) ? 255 : 0;  // B
        }
    }
    cv::Mat colors_mat = cv_bridge::to_mat(colors);
    cv::imwrite("test_bridge_colors.png", colors_mat);
    std::cout << "[WROTE] test_bridge_colors.png\n";
    std::cout << "  ACTION REQUIRED: open this file. Left patch must look RED,\n";
    std::cout << "  middle GREEN, right BLUE. If left looks BLUE instead, the\n";
    std::cout << "  BGR/RGB swap in bridge.hpp is backwards -- fix to_mat/from_mat.\n";

    std::cout << "\nIf the image looks correct, the bridge is verified.\n";
    return 0;
}
