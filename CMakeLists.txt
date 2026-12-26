cmake_minimum_required(VERSION 3.16)

# For a CMake project that does not use libnima. In your CMakeLists.txt:
#
#   add_subdirectory(ntc)
#   target_link_libraries(${CMAKE_PROJECT_NAME} nimaltd::ntc)
#
# INTERFACE on purpose, the same kind of target libnima writes: ntc.c is compiled
# as part of your own target, so it finds main.h and the HAL with your include
# paths and defines. The host tests are a project of their own, in test/.

add_library(ntc_lib INTERFACE)
add_library(nimaltd::ntc ALIAS ntc_lib)

target_sources(ntc_lib INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src/ntc.c)
target_include_directories(ntc_lib INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(ntc_lib INTERFACE c_std_11)
