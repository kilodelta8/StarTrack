/**
 * @file coordinates.cpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Implementation of WGS84 geodetic, ECEF, ECI/GMST, ENU look-angle, and mount-wrap math.
 * @details All formulas follow docs/ARCHITECTURE.md Sections 2 and 5 with strict validation
 *          against NaN/Inf inputs and mechanical boundary singularities.
 */

#include "startrack/coordinates.hpp"
#include "startrack/constants.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace startrack {

namespace {

void require_finite(double value, const char* name) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument(std::string("Non-finite coordinate input: ") + name);
    }
}

void require_finite_vec(const Vec3& v, const char* name) {
    if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z)) {
        throw std::invalid_argument(std::string("Non-finite vector input: ") + name);
    }
}

}  // namespace

double Vec3::norm() const noexcept {
    return std::sqrt(x * x + y * y + z * z);
}

Vec3 Vec3::normalized() const {
    require_finite_vec(*this, "Vec3::normalized");
    const double n = norm();
    if (n <= 1e-15) {
        throw std::invalid_argument("Cannot normalize zero-length vector");
    }
    return {x / n, y / n, z / n};
}

Mat3 Mat3::transpose() const noexcept {
    Mat3 t{};
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) {
            t.m[r][c] = m[c][r];
        }
    }
    return t;
}

double Mat3::determinant() const noexcept {
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
         - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
         + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

Vec3 Mat3::operator*(const Vec3& v) const noexcept {
    return {
        m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
        m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
        m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z
    };
}

Mat3 Mat3::operator*(const Mat3& rhs) const noexcept {
    Mat3 result{};
    for (std::size_t r = 0; r < 3; ++r) {
        for (std::size_t c = 0; c < 3; ++c) {
            double sum = 0.0;
            for (std::size_t k = 0; k < 3; ++k) {
                sum += m[r][k] * rhs.m[k][c];
            }
            result.m[r][c] = sum;
        }
    }
    return result;
}

Vec3 geodetic_to_ecef(const GeodeticCoord& geo) {
    require_finite(geo.lat_deg, "lat_deg");
    require_finite(geo.lon_deg, "lon_deg");
    require_finite(geo.alt_m, "alt_m");

    if (geo.lat_deg < -90.0 || geo.lat_deg > 90.0) {
        throw std::invalid_argument("Geodetic latitude must be in [-90, 90] degrees");
    }

    const double lat = constants::deg_to_rad(geo.lat_deg);
    const double lon = constants::deg_to_rad(geo.lon_deg);
    const double sin_lat = std::sin(lat);
    const double cos_lat = std::cos(lat);
    const double sin_lon = std::sin(lon);
    const double cos_lon = std::cos(lon);

    const double n = constants::kWgs84A / std::sqrt(1.0 - constants::kWgs84E2 * sin_lat * sin_lat);

    return {
        (n + geo.alt_m) * cos_lat * cos_lon,
        (n + geo.alt_m) * cos_lat * sin_lon,
        (n * (1.0 - constants::kWgs84E2) + geo.alt_m) * sin_lat
    };
}

GeodeticCoord ecef_to_geodetic(const Vec3& ecef_m) {
    require_finite_vec(ecef_m, "ecef_m");
    const double r_norm = ecef_m.norm();
    if (r_norm < 1.0) {
        throw std::invalid_argument("ECEF position is too close to Earth center");
    }

    const double p = std::hypot(ecef_m.x, ecef_m.y);
    if (p < 1e-10) {
        const double lat_deg = (ecef_m.z >= 0.0) ? 90.0 : -90.0;
        const double alt_m = std::abs(ecef_m.z) - constants::kWgs84B;
        return {lat_deg, 0.0, alt_m};
    }

    const double lon_rad = std::atan2(ecef_m.y, ecef_m.x);
    double lat_rad = std::atan2(ecef_m.z, p * (1.0 - constants::kWgs84E2));

    double n = constants::kWgs84A;
    for (int iter = 0; iter < 12; ++iter) {
        const double sin_lat = std::sin(lat_rad);
        n = constants::kWgs84A / std::sqrt(1.0 - constants::kWgs84E2 * sin_lat * sin_lat);
        const double next_lat = std::atan2(ecef_m.z + constants::kWgs84E2 * n * sin_lat, p);
        if (std::abs(next_lat - lat_rad) < 1e-13) {
            lat_rad = next_lat;
            break;
        }
        lat_rad = next_lat;
    }

    const double sin_lat = std::sin(lat_rad);
    const double cos_lat = std::cos(lat_rad);
    n = constants::kWgs84A / std::sqrt(1.0 - constants::kWgs84E2 * sin_lat * sin_lat);

    double alt_m = 0.0;
    if (std::abs(cos_lat) > 1e-6) {
        alt_m = (p / cos_lat) - n;
    } else {
        alt_m = (std::abs(ecef_m.z) / std::abs(sin_lat)) - n * (1.0 - constants::kWgs84E2);
    }

    return {
        constants::rad_to_deg(lat_rad),
        constants::rad_to_deg(lon_rad),
        alt_m
    };
}

Mat3 ecef_to_enu_matrix(const GeodeticCoord& observer) {
    require_finite(observer.lat_deg, "observer.lat_deg");
    require_finite(observer.lon_deg, "observer.lon_deg");
    if (observer.lat_deg < -90.0 || observer.lat_deg > 90.0) {
        throw std::invalid_argument("Observer latitude must be in [-90, 90] degrees");
    }

    const double lat = constants::deg_to_rad(observer.lat_deg);
    const double lon = constants::deg_to_rad(observer.lon_deg);
    const double sin_lat = std::sin(lat);
    const double cos_lat = std::cos(lat);
    const double sin_lon = std::sin(lon);
    const double cos_lon = std::cos(lon);

    Mat3 r{};
    r.m[0] = {-sin_lon, cos_lon, 0.0};
    r.m[1] = {-sin_lat * cos_lon, -sin_lat * sin_lon, cos_lat};
    r.m[2] = {cos_lat * cos_lon, cos_lat * sin_lon, sin_lat};
    return r;
}

Vec3 ecef_delta_to_enu(const GeodeticCoord& observer, const Vec3& delta_ecef_m) {
    require_finite_vec(delta_ecef_m, "delta_ecef_m");
    return ecef_to_enu_matrix(observer) * delta_ecef_m;
}

Vec3 enu_to_ecef_delta(const GeodeticCoord& observer, const Vec3& enu_m) {
    require_finite_vec(enu_m, "enu_m");
    return ecef_to_enu_matrix(observer).transpose() * enu_m;
}

TopocentricLook compute_topocentric_look(
    const GeodeticCoord& observer,
    const StateVector& target_ecef) {
    require_finite_vec(target_ecef.position_m, "target_ecef.position_m");
    require_finite_vec(target_ecef.velocity_mps, "target_ecef.velocity_mps");

    const Vec3 obs_ecef = geodetic_to_ecef(observer);
    const Vec3 delta_pos = target_ecef.position_m - obs_ecef;
    const double range = delta_pos.norm();
    if (range <= 1e-9) {
        throw std::invalid_argument("Target position coincides with observer position");
    }

    const Mat3 r_enu = ecef_to_enu_matrix(observer);
    const Vec3 rho_enu = r_enu * delta_pos;
    const Vec3 vel_enu = r_enu * target_ecef.velocity_mps;

    const AzEl angles = unit_enu_to_az_el(rho_enu);
    const double range_rate = Vec3::dot(rho_enu, vel_enu) / range;

    return {
        angles.az_deg,
        angles.el_deg,
        range,
        range_rate
    };
}

double unix_time_to_julian_date(double unix_seconds) noexcept {
    return constants::kJulianDateUnixEpoch + (unix_seconds / constants::kSecondsPerDay);
}

double gmst_radians(double julian_date) noexcept {
    const double d = julian_date - constants::kJulianDateJ2000;
    const double t = d / 36525.0;
    const double gmst_deg =
        280.46061837
        + 360.98564736629 * d
        + 0.000387933 * t * t
        - (t * t * t) / 38710000.0;
    return constants::deg_to_rad(constants::wrap_360(gmst_deg));
}

StateVector eci_to_ecef(const StateVector& eci, double julian_date) noexcept {
    const double theta = gmst_radians(julian_date);
    const double c = std::cos(theta);
    const double s = std::sin(theta);

    const Vec3 r_ecef{
        c * eci.position_m.x + s * eci.position_m.y,
        -s * eci.position_m.x + c * eci.position_m.y,
        eci.position_m.z
    };

    const Vec3 v_rot{
        c * eci.velocity_mps.x + s * eci.velocity_mps.y,
        -s * eci.velocity_mps.x + c * eci.velocity_mps.y,
        eci.velocity_mps.z
    };

    // v_ecef = R_z(theta) * v_eci - omega_E x r_ecef
    const Vec3 v_ecef{
        v_rot.x + constants::kEarthOmegaRadPerSec * r_ecef.y,
        v_rot.y - constants::kEarthOmegaRadPerSec * r_ecef.x,
        v_rot.z
    };

    return {r_ecef, v_ecef};
}

Vec3 az_el_to_unit_enu(const AzEl& az_el) noexcept {
    const double az = constants::deg_to_rad(az_el.az_deg);
    const double el = constants::deg_to_rad(az_el.el_deg);
    const double cos_el = std::cos(el);
    return {
        cos_el * std::sin(az),
        cos_el * std::cos(az),
        std::sin(el)
    };
}

AzEl unit_enu_to_az_el(const Vec3& enu) {
    require_finite_vec(enu, "enu");
    const double norm = enu.norm();
    if (norm <= 1e-15) {
        throw std::invalid_argument("Cannot compute Az/El for zero-length ENU vector");
    }

    const double horiz = std::hypot(enu.x, enu.y);
    const double el_deg = constants::rad_to_deg(std::atan2(enu.z, horiz));
    double az_deg = 0.0;
    if (horiz > 1e-12) {
        az_deg = constants::wrap_360(constants::rad_to_deg(std::atan2(enu.x, enu.y)));
    }
    return {az_deg, el_deg};
}

std::string maidenhead_grid(double lat_deg, double lon_deg) {
    require_finite(lat_deg, "lat_deg");
    require_finite(lon_deg, "lon_deg");
    if (lat_deg < -90.0 || lat_deg > 90.0 || lon_deg < -180.0 || lon_deg > 180.0) {
        throw std::invalid_argument("Latitude/Longitude out of bounds for Maidenhead encoding");
    }

    // Clamp exact upper boundary to stay inside grid indices [0..17], [0..9], [0..23]
    const double adj_lon = std::clamp(lon_deg + 180.0, 0.0, 359.9999999);
    const double adj_lat = std::clamp(lat_deg + 90.0, 0.0, 179.9999999);

    const int field_lon = static_cast<int>(adj_lon / 20.0);
    const int field_lat = static_cast<int>(adj_lat / 10.0);

    const double rem_lon_1 = adj_lon - static_cast<double>(field_lon) * 20.0;
    const double rem_lat_1 = adj_lat - static_cast<double>(field_lat) * 10.0;

    const int sq_lon = static_cast<int>(rem_lon_1 / 2.0);
    const int sq_lat = static_cast<int>(rem_lat_1);

    const double rem_lon_2 = rem_lon_1 - static_cast<double>(sq_lon) * 2.0;
    const double rem_lat_2 = rem_lat_1 - static_cast<double>(sq_lat);

    const int sub_lon = static_cast<int>(rem_lon_2 * 12.0);
    const int sub_lat = static_cast<int>(rem_lat_2 * 24.0);

    std::string grid(6, 'A');
    grid[0] = static_cast<char>('A' + field_lon);
    grid[1] = static_cast<char>('A' + field_lat);
    grid[2] = static_cast<char>('0' + sq_lon);
    grid[3] = static_cast<char>('0' + sq_lat);
    grid[4] = static_cast<char>('a' + sub_lon);
    grid[5] = static_cast<char>('a' + sub_lat);
    return grid;
}

AzEl resolve_mount_angles(
    const AzEl& current_mount,
    const AzEl& desired_sky,
    const MountLimits& limits) {
    require_finite(current_mount.az_deg, "current_mount.az_deg");
    require_finite(current_mount.el_deg, "current_mount.el_deg");
    require_finite(desired_sky.az_deg, "desired_sky.az_deg");
    require_finite(desired_sky.el_deg, "desired_sky.el_deg");

    if (limits.min_az_deg > limits.max_az_deg || limits.min_el_deg > limits.max_el_deg) {
        throw std::invalid_argument("Invalid mount limits (min exceeds max)");
    }

    bool found = false;
    double best_cost = std::numeric_limits<double>::infinity();
    AzEl best_solution{};

    auto evaluate_branch = [&](double base_az, double target_el, double branch_penalty) {
        if (target_el < limits.min_el_deg - 1e-9 || target_el > limits.max_el_deg + 1e-9) {
            return;
        }
        const double clamped_el = std::clamp(target_el, limits.min_el_deg, limits.max_el_deg);
        const double wrapped_base = constants::wrap_360(base_az);

        for (int turn = -1; turn <= 2; ++turn) {
            const double cand_az = wrapped_base + 360.0 * static_cast<double>(turn);
            if (cand_az < limits.min_az_deg - 1e-9 || cand_az > limits.max_az_deg + 1e-9) {
                continue;
            }
            const double clamped_az = std::clamp(cand_az, limits.min_az_deg, limits.max_az_deg);
            const double cost = std::abs(clamped_az - current_mount.az_deg)
                              + std::abs(clamped_el - current_mount.el_deg)
                              + branch_penalty;
            if (cost < best_cost) {
                best_cost = cost;
                best_solution = {clamped_az, clamped_el};
                found = true;
            }
        }
    };

    // Normal unflipped pointing branch
    evaluate_branch(desired_sky.az_deg, desired_sky.el_deg, 0.0);

    // Optional 180-degree zenith flip branch: (Az + 180, 180 - El)
    if (limits.allow_el_flip && limits.max_el_deg > 90.0) {
        evaluate_branch(desired_sky.az_deg + 180.0, 180.0 - desired_sky.el_deg, 1e-3);
    }

    if (!found) {
        throw std::invalid_argument("No valid mount Az/El solution within hardware soft limits");
    }

    return best_solution;
}

}  // namespace startrack
