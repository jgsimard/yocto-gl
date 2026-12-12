function(add_yapp name)
  add_executable(${name} ${name}.cpp)
  set_target_properties(${name} PROPERTIES
    CXX_STANDARD 26 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO
    CXX_SCAN_FOR_MODULES ON)
  target_link_libraries(${name} PRIVATE ${ARGN})
endfunction()

add_yapp(ytonemap yocto_imageio yocto_cli yocto_gui)
add_yapp(ycolorgrade yocto_imageio yocto_cli yocto_gui)
add_yapp(ytrace yocto_sceneio yocto_trace yocto_cli yocto_gui)
add_yapp(yview yocto_sceneio yocto_gui yocto_cli)
add_yapp(yimdiff yocto_imageio yocto_cli)
add_yapp(yimalpha yocto_imageio yocto_cli)
add_yapp(yconvert yocto_sceneio yocto_cli)
add_yapp(yconverts yocto_shapeio yocto_cli)
add_yapp(ysamples yocto_shapeio yocto_cli)

if(YOCTO_CUDA)
  add_yapp(ycutrace yocto_sceneio yocto_cutrace yocto_cli yocto_gui)
endif()
