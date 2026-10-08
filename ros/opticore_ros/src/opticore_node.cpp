// ros/opticore_ros/src/opticore_node.cpp
//
// NOT BUILT OR TESTED IN THIS SESSION -- no ROS2 installation in this
// sandbox (checked: no rclcpp/ament available). Written against
// documented ROS2 rclcpp + cv_bridge APIs, but unverified. Build with:
//   colcon build --packages-select opticore_ros
// and test against a real camera topic before trusting it in a robot.
//
// Subscribes to a raw image topic, runs it through the OptiCore
// compensation pipeline, republishes the corrected frame on a second
// topic -- a genuine drop-in stage between a camera driver and whatever
// ROS vision node consumes it downstream (object detection, SLAM, etc).

#include <memory>

#include <cv_bridge/cv_bridge.h>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>

#include "opticore/algorithms/adaptive_exposure.hpp"
#include "opticore/algorithms/calibration.hpp"
#include "opticore/algorithms/glare_reduction.hpp"
#include "opticore/algorithms/low_light_enhancement.hpp"
#include "opticore/algorithms/reflectance_estimation.hpp"
#include "opticore/compensator.hpp"
#include "opticore/opencv/bridge.hpp"

class OptiCoreNode : public rclcpp::Node {
public:
    OptiCoreNode() : Node("opticore_node") {
        // Parameters so topic names and key tuning knobs (see
        // docs/REQUIREMENTS.md -- max_gain especially needs per-deployment
        // tuning) are configurable without recompiling, per roadmap phase 18.
        input_topic_ = declare_parameter<std::string>("input_topic", "/camera/image_raw");
        output_topic_ = declare_parameter<std::string>("output_topic", "/opticore/corrected_image");
        double max_gain = declare_parameter<double>("max_gain", 8.0);
        double target_mean = declare_parameter<double>("target_mean", 128.0);

        build_pipeline(target_mean, max_gain);

        subscription_ = create_subscription<sensor_msgs::msg::Image>(
            input_topic_, rclcpp::SensorDataQoS(),
            std::bind(&OptiCoreNode::on_frame, this, std::placeholders::_1));
        publisher_ = create_publisher<sensor_msgs::msg::Image>(output_topic_, rclcpp::SensorDataQoS());

        RCLCPP_INFO(get_logger(), "opticore_node: %s -> %s (%zu stages)",
                    input_topic_.c_str(), output_topic_.c_str(), compensator_.stage_count());
    }

private:
    void build_pipeline(double target_mean, double max_gain) {
        using namespace opticore;
        compensator_.add_stage(std::make_unique<OpticalCalibration>());
        compensator_.add_stage(std::make_unique<LowLightEnhancement>());
        compensator_.add_stage(std::make_unique<ReflectanceEstimation>());
        compensator_.add_stage(std::make_unique<GlareReduction>());
        compensator_.add_stage(std::make_unique<AdaptiveExposure>(target_mean, max_gain));
    }

    void on_frame(const sensor_msgs::msg::Image::ConstSharedPtr& msg) {
        cv_bridge::CvImageConstPtr cv_ptr;
        try {
            cv_ptr = cv_bridge::toCvShare(msg, "bgr8");
        } catch (const cv_bridge::Exception& e) {
            RCLCPP_ERROR(get_logger(), "cv_bridge conversion failed: %s", e.what());
            return;
        }

        opticore::Image raw = opticore::cv_bridge::from_mat(cv_ptr->image);
        opticore::Image corrected = compensator_.process(raw);
        cv::Mat out_mat = opticore::cv_bridge::to_mat(corrected);

        std_msgs::msg::Header header = msg->header;
        auto out_msg = cv_bridge::CvImage(header, "bgr8", out_mat).toImageMsg();
        publisher_->publish(*out_msg);
    }

    std::string input_topic_;
    std::string output_topic_;
    opticore::Compensator compensator_;
    rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr subscription_;
    rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr publisher_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<OptiCoreNode>());
    rclcpp::shutdown();
    return 0;
}
