/**
 * @file imu_alignment.cpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Implementation of 3D IMU pitch/roll/yaw + magnetic declination rotation matrix.
 * @details Constructs the exact SO(3) rotation matrix R_{W<-M} = R_z(-psi_t) * R_x(pitch) * R_y(roll)
 *          documented in docs/ARCHITECTURE.md Section 4 and performs bidirectional Az/El conversion.
 */

#include "startrack/imu_alignment.hpp"
#include "startrack/constants.hpp"

#include <cmath>
#include <stdexcept>

namespace startrack {

namespace {

constexpr double kMaxSafeTripodTiltDeg = 60.0;

Mat3 make_rz_neg(double psi_rad) noexcept {
    const double c = std::cos(psi_rad);
    const double s = std::sin(psi_rad);
    Mat3 r{};
    r.m[0] = {c, s, 0.0};
    r.m[1] = {-s, c, 0.0};
    r.m[2] = {0.0, 0.0, 1.0};
    return r;
}

Mat3 make_rx(double theta_rad) noexcept {
    const double c = std::cos(theta_rad);
    const double s = std::sin(theta_rad);
    Mat3 r{};
    r.m[0] = {1.0, 0.0, 0.0};
    r.m[1] = {0.0, c, -s};
    r.m[2] = {0.0, s, c};
    return r;
}

Mat3 make_ry(double phi_rad) noexcept {
    const double c = std::cos(phi_rad);
    const double s = std::sin(phi_rad);
    Mat3 r{};
    r.m[0] = {c, 0.0, s};
    r.m[1] = {0.0, 1.0, 0.0};
    r.m[2] = {-s, 0.0, c};
    return r;
}

}  // namespace

ImuAlignment::ImuAlignment(const ImuOrientation& orientation) : orientation_(orientation) {
    if (!std::isfinite(orientation.roll_deg) ||
        !std::isfinite(orientation.pitch_deg) ||
        !std::isfinite(orientation.mag_heading_deg) ||
        !std::isfinite(orientation.mag_declination_deg)) {
        throw std::invalid_argument("IMU orientation angles must be finite");
    }
    if (std::abs(orientation.roll_deg) > kMaxSafeTripodTiltDeg ||
        std::abs(orientation.pitch_deg) > kMaxSafeTripodTiltDeg) {
        throw std::invalid_argument("Tripod tilt exceeds safe operational bound (+/- 60 deg)");
    }

    true_heading_deg_ =
        constants::wrap_360(orientation.mag_heading_deg + orientation.mag_declination_deg);

    const double psi_rad = constants::deg_to_rad(true_heading_deg_);
    const double pitch_rad = constants::deg_to_rad(orientation.pitch_deg);
    const double roll_rad = constants::deg_to_rad(orientation.roll_deg);

    r_world_from_mount_ = make_rz_neg(psi_rad) * make_rx(pitch_rad) * make_ry(roll_rad);
    r_mount_from_world_ = r_world_from_mount_.transpose();
}

AzEl ImuAlignment::world_to_mount(const AzEl& world_target) const {
    if (!std::isfinite(world_target.az_deg) || !std::isfinite(world_target.el_deg)) {
        throw std::invalid_argument("World target Az/El must be finite");
    }
    const Vec3 u_world = az_el_to_unit_enu(world_target);
    const Vec3 u_mount = r_mount_from_world_ * u_world;
    return unit_enu_to_az_el(u_mount);
}

AzEl ImuAlignment::mount_to_world(const AzEl& mount_position) const {
    if (!std::isfinite(mount_position.az_deg) || !std::isfinite(mount_position.el_deg)) {
        throw std::invalid_argument("Mount position Az/El must be finite");
    }
    const Vec3 u_mount = az_el_to_unit_enu(mount_position);
    const Vec3 u_world = r_world_from_mount_ * u_mount;
    return unit_enu_to_az_el(u_world);
}

}  // namespace startrack
