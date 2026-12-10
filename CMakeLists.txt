cmake_minimum_required(VERSION 3.20)

project(StarTrack
    VERSION 0.1.0
    DESCRIPTION "Portable Az/El VHF/UHF Satellite & Celestial Antenna Rotator and Tracking Suite"
    HOMEPAGE_URL "https://github.com/kilodelta8/StarTrack"
    LANGUAGES CXX
)

# Enforce C++20 across Linux (GCC/Clang) and macOS (AppleClang)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(STARTRACK_BUILD_TESTS "Build StarTrack unit tests" ON)
option(STARTRACK_ENABLE_WARNINGS "Enable strict compiler warnings" ON)

add_library(startrack_warnings INTERFACE)
if(STARTRACK_ENABLE_WARNINGS)
    if(MSVC)
        target_compile_options(startrack_warnings INTERFACE /W4 /permissive-)
    else()
        target_compile_options(startrack_warnings INTERFACE
            -Wall
            -Wextra
            -Wpedantic
            -Wconversion
            -Wsign-conversion
            -Wshadow
            -Wnon-virtual-dtor
        )
    endif()
endif()

add_subdirectory(software/core)

if(STARTRACK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(software/tests)
endif()
