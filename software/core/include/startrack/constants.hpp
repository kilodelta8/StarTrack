/**
 * @file constants.hpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Physical, geodetic (WGS84), astronomical, and amateur radio RF constants for Star Track.
 * @details Defines constexpr mathematical and physical constants used across coordinate transforms,
 *          Doppler shift computation, IMU rotation matrices, and protocol bounds validation.
 */

#pragma once

#include <cmath>
#include <numbers>

namespace startrack::constants {

/// @brief Mathematical pi in double precision.
inline constexpr double kPi = std::numbers::pi_v<double>;
/// @brief Full circle (2*pi) in radians.
inline constexpr double kTwoPi = 2.0 * kPi;
/// @brief Degrees to radians conversion factor.
inline constexpr double kDegToRad = kPi / 180.0;
/// @brief Radians to degrees conversion factor.
inline constexpr double kRadToDeg = 180.0 / kPi;

/// @brief Exact speed of light in vacuum (m/s, SI definition).
inline constexpr double kSpeedOfLightMps = 299792458.0;

/// @brief WGS84 Earth semi-major axis (m).
inline constexpr double kWgs84A = 6378137.0;
/// @brief WGS84 Earth flattening factor (dimensionless).
inline constexpr double kWgs84F = 1.0 / 298.257223563;
/// @brief WGS84 Earth semi-minor axis (m).
inline constexpr double kWgs84B = kWgs84A * (1.0 - kWgs84F);
/// @brief WGS84 first eccentricity squared: e^2 = f * (2 - f).
inline constexpr double kWgs84E2 = kWgs84F * (2.0 - kWgs84F);
/// @brief WGS84 second eccentricity squared: e'^2 = (a^2 - b^2) / b^2.
inline constexpr double kWgs84Ep2 = (kWgs84A * kWgs84A - kWgs84B * kWgs84B) / (kWgs84B * kWgs84B);

/// @brief WGS84 nominal mean angular velocity of Earth (rad/s).
inline constexpr double kEarthOmegaRadPerSec = 7.2921151467e-5;
/// @brief Julian Date of the J2000.0 epoch (2000-01-01 12:00:00 TT/UTC).
inline constexpr double kJulianDateJ2000 = 2451545.0;
/// @brief Julian Date of Unix epoch (1970-01-01 00:00:00 UTC).
inline constexpr double kJulianDateUnixEpoch = 2440587.5;
/// @brief Seconds in one mean solar day.
inline constexpr double kSecondsPerDay = 86400.0;

/// @brief Representative VHF 2 m amateur satellite center frequency (Hz).
inline constexpr double kVhfSatBandHz = 145.800e6;
/// @brief Representative UHF 70 cm amateur satellite center frequency (Hz).
inline constexpr double kUhfSatBandHz = 435.000e6;

/**
 * @brief Converts an angle from degrees to radians.
 * @param degrees Angle in degrees.
 * @return Angle in radians.
 */
[[nodiscard]] constexpr double deg_to_rad(double degrees) noexcept {
    return degrees * kDegToRad;
}

/**
 * @brief Converts an angle from radians to degrees.
 * @param radians Angle in radians.
 * @return Angle in degrees.
 */
[[nodiscard]] constexpr double rad_to_deg(double radians) noexcept {
    return radians * kRadToDeg;
}

/**
 * @brief Wraps an angle in degrees into the canonical half-open interval [0, 360).
 * @param degrees Input angle in degrees.
 * @return Normalized angle in [0.0, 360.0).
 */
[[nodiscard]] inline double wrap_360(double degrees) noexcept {
    double wrapped = std::fmod(degrees, 360.0);
    if (wrapped < 0.0) {
        wrapped += 360.0;
    }
    if (wrapped >= 360.0) {
        wrapped = 0.0;
    }
    return wrapped;
}

/**
 * @brief Wraps an angle in degrees into the symmetric interval (-180, 180].
 * @param degrees Input angle in degrees.
 * @return Normalized angle in (-180.0, 180.0].
 */
[[nodiscard]] inline double wrap_180(double degrees) noexcept {
    double wrapped = wrap_360(degrees);
    if (wrapped > 180.0) {
        wrapped -= 360.0;
    }
    return wrapped;
}

}  // namespace startrack::constants
