# opticore_ros

ROS2 wrapper around the OptiCore compensation pipeline. Subscribes to a
raw camera topic, republishes a corrected frame on a second topic.

## Status: written, NOT built or tested

No ROS2 installation exists in the sandbox this was written in. This
package compiles against documented ROS2 APIs (`rclcpp`, `sensor_msgs`,
`cv_bridge`) but has never actually been built. Before trusting it:

1. Build: `colcon build --packages-select opticore_ros` from your ROS2
   workspace `src/` directory (this `ros/opticore_ros` folder, plus the
   sibling `core/`, `algorithms/`, `opencv/` folders it references).
2. Check the include paths in `CMakeLists.txt` actually resolve -- they're
   relative to this package's location inside the repo; if you move the
   ROS package into its own workspace separately from the rest of
   OptiCore, those `../../core/include` style paths will break and need
   updating.
3. Run against a real camera: `ros2 launch opticore_ros opticore.launch.py`
   with `input_topic` pointed at your actual camera driver's topic.
4. Specifically verify the BGR/RGB channel order survives the round trip
   (camera -> cv_bridge -> opticore::cv_bridge -> back) -- same caveat as
   the plain OpenCV bridge in `opencv/include/opticore/opencv/bridge.hpp`.

## Parameters

- `input_topic` (default `/camera/image_raw`)
- `output_topic` (default `/opticore/corrected_image`)
- `max_gain` (default `8.0`) -- see docs/REQUIREMENTS.md: this needs
  per-deployment tuning, especially once all 5 stages run together (they
  compound, confirmed on real test photos).
- `target_mean` (default `128.0`)
