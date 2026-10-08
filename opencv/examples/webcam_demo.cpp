// opencv/examples/webcam_demo.cpp
//
// Compiles and links against OpenCV 5.0.0 (MSYS2 UCRT64). Shows the
// intended usage: OptiCore as a drop-in stage between a camera and
// whatever OpenCV pipeline follows. Build on a machine with OpenCV
// (pkg-config name opencv4 or opencv5):
//   g++ -std=c++17 `pkg-config --cflags --libs opencv5` \
//       -I../../core/include -I../../algorithms/include -I../include \
//       webcam_demo.cpp -o webcam_demo

#include <memory>
#include <opencv2/highgui.hpp>
#include <opencv2/videoio.hpp>

#include "opticore/algorithms/calibration.hpp"
#include "opticore/algorithms/glare_reduction.hpp"
#include "opticore/algorithms/reflectance_estimation.hpp"
#include "opticore/algorithms/adaptive_exposure.hpp"
#include "opticore/algorithms/low_light_enhancement.hpp"
#include "opticore/compensator.hpp"
#include "opticore/opencv/bridge.hpp"

int main() {
    using namespace opticore;

    Compensator compensator;
    compensator.add_stage(std::make_unique<OpticalCalibration>());
    compensator.add_stage(std::make_unique<LowLightEnhancement>());
    compensator.add_stage(std::make_unique<ReflectanceEstimation>());
    compensator.add_stage(std::make_unique<GlareReduction>());
    compensator.add_stage(std::make_unique<AdaptiveExposure>());

    cv::VideoCapture cap(0);
    if (!cap.isOpened()) return 1;

    cv::Mat frame;
    while (cap.read(frame)) {
        Image raw = cv_bridge::from_mat(frame);
        Image corrected = compensator.process(raw);
        cv::Mat out = cv_bridge::to_mat(corrected);

        cv::imshow("raw", frame);
        cv::imshow("opticore corrected", out);
        if (cv::waitKey(1) == 27) break;  // Esc to quit
    }
    return 0;
}
