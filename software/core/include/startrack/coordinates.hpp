/**
 * @file coordinates.hpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief WGS84 geodetic, ECEF, ECI/GMST, ENU topocentric look-angle, and mount-wrap math.
 * @details Provides deterministic 3D vector/matrix primitives, WGS84 geodetic-to-ECEF and
 *          inverse conversions, ECI-to-ECEF rotation using IAU-82 GMST, topocentric
 *          (Az, El, Range, RangeRate) calculation, Maidenhead grid square encoding, and
 *          azimuth cable-wrap / 180-degree zenith-flip resolution.
 */

#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace startrack {

/**
 * @brief 3D Cartesian vector (meters or meters/second depending on context).
 */
struct Vec3 {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    [[nodiscard]] constexpr Vec3 operator+(const Vec3& rhs) const noexcept {
        return {x + rhs.x, y + rhs.y, z + rhs.z};
    }

    [[nodiscard]] constexpr Vec3 operator-(const Vec3& rhs) const noexcept {
        return {x - rhs.x, y - rhs.y, z - rhs.z};
    }

    [[nodiscard]] constexpr Vec3 operator-() const noexcept {
        return {-x, -y, -z};
    }

    [[nodiscard]] constexpr Vec3 operator*(double scalar) const noexcept {
        return {x * scalar, y * scalar, z * scalar};
    }

    [[nodiscard]] double norm() const noexcept;
    [[nodiscard]] Vec3 normalized() const;
    [[nodiscard]] static constexpr double dot(const Vec3& a, const Vec3& b) noexcept {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }
    [[nodiscard]] static constexpr Vec3 cross(const Vec3& a, const Vec3& b) noexcept {
        return {
            a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x
        };
    }
};

/**
 * @brief Row-major 3x3 matrix for 3D coordinate frame rotations.
 */
struct Mat3 {
    std::array<std::array<double, 3>, 3> m{{
        {1.0, 0.0, 0.0},
        {0.0, 1.0, 0.0},
        {0.0, 0.0, 1.0}
    }};

    [[nodiscard]] static constexpr Mat3 identity() noexcept { return Mat3{}; }
    [[nodiscard]] Mat3 transpose() const noexcept;
    [[nodiscard]] double determinant() const noexcept;
    [[nodiscard]] Vec3 operator*(const Vec3& v) const noexcept;
    [[nodiscard]] Mat3 operator*(const Mat3& rhs) const noexcept;
};

/**
 * @brief Observer or ground-point geodetic coordinates on the WGS84 ellipsoid.
 */
struct GeodeticCoord {
    double lat_deg{0.0};  ///< Geodetic latitude in degrees [-90, +90].
    double lon_deg{0.0};  ///< East longitude in degrees [-180, +180].
    double alt_m{0.0};    ///< Altitude above WGS84 ellipsoid in meters.
};

/**
 * @brief Pointing angles in azimuth (clockwise from North) and elevation (above horizon).
 */
struct AzEl {
    double az_deg{0.0};  ///< Azimuth in degrees.
    double el_deg{0.0};  ///< Elevation in degrees.
};

/**
 * @brief Full topocentric look solution from observer to orbital or celestial target.
 */
struct TopocentricLook {
    double az_deg{0.0};          ///< True azimuth in degrees [0, 360).
    double el_deg{0.0};          ///< Elevation above local horizon in degrees [-90, +90].
    double range_m{0.0};         ///< Slant range in meters.
    double range_rate_mps{0.0};  ///< Radial velocity in m/s (< 0 approaching, > 0 receding).
};

/**
 * @brief State vector (position in m, velocity in m/s) in a given Cartesian frame.
 */
struct StateVector {
    Vec3 position_m{};
    Vec3 velocity_mps{};
};

/**
 * @brief Mechanical axis limits and flip capability for azimuth wrap / zenith resolution.
 */
struct MountLimits {
    double min_az_deg{0.0};
    double max_az_deg{450.0};     ///< 90-degree overlap prevents 0/360 crossover whips.
    double min_el_deg{0.0};
    double max_el_deg{90.0};      ///< Set to 180.0 to enable zenith flip mode.
    bool allow_el_flip{false};    ///< Enables (Az+180, 180-El) flip trajectory optimization.
};

/**
 * @brief Converts WGS84 geodetic coordinates to ECEF Cartesian position (meters).
 * @throws std::invalid_argument if latitude is outside [-90, 90] or inputs are non-finite.
 */
[[nodiscard]] Vec3 geodetic_to_ecef(const GeodeticCoord& geo);

/**
 * @brief Converts ECEF Cartesian position (meters) to WGS84 geodetic coordinates.
 * @details Uses Bowring's iterative method converging to sub-millimeter accuracy in <= 5 iterations.
 * @throws std::invalid_argument if position is non-finite or near Earth center.
 */
[[nodiscard]] GeodeticCoord ecef_to_geodetic(const Vec3& ecef_m);

/**
 * @brief Builds the orthogonal rotation matrix from ECEF to local ENU at the given geodetic site.
 */
[[nodiscard]] Mat3 ecef_to_enu_matrix(const GeodeticCoord& observer);

/**
 * @brief Transforms an ECEF delta vector into local East-North-Up (ENU) coordinates.
 */
[[nodiscard]] Vec3 ecef_delta_to_enu(const GeodeticCoord& observer, const Vec3& delta_ecef_m);

/**
 * @brief Transforms a local ENU vector into an ECEF delta vector.
 */
[[nodiscard]] Vec3 enu_to_ecef_delta(const GeodeticCoord& observer, const Vec3& enu_m);

/**
 * @brief Computes topocentric Azimuth, Elevation, Slant Range, and Range Rate from ECEF state.
 * @param observer Stationary observer geodetic site.
 * @param target_ecef Target ECEF position (m) and velocity (m/s).
 * @return Full topocentric look solution.
 * @throws std::invalid_argument if target coincides with observer or inputs are invalid.
 */
[[nodiscard]] TopocentricLook compute_topocentric_look(
    const GeodeticCoord& observer,
    const StateVector& target_ecef);

/**
 * @brief Converts Unix timestamp (UTC seconds since 1970-01-01T00:00:00Z) to Julian Date.
 */
[[nodiscard]] double unix_time_to_julian_date(double unix_seconds) noexcept;

/**
 * @brief Computes Greenwich Mean Sidereal Time (GMST) in radians [0, 2*pi) for a Julian Date.
 * @details Implements the IAU-82 / Meeus polynomial relative to J2000.0.
 */
[[nodiscard]] double gmst_radians(double julian_date) noexcept;

/**
 * @brief Rotates an ECI/TEME state vector into ECEF using GMST and Earth's rotation vector.
 */
[[nodiscard]] StateVector eci_to_ecef(const StateVector& eci, double julian_date) noexcept;

/**
 * @brief Converts a pointing Az/El pair (degrees) to a unit ENU vector (E, N, U).
 */
[[nodiscard]] Vec3 az_el_to_unit_enu(const AzEl& az_el) noexcept;

/**
 * @brief Converts a non-zero ENU vector (E, N, U) to Azimuth [0, 360) and Elevation [-90, 90].
 * @throws std::invalid_argument if vector norm is zero or non-finite.
 */
[[nodiscard]] AzEl unit_enu_to_az_el(const Vec3& enu);

/**
 * @brief Encodes WGS84 latitude/longitude into a 6-character Maidenhead grid locator (e.g., EN80ma).
 * @throws std::invalid_argument if coordinates are out of range or non-finite.
 */
[[nodiscard]] std::string maidenhead_grid(double lat_deg, double lon_deg);

/**
 * @brief Resolves optimal continuous mount Az/El avoiding cable wrap and optionally flipping at zenith.
 * @param current_mount Current mechanical rotator position (may be in overlap zone > 360 deg).
 * @param desired_sky Desired target Az [0, 360) and El [0, 90].
 * @param limits Hardware soft limits and flip capability.
 * @return Optimal valid mount command minimizing weighted slew distance.
 * @throws std::invalid_argument if no mechanically valid pointing solution exists.
 */
[[nodiscard]] AzEl resolve_mount_angles(
    const AzEl& current_mount,
    const AzEl& desired_sky,
    const MountLimits& limits);

}  // namespace startrack
