/**
 * @file test_coordinates.cpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Unit tests for WGS84 geodetic/ECEF/ENU/ECI coordinate transforms and mount wrap logic.
 * @details Validates ellipsoid round-trips, cardinal ENU look angles, radial velocity signs,
 *          GMST at J2000.0, geostationary ECI-to-ECEF zero velocity, Maidenhead grid squares,
 *          and azimuth cable-wrap / 180-degree zenith flip resolution.
 */

#include "startrack/constants.hpp"
#include "startrack/coordinates.hpp"
#include "test_framework.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

int main() {
    using namespace startrack;
    test::TestRunner runner;

    runner.add("WGS84 Geodetic <-> ECEF Roundtrip (Equator, Poles, Mid-Lat)", [] {
        const GeodeticCoord sites[] = {
            {0.0, 0.0, 0.0},
            {90.0, 0.0, 120.5},
            {-90.0, 0.0, 2835.0},
            {39.9612, -82.9988, 275.0},   // Central Ohio (KD8UFZ)
            {27.9881, 86.9250, 8848.86},  // Mt. Everest
            {-33.8688, 151.2093, 42.0}    // Sydney
        };

        for (const auto& site : sites) {
            const Vec3 ecef = geodetic_to_ecef(site);
            const GeodeticCoord back = ecef_to_geodetic(ecef);
            STARTRACK_EXPECT_NEAR(back.lat_deg, site.lat_deg, 1e-9);
            if (std::abs(site.lat_deg) < 89.999) {
                STARTRACK_EXPECT_NEAR(back.lon_deg, site.lon_deg, 1e-9);
            }
            STARTRACK_EXPECT_NEAR(back.alt_m, site.alt_m, 1e-4);
        }

        // Exact semi-major / semi-minor verification
        const Vec3 eq = geodetic_to_ecef({0.0, 0.0, 0.0});
        STARTRACK_EXPECT_NEAR(eq.x, constants::kWgs84A, 1e-6);
        STARTRACK_EXPECT_NEAR(eq.y, 0.0, 1e-6);
        STARTRACK_EXPECT_NEAR(eq.z, 0.0, 1e-6);

        const Vec3 np = geodetic_to_ecef({90.0, 0.0, 0.0});
        STARTRACK_EXPECT_NEAR(np.z, constants::kWgs84B, 1e-6);
    });

    runner.add("Topocentric Look Angles: Zenith, Cardinals & Radial Velocity", [] {
        const GeodeticCoord obs{39.9612, -82.9988, 275.0};
        const Vec3 obs_ecef = geodetic_to_ecef(obs);

        // 1. Target 420 km directly overhead (ISS altitude) descending at 100 m/s
        const Vec3 zenith_pos = obs_ecef + enu_to_ecef_delta(obs, {0.0, 0.0, 420000.0});
        const Vec3 zenith_vel = enu_to_ecef_delta(obs, {0.0, 0.0, -100.0});
        const TopocentricLook zenith = compute_topocentric_look(obs, {zenith_pos, zenith_vel});
        STARTRACK_EXPECT_NEAR(zenith.el_deg, 90.0, 1e-9);
        STARTRACK_EXPECT_NEAR(zenith.range_m, 420000.0, 1e-6);
        STARTRACK_EXPECT_NEAR(zenith.range_rate_mps, -100.0, 1e-9);

        // 2. Target due East at 45 deg elevation moving away (East + Up)
        const Vec3 east_pos = obs_ecef + enu_to_ecef_delta(obs, {100000.0, 0.0, 100000.0});
        const Vec3 east_vel = enu_to_ecef_delta(obs, {7000.0, 0.0, 0.0});
        const TopocentricLook east = compute_topocentric_look(obs, {east_pos, east_vel});
        STARTRACK_EXPECT_NEAR(east.az_deg, 90.0, 1e-9);
        STARTRACK_EXPECT_NEAR(east.el_deg, 45.0, 1e-9);
        STARTRACK_EXPECT_NEAR(east.range_m, std::sqrt(2.0) * 100000.0, 1e-6);
        STARTRACK_EXPECT_NEAR(east.range_rate_mps, 7000.0 / std::sqrt(2.0), 1e-6);

        // 3. Target due South-West (Az = 225 deg) on horizon approaching
        const Vec3 sw_pos = obs_ecef + enu_to_ecef_delta(obs, {-50000.0, -50000.0, 0.0});
        const Vec3 sw_vel = enu_to_ecef_delta(obs, {3500.0, 3500.0, 0.0});
        const TopocentricLook sw = compute_topocentric_look(obs, {sw_pos, sw_vel});
        STARTRACK_EXPECT_NEAR(sw.az_deg, 225.0, 1e-9);
        STARTRACK_EXPECT_NEAR(sw.el_deg, 0.0, 1e-9);
        STARTRACK_EXPECT_TRUE(sw.range_rate_mps < 0.0);
        STARTRACK_EXPECT_NEAR(sw.range_rate_mps, -std::hypot(3500.0, 3500.0), 1e-6);
    });

    runner.add("GMST at J2000.0 and Geostationary ECI -> ECEF Zero Velocity", [] {
        // J2000.0 = 2000-01-01T12:00:00Z -> Unix 946728000.0
        const double jd = unix_time_to_julian_date(946728000.0);
        STARTRACK_EXPECT_NEAR(jd, constants::kJulianDateJ2000, 1e-12);
        const double gmst_deg = constants::rad_to_deg(gmst_radians(jd));
        STARTRACK_EXPECT_NEAR(gmst_deg, 280.46061837, 1e-6);

        // Geostationary satellite in ECI at R = 42164 km must have zero ECEF velocity
        constexpr double kGeoRadiusM = 42164000.0;
        const StateVector geo_eci{
            {kGeoRadiusM, 0.0, 0.0},
            {0.0, constants::kEarthOmegaRadPerSec * kGeoRadiusM, 0.0}
        };
        const StateVector geo_ecef = eci_to_ecef(geo_eci, jd);
        STARTRACK_EXPECT_NEAR(geo_ecef.position_m.norm(), kGeoRadiusM, 1e-6);
        STARTRACK_EXPECT_NEAR(geo_ecef.velocity_mps.x, 0.0, 1e-6);
        STARTRACK_EXPECT_NEAR(geo_ecef.velocity_mps.y, 0.0, 1e-6);
        STARTRACK_EXPECT_NEAR(geo_ecef.velocity_mps.z, 0.0, 1e-6);
    });

    runner.add("Maidenhead Grid Square Encoding", [] {
        STARTRACK_EXPECT_EQ(maidenhead_grid(39.9612, -82.9988), std::string("EM89mx"));
        STARTRACK_EXPECT_EQ(maidenhead_grid(40.0100, -83.0000), std::string("EN80ma"));
        STARTRACK_EXPECT_EQ(maidenhead_grid(51.5000, -0.1167), std::string("IO91wm"));
        STARTRACK_EXPECT_THROW(maidenhead_grid(95.0, 0.0), std::invalid_argument);
    });

    runner.add("Azimuth Cable-Wrap Overlap & 180-deg Zenith Flip Logic", [] {
        // Overlap case: currently at Az=355 deg, target crosses North to Az=10 deg -> command 370 deg
        const MountLimits overlap_limits{0.0, 450.0, 0.0, 90.0, false};
        const AzEl cmd1 = resolve_mount_angles({355.0, 25.0}, {10.0, 26.0}, overlap_limits);
        STARTRACK_EXPECT_NEAR(cmd1.az_deg, 370.0, 1e-9);
        STARTRACK_EXPECT_NEAR(cmd1.el_deg, 26.0, 1e-9);

        // Zenith flip case: currently at Az=180, El=86; satellite passes overhead to Az=0, El=85
        // Flipping yields Az=180, El=95 (total slew = 9 deg vs 181 deg whip!)
        const MountLimits flip_limits{0.0, 360.0, 0.0, 180.0, true};
        const AzEl cmd2 = resolve_mount_angles({180.0, 86.0}, {0.0, 85.0}, flip_limits);
        STARTRACK_EXPECT_NEAR(cmd2.az_deg, 180.0, 1e-9);
        STARTRACK_EXPECT_NEAR(cmd2.el_deg, 95.0, 1e-9);
    });

    runner.add("Coordinate Error Handling on Invalid Inputs", [] {
        STARTRACK_EXPECT_THROW(geodetic_to_ecef({91.0, 0.0, 0.0}), std::invalid_argument);
        STARTRACK_EXPECT_THROW(
            geodetic_to_ecef({std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0}),
            std::invalid_argument);
        STARTRACK_EXPECT_THROW(ecef_to_geodetic({0.0, 0.0, 0.0}), std::invalid_argument);
        STARTRACK_EXPECT_THROW(unit_enu_to_az_el({0.0, 0.0, 0.0}), std::invalid_argument);
    });

    return runner.run();
}
