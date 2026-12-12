cmake_minimum_required (VERSION 4.5)

project (yocto_gl VERSION 4.0 LANGUAGES C CXX)

# Scan only our module providers and consumers, not vendored dependencies.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
if(NOT CMAKE_GENERATOR MATCHES "^(Ninja|Ninja Multi-Config)$")
  message(FATAL_ERROR "Yocto requires Ninja or Ninja Multi-Config for standard-library modules")
endif()

option(YOCTO_APPS "Build apps" ON)
option(YOCTO_OPENGL "Enable OpenGL" ON)
option(YOCTO_DENOISE "Enable denoising with Intel's OIDN" OFF)
option(YOCTO_EMBREE "Enable ray casting with Intel's Embree" OFF)
option(YOCTO_CUDA "Enable ray casting with Optix and Cuda" OFF)
option(YOCTO_TESTING "Enable testing" OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE "RelWithDebInfo")
endif()

# Keep independent build configurations from overwriting each other's outputs.
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)

if(YOCTO_TESTING)
  enable_testing()
endif()

add_subdirectory(exts)
add_subdirectory(libs)
if(YOCTO_APPS)
  add_subdirectory(apps)
endif(YOCTO_APPS)

if(YOCTO_TESTING)
  add_subdirectory(tests/cpp)
endif()
