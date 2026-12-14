# Host-side (PC) unit tests. Built with the native compiler, NOT the Pico
# toolchain, so this is a standalone project separate from the firmware.
#
#   cmake -S tests -B tests/build -G Ninja -DCMAKE_CXX_COMPILER=g++
#   cmake --build tests/build
#   ctest --test-dir tests/build --output-on-failure

cmake_minimum_required(VERSION 3.13)
project(irrigation_system_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PROJECT_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)

add_executable(unit_tests
        test_main.cpp
        test_MoistureSensor.cpp
        test_PlantProfiles.cpp
        test_CsvReporter.cpp
        test_RoundedAverage.cpp
        test_JsonFormatter.cpp
        test_RetryTimer.cpp
        FailHost.cpp
        # Platform-neutral sources under test
        ${PROJECT_ROOT}/src/MoistureSensor.cpp
        ${PROJECT_ROOT}/src/CsvReporter.cpp
        ${PROJECT_ROOT}/src/JsonFormatter.cpp
        )

target_include_directories(unit_tests PRIVATE
        ${PROJECT_ROOT}/include
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/third_party
        )

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(unit_tests PRIVATE -Wall -Wextra -Wpedantic)
    if(MINGW)
        # Link the C++ runtime statically so the .exe runs without the
        # compiler's bin directory on PATH.
        target_link_options(unit_tests PRIVATE -static)
    endif()
endif()

enable_testing()
add_test(NAME unit_tests COMMAND unit_tests)
