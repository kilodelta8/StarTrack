add_library(startrack_core STATIC
    src/coordinates.cpp
    src/doppler.cpp
    src/imu_alignment.cpp
    src/protocol.cpp
    src/serial_port.cpp
)

add_library(StarTrack::core ALIAS startrack_core)

target_include_directories(startrack_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(startrack_core
    PRIVATE
        startrack_warnings
)
