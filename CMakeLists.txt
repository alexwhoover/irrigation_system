# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico2_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(irrigation_system C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# --- Network settings (WiFi + MQTT broker) ---------------------------------
# Read from the gitignored secrets.cmake (see secrets.cmake.example) or -D.
include(${CMAKE_CURRENT_LIST_DIR}/secrets.cmake OPTIONAL)
foreach(var WIFI_SSID WIFI_PASSWORD MQTT_BROKER MQTT_USER MQTT_PASSWORD)
    if("${${var}}" STREQUAL "")
        message(FATAL_ERROR "${var} is not set. Copy secrets.cmake.example to "
                "secrets.cmake and fill it in.")
    endif()
endforeach()
if(NOT DEFINED MQTT_DEVICE_ID)
    set(MQTT_DEVICE_ID "pico1")
endif()
if(NOT DEFINED MQTT_BROKER_PORT)
    set(MQTT_BROKER_PORT 1883)
endif()
if(NOT MQTT_BROKER MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "MQTT_BROKER must be an IPv4 address, got '${MQTT_BROKER}'")
endif()
if(NOT MQTT_DEVICE_ID MATCHES "^[A-Za-z0-9_-]+$")
    message(FATAL_ERROR "MQTT_DEVICE_ID may only contain letters, digits, _ and -")
endif()
# Escape backslashes and quotes so any password works inside a C string.
foreach(var WIFI_SSID WIFI_PASSWORD MQTT_USER MQTT_PASSWORD)
    string(REPLACE "\\" "\\\\" escaped "${${var}}")
    string(REPLACE "\"" "\\\"" escaped "${escaped}")
    set(${var}_ESCAPED "${escaped}")
endforeach()
configure_file(NetworkConfig.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/NetworkConfig.h @ONLY)

# Add executable. Default name is the project name, version 0.1

add_executable(irrigation_system
        irrigation_system.cpp
        src/PicoAdcInput.cpp
        src/MoistureSensor.cpp
        src/CsvReporter.cpp
        src/JsonFormatter.cpp
        src/WifiLink.cpp
        src/MqttPublisher.cpp
        src/Fail.cpp
        )

pico_set_program_name(irrigation_system "irrigation_system")
pico_set_program_version(irrigation_system "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(irrigation_system 0)
pico_enable_stdio_usb(irrigation_system 1)

# Add the standard library to the build
target_link_libraries(irrigation_system
        pico_stdlib)

# Add the standard include files to the build
target_include_directories(irrigation_system PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/include
        ${CMAKE_CURRENT_BINARY_DIR}/generated
)

# Add any user requested libraries
target_link_libraries(irrigation_system
        hardware_adc
        hardware_watchdog
        pico_cyw43_arch_lwip_threadsafe_background
        pico_lwip_mqtt
        )

pico_add_extra_outputs(irrigation_system)

