# Common language, feature and platform settings; component dependencies below
# determine which implementations and module interfaces a client builds.
add_library(yocto_options INTERFACE)
target_compile_features(yocto_options INTERFACE cxx_std_26)
target_include_directories(yocto_options INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/..")

if(UNIX AND NOT APPLE)
  find_package(Threads REQUIRED)
  target_link_libraries(yocto_options INTERFACE Threads::Threads)
endif()
foreach(feature OPENGL EMBREE DENOISE CUDA)
  if(YOCTO_${feature})
    target_compile_definitions(yocto_options INTERFACE YOCTO_${feature})
  endif()
endforeach()
if(APPLE)
  target_compile_options(yocto_options INTERFACE -Wall -Wconversion
    -Wno-sign-conversion -Wno-implicit-float-conversion -Wno-unused-variable)
endif()
if(MSVC)
  target_compile_definitions(yocto_options INTERFACE _CRT_SECURE_NO_WARNINGS)
  target_compile_options(yocto_options INTERFACE /EHsc)
endif()

function(add_yocto_component name)
  add_library(yocto_${name} STATIC ${ARGN})
  target_sources(yocto_${name} PUBLIC FILE_SET CXX_MODULES FILES
    yocto_${name}.cppm)
  target_link_libraries(yocto_${name} PUBLIC yocto_options)
  target_include_directories(yocto_${name} PRIVATE ext/)
  set_target_properties(yocto_${name} PROPERTIES
    CXX_STANDARD 26 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO
    CXX_SCAN_FOR_MODULES ON)
endfunction()

add_yocto_component(math
  yocto_math.h yocto_color.h yocto_geometry.h yocto_sampling.h
  yocto_shading.h yocto_animation.h)

add_yocto_component(image yocto_image.h yocto_image.cpp)
target_link_libraries(yocto_image PUBLIC yocto_math PRIVATE stb_image::stb_image)

# Shape implementations use modeling templates, whose interface uses shape
# types. Keep both providers in one target, with an acyclic module graph.
add_yocto_component(shape yocto_shape.h yocto_shape.cpp yocto_modeling.h)
target_sources(yocto_shape PUBLIC FILE_SET CXX_MODULES FILES yocto_modeling.cppm)
target_link_libraries(yocto_shape PUBLIC yocto_image)
add_library(yocto_modeling ALIAS yocto_shape)

add_yocto_component(scene yocto_scene.h yocto_scene.cpp)
target_link_libraries(yocto_scene PUBLIC yocto_shape)

add_yocto_component(bvh yocto_bvh.h yocto_bvh.cpp)
target_link_libraries(yocto_bvh PUBLIC yocto_scene)
add_yocto_component(ebvh yocto_ebvh.h yocto_ebvh.cpp)
target_link_libraries(yocto_ebvh PUBLIC yocto_bvh)
if(YOCTO_EMBREE)
  target_link_libraries(yocto_ebvh PRIVATE embree)
endif()

add_yocto_component(trace yocto_trace.h yocto_trace.cpp)
target_link_libraries(yocto_trace PUBLIC yocto_ebvh)
if(YOCTO_DENOISE)
  target_link_libraries(yocto_trace PRIVATE openimagedenoise)
endif()

add_yocto_component(fileio
  yocto_fileio.h yocto_fileio.cpp yocto_fileio_internal.h)
add_yocto_component(modelio yocto_modelio.h yocto_modelio.cpp)
target_link_libraries(yocto_modelio PRIVATE fast_float)
add_yocto_component(pbrtio yocto_pbrtio.h yocto_pbrtio.cpp)
target_link_libraries(yocto_pbrtio PUBLIC yocto_modelio PRIVATE fast_float)

add_yocto_component(imageio yocto_imageio.h yocto_sceneio_image.cpp)
target_link_libraries(yocto_imageio PUBLIC yocto_image yocto_fileio
  PRIVATE stb_image::stb_image tinyexr::tinyexr)
add_yocto_component(shapeio yocto_shapeio.h yocto_shapeio.cpp)
target_link_libraries(yocto_shapeio PUBLIC yocto_shape yocto_fileio
  PRIVATE yocto_modelio)

add_yocto_component(textureio yocto_textureio.h yocto_sceneio_texture.cpp)
target_link_libraries(yocto_textureio PUBLIC yocto_scene yocto_imageio)

add_yocto_component(sceneio
  # Start expensive independent compiler jobs early.
  yocto_sceneio_json.cpp yocto_sceneio_json_legacy.cpp
  yocto_sceneio_formats.cpp yocto_sceneio_gltf.cpp
  yocto_sceneio_shape.cpp yocto_sceneio.cpp
  yocto_sceneio.h yocto_sceneio_internal.h yocto_sceneio_json.h)
target_link_libraries(yocto_sceneio PUBLIC yocto_scene yocto_imageio yocto_shapeio yocto_textureio
  PRIVATE yocto_modelio yocto_pbrtio nlohmann_json::nlohmann_json cgltf::cgltf)

add_yocto_component(cli yocto_cli.h yocto_cli.cpp)
add_yocto_component(diagram yocto_diagram.h yocto_diagram.cpp)
target_link_libraries(yocto_diagram PUBLIC yocto_scene
  PRIVATE yocto_bvh yocto_shapeio yocto_textureio)

add_yocto_component(cutrace yocto_cutrace.h yocto_cutrace.cpp)
target_link_libraries(yocto_cutrace PUBLIC yocto_trace)
if(YOCTO_CUDA)
  enable_language(CUDA)
  set_target_properties(yocto_cutrace PROPERTIES
    CUDA_STANDARD 17 CUDA_STANDARD_REQUIRED YES)
  if(DEFINED ENV{OptiX_INSTALL_DIR})
    find_path(OptiX_ROOT_DIR NAMES include/optix.h PATHS $ENV{OptiX_INSTALL_DIR})
  else()
    find_path(OptiX_ROOT_DIR NAMES include/optix.h)
  endif()
  include(FindPackageHandleStandardArgs)
  find_package_handle_standard_args(OptiX FOUND_VAR OptiX_FOUND
    REQUIRED_VARS OptiX_ROOT_DIR)
  add_library(OptiX::OptiX INTERFACE IMPORTED)
  target_include_directories(OptiX::OptiX INTERFACE ${OptiX_ROOT_DIR}/include)
  embed_ptx(OUTPUT_TARGET yocto_cutrace_device
    PTX_LINK_LIBRARIES OptiX::OptiX SOURCES yocto_cutrace.cu)
  find_package(CUDAToolkit REQUIRED)
  target_link_libraries(yocto_cutrace PUBLIC OptiX::OptiX
    PRIVATE yocto_cutrace_device CUDA::cuda_driver CUDA::cudart_static)
  if(YOCTO_DENOISE)
    target_link_libraries(yocto_cutrace PRIVATE openimagedenoise)
  endif()
endif()

add_yocto_component(gui yocto_gui.h yocto_gui.cpp)
target_link_libraries(yocto_gui PUBLIC yocto_image)
if(YOCTO_OPENGL)
  find_package(OpenGL REQUIRED)
  target_link_libraries(yocto_gui PUBLIC yocto_trace
    PRIVATE yocto_cutrace yocto_cli glad imgui glfw ${OPENGL_gl_LIBRARY})
endif()

# Existing consumers can continue linking yocto and importing the umbrella.
add_library(yocto STATIC)
target_sources(yocto PUBLIC FILE_SET CXX_MODULES FILES yocto.cppm)
target_link_libraries(yocto PUBLIC yocto_math yocto_image yocto_shape
  yocto_scene yocto_bvh yocto_ebvh yocto_trace yocto_fileio yocto_modelio
  yocto_pbrtio yocto_imageio yocto_shapeio yocto_textureio yocto_sceneio yocto_cli
  yocto_diagram yocto_cutrace yocto_gui)
set_target_properties(yocto PROPERTIES
  CXX_STANDARD 26 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO
  CXX_SCAN_FOR_MODULES ON)
