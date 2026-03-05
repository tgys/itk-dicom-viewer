cmake_minimum_required(VERSION 3.20)
project(dicom_viewer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt5 REQUIRED COMPONENTS Widgets Concurrent)
find_package(VTK REQUIRED)
find_package(ITK REQUIRED)

# This sets include dirs + defines + ITK_LIBRARIES
include(${ITK_USE_FILE})

add_executable(dicom_viewer main.cpp)

target_link_libraries(dicom_viewer
  PRIVATE
    Qt5::Widgets
    Qt5::Concurrent
    ${VTK_LIBRARIES}
    ${ITK_LIBRARIES}   # ← THIS ALREADY INCLUDES VTK GLUE
)

vtk_module_autoinit(
  TARGETS dicom_viewer
  MODULES ${VTK_LIBRARIES}
)
