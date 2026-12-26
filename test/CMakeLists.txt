# The host tests, a CMake project of their own: python test/run_tests.py builds
# and runs them. The CMakeLists.txt at the top of the repository is the one for
# your application, and has nothing of the tests.
cmake_minimum_required(VERSION 3.16)
project(ntc_tests LANGUAGES C)
enable_testing()

# ntc as the tests build it. The stub main.h stands in for your project's, and
# gives assert_param(), all that ntc takes from the HAL. ntc has no settings, so
# there is one build.
add_library(ntc STATIC ../src/ntc.c)
target_include_directories(ntc PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/stub)
target_compile_features(ntc PUBLIC c_std_11)

# Unity is vendored in test/unity. It is third party code, so it is built as its
# own target and is deliberately left out of this project's -Werror.
add_library(unity STATIC unity/unity.c)
target_include_directories(unity PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/unity)

# The test file has the exact formula, in double, to hold every result against.
add_executable(test_ntc test_ntc.c)
target_link_libraries(test_ntc PRIVATE ntc unity)
if(NOT WIN32)
    target_link_libraries(test_ntc PRIVATE m)
endif()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    set(NTC_WARNINGS -Wall -Wextra -Wpedantic -Werror -Wundef -Wformat -Wformat-security)
    target_compile_options(ntc PRIVATE ${NTC_WARNINGS})
    target_compile_options(test_ntc PRIVATE ${NTC_WARNINGS})
endif()

add_test(NAME ntc COMMAND test_ntc)
