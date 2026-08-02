#pragma once
// opticore/opencv/bridge.hpp
//
// Roadmap: Year 2, Phase 15 — OpenCV bridge.
//
// NOT COMPILED OR TESTED IN THIS SESSION -- this sandbox has no OpenCV
// installed (checked: no opencv4 via pkg-config, headers absent). Written
// carefully against the documented cv::Mat memory layout, but treat it as
// unverified until it's actually built against a real OpenCV install.
// Verify on your machine with something like:
//   g++ -std=c++17 `pkg-config --cflags --libs opencv4` -Icore/include \
//       -Iopencv/include your_test.cpp -o test_bridge
//
// Design: OptiCore's core deliberately has zero OpenCV dependency (see
// core/include/opticore/image.hpp). This header is the ONLY place that
// touches <opencv2/core.hpp>, so anyone not using OpenCV never pays for it
// -- just don't include this specific header.

#include <opencv2/core.hpp>
#include <stdexcept>

#include "opticore/image.hpp"

namespace opticore {
namespace cv_bridge {

// Converts a cv::Mat (expected CV_8UC1 or CV_8UC3, OpenCV's default BGR
// channel order for 3-channel Mats) into an opticore::Image.
//
// IMPORTANT: OpenCV stores color Mats as BGR, not RGB. This function
// swaps B and R while copying, so the resulting opticore::Image is RGB --
// matching what Image::save_ppm and every OptiCore algorithm assumes.
// Get this backwards and every module downstream (especially gray-world
// white balance and glare reduction's saturation math) will still run,
// but silently swap which channel is "red" -- worth specifically
// unit-testing against a real OpenCV build before trusting it.
inline Image from_mat(const cv::Mat& mat) {
    if (mat.empty()) return Image();
    if (mat.depth() != CV_8U) {
        throw std::runtime_error("opticore::cv_bridge::from_mat: only 8-bit Mats supported");
    }

    int channels = mat.channels();
    if (channels != 1 && channels != 3) {
        throw std::runtime_error("opticore::cv_bridge::from_mat: only 1 or 3 channel Mats supported");
    }

    Image img(mat.cols, mat.rows, channels);
    for (int y = 0; y < mat.rows; ++y) {
        const uint8_t* row = mat.ptr<uint8_t>(y);
        for (int x = 0; x < mat.cols; ++x) {
            if (channels == 1) {
                img.at(x, y, 0) = row[x];
            } else {
                // OpenCV: BGR order. OptiCore core: RGB order.
                uint8_t b = row[x * 3 + 0];
                uint8_t g = row[x * 3 + 1];
                uint8_t r = row[x * 3 + 2];
                img.at(x, y, 0) = r;
                img.at(x, y, 1) = g;
                img.at(x, y, 2) = b;
            }
        }
    }
    return img;
}

// Converts an opticore::Image (RGB) back into a cv::Mat (BGR), the
// inverse of from_mat -- for handing a corrected frame back to an
// existing OpenCV pipeline (imshow, VideoWriter, further cv:: processing).
inline cv::Mat to_mat(const Image& img) {
    if (img.empty()) return cv::Mat();

    int cv_type = (img.channels() == 1) ? CV_8UC1 : CV_8UC3;
    cv::Mat mat(img.height(), img.width(), cv_type);

    for (int y = 0; y < img.height(); ++y) {
        uint8_t* row = mat.ptr<uint8_t>(y);
        for (int x = 0; x < img.width(); ++x) {
            if (img.channels() == 1) {
                row[x] = img.at(x, y, 0);
            } else {
                uint8_t r = img.at(x, y, 0);
                uint8_t g = img.at(x, y, 1);
                uint8_t b = img.at(x, y, 2);
                row[x * 3 + 0] = b;
                row[x * 3 + 1] = g;
                row[x * 3 + 2] = r;
            }
        }
    }
    return mat;
}

}  // namespace cv_bridge
}  // namespace opticore
