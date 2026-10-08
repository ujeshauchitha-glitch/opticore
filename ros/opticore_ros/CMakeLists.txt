# NOT BUILT OR TESTED IN THIS SESSION -- no ROS2/colcon in this sandbox.
# Verify with: colcon build --packages-select opticore_ros

cmake_minimum_required(VERSION 3.8)
project(opticore_ros)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(cv_bridge REQUIRED)
find_package(OpenCV REQUIRED)

add_executable(opticore_node src/opticore_node.cpp)

target_include_directories(opticore_node PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/../../core/include
  ${CMAKE_CURRENT_SOURCE_DIR}/../../algorithms/include
  ${CMAKE_CURRENT_SOURCE_DIR}/../../opencv/include
)

ament_target_dependencies(opticore_node
  rclcpp sensor_msgs cv_bridge OpenCV
)

install(TARGETS opticore_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})

ament_package()
