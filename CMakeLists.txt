cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

# C++ 编译器配置
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME WirelessCharge_TX)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# 开启C、汇编、C++语言支持
enable_language(C ASM CXX)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME}
        WirelessCharger/Drivers/Buzzer.cpp
        WirelessCharger/Drivers/Buzzer.hpp
        WirelessCharger/Drivers/LED.cpp
        WirelessCharger/Drivers/LED.hpp
        WirelessCharger/Drivers/WS2812.cpp
        WirelessCharger/Drivers/WS2812.hpp
        WirelessCharger/Utils/AnalogWrapper.cpp
        WirelessCharger/Utils/AnalogWrapper.hpp
        WirelessCharger/Utils/CPULoadMonitor.cpp
        WirelessCharger/Utils/CPULoadMonitor.hpp
        WirelessCharger/Utils/DelayedTrigger.cpp
        WirelessCharger/Utils/DelayedTrigger.hpp
        WirelessCharger/Utils/HRTIMWrapper.cpp
        WirelessCharger/Utils/HRTIMWrapper.hpp
        WirelessCharger/Communication.cpp
        WirelessCharger/Communication.hpp
        WirelessCharger/Config.hpp
        WirelessCharger/IncreasementPID.cpp
        WirelessCharger/IncreasementPID.hpp
        WirelessCharger/PowerController.cpp
        WirelessCharger/PowerController.hpp
        WirelessCharger/UserTask.cpp
)

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user sources here
)

# Add include directories
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
        ${CMAKE_SOURCE_DIR}/WirelessCharger
        ${CMAKE_SOURCE_DIR}/WirelessCharger/Utils
        ${CMAKE_SOURCE_DIR}/WirelessCharger/Drivers
)

# Add compiler options (flags)
target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE
        -fno-rtti
        -fno-exceptions
        -fno-threadsafe-statics
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
        # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
        stm32cubemx
)