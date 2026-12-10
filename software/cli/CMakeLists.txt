add_executable(startrack-cli main.cpp)

target_link_libraries(startrack-cli
    PRIVATE
        StarTrack::core
        startrack_warnings
)
