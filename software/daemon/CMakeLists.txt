add_executable(startrackd main.cpp)

target_link_libraries(startrackd
    PRIVATE
        StarTrack::core
        startrack_warnings
)
