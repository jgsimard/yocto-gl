add_executable(yocto_smoke smoke.cpp module_client.cpp)
target_link_libraries(yocto_smoke PRIVATE yocto)
set_target_properties(yocto_smoke PROPERTIES
  CXX_STANDARD 26 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO
  CXX_SCAN_FOR_MODULES ON)
add_test(NAME yocto_smoke COMMAND yocto_smoke)
set_tests_properties(yocto_smoke PROPERTIES
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})

add_executable(yocto_sceneio_test sceneio.cpp)
target_link_libraries(yocto_sceneio_test PRIVATE yocto)
set_target_properties(yocto_sceneio_test PROPERTIES
  CXX_STANDARD 26 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO
  CXX_SCAN_FOR_MODULES ON)
add_test(NAME yocto_sceneio COMMAND yocto_sceneio_test)
set_tests_properties(yocto_sceneio PROPERTIES
  WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
