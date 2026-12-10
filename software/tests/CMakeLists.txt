add_executable(test_coordinates test_coordinates.cpp)
target_link_libraries(test_coordinates PRIVATE StarTrack::core startrack_warnings)
add_test(NAME StarTrack.Coordinates COMMAND test_coordinates)

add_executable(test_doppler test_doppler.cpp)
target_link_libraries(test_doppler PRIVATE StarTrack::core startrack_warnings)
add_test(NAME StarTrack.Doppler COMMAND test_doppler)

add_executable(test_imu_alignment test_imu_alignment.cpp)
target_link_libraries(test_imu_alignment PRIVATE StarTrack::core startrack_warnings)
add_test(NAME StarTrack.ImuAlignment COMMAND test_imu_alignment)

add_executable(test_protocol test_protocol.cpp)
target_link_libraries(test_protocol PRIVATE StarTrack::core startrack_warnings)
add_test(NAME StarTrack.Protocol COMMAND test_protocol)
