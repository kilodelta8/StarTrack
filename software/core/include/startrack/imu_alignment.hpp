/**
 * @file imu_alignment.hpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief 3D IMU pitch/roll/yaw + magnetic declination rotation matrix for auto-leveling & True North.
 * @details Transforms desired sky pointing coordinates in local True ENU into the tilted,
 *          arbitrarily oriented tripod mount frame (and vice-versa for telemetry readback),
 *          eliminating manual compass alignment and bubble-leveling in field deployments.
 */

#pragma once

#include "startrack/coordinates.hpp"

namespace startrack {

/**
 * @brief Measured tripod mount orientation from the embedded 9-DoF IMU + magnetometer.
 */
struct ImuOrientation {
    double roll_deg{0.0};             ///< Right-side-down tilt about mount +Y axis (deg).
    double pitch_deg{0.0};            ///< Nose-up tilt of mount +Y home axis about +X (deg).
    double mag_heading_deg{0.0};      ///< Clockwise heading of mount +Y from Magnetic North (deg).
    double mag_declination_deg{0.0};  ///< Magnetic declination in degrees (East positive, West negative).
};

/**
 * @brief Encapsulates the SO(3) rotation matrix between Mount frame and True ENU World frame.
 * @details Follows docs/ARCHITECTURE.md Section 4:
 *          R_{W<-M} = R_z(-psi_true) * R_x(pitch) * R_y(roll),
 *          where psi_true = wrap_360(mag_heading_deg + mag_declination_deg).
 */
class ImuAlignment {
public:
    /**
     * @brief Constructs an identity alignment (perfectly level, homed to True North).
     */
    ImuAlignment() noexcept = default;

    /**
     * @brief Constructs an alignment solver from IMU attitude and magnetic declination.
     * @throws std::invalid_argument if any angle is non-finite or |pitch|/|roll| > 60 deg.
     */
    explicit ImuAlignment(const ImuOrientation& orientation);

    /**
     * @brief Returns the active orientation parameters.
     */
    [[nodiscard]] const ImuOrientation& orientation() const noexcept { return orientation_; }

    /**
     * @brief Returns the True North heading (deg in [0, 360)) of the mount's 0-deg home axis.
     */
    [[nodiscard]] double true_heading_deg() const noexcept { return true_heading_deg_; }

    /**
     * @brief Returns the orthonormal 3x3 rotation matrix R_{W<-M} (Mount -> World True ENU).
     */
    [[nodiscard]] const Mat3& mount_to_world_matrix() const noexcept { return r_world_from_mount_; }

    /**
     * @brief Returns the inverse orthonormal 3x3 matrix R_{M<-W} = R_{W<-M}^T (World -> Mount).
     */
    [[nodiscard]] const Mat3& world_to_mount_matrix() const noexcept { return r_mount_from_world_; }

    /**
     * @brief Converts a desired True ENU world target (Az, El) into mount-frame (Az_m, El_m).
     */
    [[nodiscard]] AzEl world_to_mount(const AzEl& world_target) const;

    /**
     * @brief Converts a measured mount-frame encoder position (Az_m, El_m) to True ENU world (Az, El).
     */
    [[nodiscard]] AzEl mount_to_world(const AzEl& mount_position) const;

private:
    ImuOrientation orientation_{};
    double true_heading_deg_{0.0};
    Mat3 r_world_from_mount_{Mat3::identity()};
    Mat3 r_mount_from_world_{Mat3::identity()};
};

}  // namespace startrack
