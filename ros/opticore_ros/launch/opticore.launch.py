# NOT TESTED IN THIS SESSION -- no ROS2 in this sandbox.
# Usage: ros2 launch opticore_ros opticore.launch.py

from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import Node


def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument("input_topic", default_value="/camera/image_raw"),
        DeclareLaunchArgument("output_topic", default_value="/opticore/corrected_image"),
        DeclareLaunchArgument("max_gain", default_value="8.0"),
        DeclareLaunchArgument("target_mean", default_value="128.0"),

        Node(
            package="opticore_ros",
            executable="opticore_node",
            name="opticore_node",
            parameters=[{
                "input_topic": LaunchConfiguration("input_topic"),
                "output_topic": LaunchConfiguration("output_topic"),
                "max_gain": LaunchConfiguration("max_gain"),
                "target_mean": LaunchConfiguration("target_mean"),
            }],
            output="screen",
        ),
    ])
