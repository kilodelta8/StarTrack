/**
 * @file test_imu_alignment.cpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Unit tests for the 3D IMU pitch/roll/yaw + magnetic declination rotation matrix.
 * @details Verifies SO(3) orthonormality, determinant +1, heading + magnetic declination offsets,
 *          pure pitch/roll tilt compensation, full 3D bidirectional round-trip accuracy, and
 *          excessive-tilt safety guards.
 */

#include "startrack/constants.hpp"
#include "startrack/imu_alignment.hpp"
#include "test_framework.hpp"

#include <cmath>
#include <stdexcept>

int main() {
    using namespace startrack;
    test::TestRunner runner;

    runner.add("Identity Alignment Leaves World Az/El Unchanged", [] {
        const ImuAlignment align{};
        const AzEl sky{213.45, 42.10};
        const AzEl mount = align.world_to_mount(sky);
        STARTRACK_EXPECT_NEAR(mount.az_deg, sky.az_deg, 1e-9);
        STARTRACK_EXPECT_NEAR(mount.el_deg, sky.el_deg, 1e-9);
    });

    runner.add("Pure Heading + Magnetic Declination (True North Correction)", [] {
        // Mount home reads 97.5 deg magnetic with -7.5 deg West declination -> True heading = 90.0 deg (East)
        const ImuAlignment align({0.0, 0.0, 97.5, -7.5});
        STARTRACK_EXPECT_NEAR(align.true_heading_deg(), 90.0, 1e-9);

        // Sky target at True East (Az=90, El=30) should be straight ahead on mount (Az_m=0, El_m=30)
        const AzEl m1 = align.world_to_mount({90.0, 30.0});
        STARTRACK_EXPECT_NEAR(constants::wrap_180(m1.az_deg), 0.0, 1e-9);
        STARTRACK_EXPECT_NEAR(m1.el_deg, 30.0, 1e-9);

        // Sky target at True North (Az=0, El=20) should be at mount Az_m=270 deg
        const AzEl m2 = align.world_to_mount({0.0, 20.0});
        STARTRACK_EXPECT_NEAR(m2.az_deg, 270.0, 1e-9);
        STARTRACK_EXPECT_NEAR(m2.el_deg, 20.0, 1e-9);
    });

    runner.add("Pure Pitch and Pure Roll Tilt Compensation", [] {
        // Tripod pitched +10 deg nose-up toward True North:
        // Pointing at True North El=30 requires mount El_m = 20 deg!
        const ImuAlignment pitched({0.0, 10.0, 0.0, 0.0});
        const AzEl m_north = pitched.world_to_mount({0.0, 30.0});
        STARTRACK_EXPECT_NEAR(constants::wrap_180(m_north.az_deg), 0.0, 1e-9);
        STARTRACK_EXPECT_NEAR(m_north.el_deg, 20.0, 1e-9);

        // Pointing at True South El=30 requires mount El_m = 40 deg!
        const AzEl m_south = pitched.world_to_mount({180.0, 30.0});
        STARTRACK_EXPECT_NEAR(m_south.az_deg, 180.0, 1e-9);
        STARTRACK_EXPECT_NEAR(m_south.el_deg, 40.0, 1e-9);

        // Tripod rolled +8 deg right-side-down (East side dips -8 deg):
        // Pointing at True East El=30 requires mount El_m = 38 deg!
        const ImuAlignment rolled({8.0, 0.0, 0.0, 0.0});
        const AzEl m_east = rolled.world_to_mount({90.0, 30.0});
        STARTRACK_EXPECT_NEAR(m_east.az_deg, 90.0, 1e-9);
        STARTRACK_EXPECT_NEAR(m_east.el_deg, 38.0, 1e-9);
    });

    runner.add("Full 3D Rotation SO(3) Orthonormality & Bidirectional Roundtrip", [] {
        const ImuAlignment align({-6.3, 9.4, 241.8, -7.42});
        const Mat3& r = align.mount_to_world_matrix();
        const Mat3 rt_r = r.transpose() * r;

        STARTRACK_EXPECT_NEAR(r.determinant(), 1.0, 1e-12);
        for (std::size_t i = 0; i < 3; ++i) {
            for (std::size_t j = 0; j < 3; ++j) {
                const double expected = (i == j) ? 1.0 : 0.0;
                STARTRACK_EXPECT_NEAR(rt_r.m[i][j], expected, 1e-12);
            }
        }

        // Sweep full sky hemisphere and verify exact world -> mount -> world identity
        for (int az = 0; az < 360; az += 30) {
            for (int el = 5; el <= 85; el += 20) {
                const AzEl sky{static_cast<double>(az), static_cast<double>(el)};
                const AzEl mount = align.world_to_mount(sky);
                const AzEl recovered = align.mount_to_world(mount);

                const double az_err = constants::wrap_180(recovered.az_deg - sky.az_deg);
                STARTRACK_EXPECT_NEAR(az_err, 0.0, 1e-9);
                STARTRACK_EXPECT_NEAR(recovered.el_deg, sky.el_deg, 1e-9);
            }
        }
    });

    runner.add("Excessive Tripod Tilt Rejection", [] {
        STARTRACK_EXPECT_THROW(ImuAlignment({65.0, 0.0, 0.0, 0.0}), std::invalid_argument);
        STARTRACK_EXPECT_THROW(ImuAlignment({0.0, -70.0, 0.0, 0.0}), std::invalid_argument);
    });

    return runner.run();
}
