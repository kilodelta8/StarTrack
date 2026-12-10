cmake_minimum_required(VERSION 3.20)

project(StarTrack
    VERSION 0.1.0
    DESCRIPTION "Portable Az/El VHF/UHF Satellite & Celestial Antenna Rotator and Tracking Suite"
    HOMEPAGE_URL "https://github.com/kilodelta8/StarTrack"
    LANGUAGES CXX
)

include(GNUInstallDirs)

# Enforce C++20 across Linux (GCC/Clang) and macOS (AppleClang)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(STARTRACK_BUILD_TESTS "Build StarTrack unit tests" ON)
option(STARTRACK_ENABLE_WARNINGS "Enable strict compiler warnings" ON)

# Desktop, macOS bundle (.icns), and system tray icon resource paths
set(STARTRACK_ICON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons")
set(STARTRACK_MACOS_ICNS "${STARTRACK_ICON_DIR}/macos/startrack.icns")
set(STARTRACK_TRAY_ICON_DIR "${STARTRACK_ICON_DIR}/tray")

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
add_subdirectory(software/daemon)
add_subdirectory(software/cli)

# Expose installed tray and platform icon paths to daemon and CLI targets
target_compile_definitions(startrackd PRIVATE
    STARTRACK_TRAY_ICON_INSTALL_DIR="${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/startrack/icons/tray"
)
target_compile_definitions(startrack-cli PRIVATE
    STARTRACK_TRAY_ICON_INSTALL_DIR="${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/startrack/icons/tray"
)

if(APPLE)
    set(MACOSX_BUNDLE_ICON_FILE "startrack.icns")
    target_compile_definitions(startrackd PRIVATE
        STARTRACK_MACOS_ICNS_INSTALL_PATH="${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/startrack/icons/macos/startrack.icns"
    )
endif()

# Install binaries, tray icons, and platform desktop/bundle icons
install(TARGETS startrackd startrack-cli
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(EXISTS "${STARTRACK_TRAY_ICON_DIR}")
    install(DIRECTORY "${STARTRACK_TRAY_ICON_DIR}"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/startrack/icons"
    )
endif()

if(APPLE AND EXISTS "${STARTRACK_MACOS_ICNS}")
    install(FILES "${STARTRACK_MACOS_ICNS}"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/startrack/icons/macos"
    )
elseif(UNIX AND NOT APPLE)
    if(EXISTS "${STARTRACK_ICON_DIR}/linux/hicolor")
        install(DIRECTORY "${STARTRACK_ICON_DIR}/linux/hicolor"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons"
        )
    endif()
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/startrack.desktop")
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/startrack.desktop"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/applications"
        )
    endif()
endif()

if(STARTRACK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(software/tests)
endif()
