/**
 * @file test_doppler.cpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Unit tests for VHF/UHF satellite Doppler shift and transponder frequency solvers.
 * @details Verifies radial velocity sign conventions, ISS FM crossband repeater shifts,
 *          CW beacons, inverting & non-inverting linear transponders, relativistic accuracy,
 *          and error rejection on invalid frequencies or superluminal velocities.
 */

#include "startrack/constants.hpp"
#include "startrack/doppler.hpp"
#include "test_framework.hpp"

#include <cmath>
#include <stdexcept>

int main() {
    using namespace startrack;
    test::TestRunner runner;

    runner.add("Basic Doppler Sign Convention (AOS Approaching / TCA / LOS Receding)", [] {
        // Approaching at -7000 m/s on 437.800 MHz -> positive shift of ~+10.222 kHz
        const double shift_aos = compute_doppler_shift_hz(437.800e6, -7000.0);
        STARTRACK_EXPECT_TRUE(shift_aos > 0.0);
        STARTRACK_EXPECT_NEAR(shift_aos, 437.800e6 * 7000.0 / constants::kSpeedOfLightMps, 1e-6);

        // TCA (v_r = 0) -> zero shift
        STARTRACK_EXPECT_NEAR(compute_doppler_shift_hz(145.800e6, 0.0), 0.0, 1e-12);

        // Receding at +7000 m/s on 145.800 MHz -> negative shift of ~-3.404 kHz
        const double shift_los = compute_doppler_shift_hz(145.800e6, +7000.0);
        STARTRACK_EXPECT_TRUE(shift_los < 0.0);
        STARTRACK_EXPECT_NEAR(shift_los, -145.800e6 * 7000.0 / constants::kSpeedOfLightMps, 1e-6);
    });

    runner.add("ISS Crossband FM Repeater (145.990 MHz Up / 437.800 MHz Down)", [] {
        TransponderConfig iss{};
        iss.mode = TransponderMode::FmVoice;
        iss.nominal_uplink_hz = 145.990e6;
        iss.nominal_downlink_hz = 437.800e6;

        // Approaching at -6500 m/s: tune RX higher, pre-compensate TX lower
        const DopplerSolution sol = solve_transponder_doppler(iss, -6500.0);
        STARTRACK_EXPECT_TRUE(sol.downlink_rx_hz > iss.nominal_downlink_hz);
        STARTRACK_EXPECT_TRUE(sol.uplink_tx_hz < iss.nominal_uplink_hz);
        STARTRACK_EXPECT_NEAR(sol.downlink_shift_hz, +9492.23, 0.5);
        STARTRACK_EXPECT_NEAR(sol.uplink_shift_hz, -3165.24, 0.5);

        // Verify uplink arrival at satellite hits nominal_uplink_hz exactly
        const double arrived_at_sat =
            apply_downlink_doppler_hz(sol.uplink_tx_hz, -6500.0, false);
        STARTRACK_EXPECT_NEAR(arrived_at_sat, iss.nominal_uplink_hz, 1e-4);
    });

    runner.add("CW Beacon Receive-Only Mode", [] {
        TransponderConfig cw{};
        cw.mode = TransponderMode::CwBeacon;
        cw.nominal_downlink_hz = 145.800e6;
        cw.nominal_uplink_hz = 999.0e6;  // Must be ignored in CW beacon mode

        const DopplerSolution sol = solve_transponder_doppler(cw, +5000.0);
        STARTRACK_EXPECT_NEAR(sol.uplink_tx_hz, 0.0, 1e-12);
        STARTRACK_EXPECT_NEAR(sol.uplink_shift_hz, 0.0, 1e-12);
        STARTRACK_EXPECT_TRUE(sol.downlink_rx_hz < cw.nominal_downlink_hz);
    });

    runner.add("Linear Inverting Transponder (FO-29 Mode V/U)", [] {
        // FO-29: Uplink 145.950 MHz center, Downlink 435.850 MHz center, Sum = 581.800 MHz
        TransponderConfig fo29{};
        fo29.mode = TransponderMode::LinearInverting;
        fo29.nominal_downlink_hz = 435.850e6;
        fo29.translation_hz = 581.800e6;

        // Tune +10 kHz up on downlink -> nominal uplink moves -10 kHz down (145.940 MHz)
        const DopplerSolution tca = solve_transponder_doppler(fo29, 0.0, +10000.0);
        STARTRACK_EXPECT_NEAR(tca.downlink_rx_hz, 435.860e6, 1e-6);
        STARTRACK_EXPECT_NEAR(tca.uplink_tx_hz, 145.940e6, 1e-6);

        // Same passband offset while receding at +6000 m/s
        const DopplerSolution los = solve_transponder_doppler(fo29, +6000.0, +10000.0);
        STARTRACK_EXPECT_TRUE(los.downlink_rx_hz < 435.860e6);
        STARTRACK_EXPECT_TRUE(los.uplink_tx_hz > 145.940e6);
    });

    runner.add("Linear Non-Inverting Transponder & Relativistic Consistency", [] {
        TransponderConfig non_inv{};
        non_inv.mode = TransponderMode::LinearNonInverting;
        non_inv.nominal_downlink_hz = 435.500e6;
        non_inv.translation_hz = 289.600e6;  // dn - up = 289.6 MHz -> up = 145.900 MHz
        non_inv.use_relativistic = true;

        const DopplerSolution rel = solve_transponder_doppler(non_inv, -7500.0, +5000.0);
        non_inv.use_relativistic = false;
        const DopplerSolution cls = solve_transponder_doppler(non_inv, -7500.0, +5000.0);

        // At LEO 7.5 km/s, classical and relativistic agree within < 0.2 Hz on 435 MHz
        STARTRACK_EXPECT_NEAR(rel.downlink_rx_hz, cls.downlink_rx_hz, 0.2);
        STARTRACK_EXPECT_NEAR(rel.uplink_tx_hz, cls.uplink_tx_hz, 0.1);

        // Relativistic uplink->downlink round-trip hits exact nominal uplink (145.905 MHz)
        const double arrived = apply_downlink_doppler_hz(rel.uplink_tx_hz, -7500.0, true);
        STARTRACK_EXPECT_NEAR(arrived, 145.905e6, 1e-4);
    });

    runner.add("Doppler Error Handling on Invalid Inputs", [] {
        STARTRACK_EXPECT_THROW(compute_doppler_shift_hz(0.0, 100.0), std::invalid_argument);
        STARTRACK_EXPECT_THROW(compute_doppler_shift_hz(-145.0e6, 100.0), std::invalid_argument);
        STARTRACK_EXPECT_THROW(
            compute_doppler_shift_hz(145.0e6, constants::kSpeedOfLightMps),
            std::invalid_argument);
    });

    return runner.run();
}
