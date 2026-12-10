/**
 * @file doppler.cpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Implementation of VHF/UHF satellite Doppler shift and transponder tuning solver.
 * @details Supports classical first-order and longitudinal relativistic Doppler equations across
 *          FM voice, CW beacon, APRS/packet, and inverting/non-inverting linear transponders.
 */

#include "startrack/doppler.hpp"
#include "startrack/constants.hpp"

#include <cmath>
#include <stdexcept>

namespace startrack {

namespace {

void validate_doppler_inputs(double nominal_hz, double radial_velocity_mps) {
    if (!std::isfinite(nominal_hz) || nominal_hz <= 0.0) {
        throw std::invalid_argument("Nominal RF frequency must be finite and strictly positive");
    }
    if (!std::isfinite(radial_velocity_mps) ||
        std::abs(radial_velocity_mps) >= constants::kSpeedOfLightMps) {
        throw std::invalid_argument("Radial velocity must be finite and strictly subluminal");
    }
}

}  // namespace

double compute_doppler_shift_hz(double nominal_hz, double radial_velocity_mps) {
    validate_doppler_inputs(nominal_hz, radial_velocity_mps);
    return -nominal_hz * (radial_velocity_mps / constants::kSpeedOfLightMps);
}

double apply_downlink_doppler_hz(
    double nominal_hz,
    double radial_velocity_mps,
    bool relativistic) {
    validate_doppler_inputs(nominal_hz, radial_velocity_mps);
    const double beta = radial_velocity_mps / constants::kSpeedOfLightMps;
    if (relativistic) {
        return nominal_hz * std::sqrt((1.0 - beta) / (1.0 + beta));
    }
    return nominal_hz * (1.0 - beta);
}

double apply_uplink_doppler_hz(
    double nominal_hz,
    double radial_velocity_mps,
    bool relativistic) {
    validate_doppler_inputs(nominal_hz, radial_velocity_mps);
    const double beta = radial_velocity_mps / constants::kSpeedOfLightMps;
    if (relativistic) {
        return nominal_hz * std::sqrt((1.0 + beta) / (1.0 - beta));
    }
    // Exact inverse of f_arr = f_tx * (1 - beta) so satellite receives nominal_hz
    return nominal_hz / (1.0 - beta);
}

DopplerSolution solve_transponder_doppler(
    const TransponderConfig& config,
    double radial_velocity_mps,
    double user_downlink_offset_hz) {
    if (!std::isfinite(user_downlink_offset_hz)) {
        throw std::invalid_argument("User downlink offset must be finite");
    }
    if (!std::isfinite(radial_velocity_mps) ||
        std::abs(radial_velocity_mps) >= constants::kSpeedOfLightMps) {
        throw std::invalid_argument("Radial velocity must be finite and strictly subluminal");
    }

    double nom_dn = config.nominal_downlink_hz + user_downlink_offset_hz;
    double nom_up = config.nominal_uplink_hz;

    switch (config.mode) {
        case TransponderMode::CwBeacon:
            nom_up = 0.0;
            break;

        case TransponderMode::FmVoice:
        case TransponderMode::AprsPacket:
            // Fixed channel uplink/downlink (offset ignored or applied only if non-zero on downlink)
            break;

        case TransponderMode::LinearInverting:
            if (!std::isfinite(config.translation_hz) || config.translation_hz <= 0.0) {
                throw std::invalid_argument(
                    "Linear inverting transponder requires positive translation_hz (f_up + f_dn)");
            }
            nom_up = config.translation_hz - nom_dn;
            break;

        case TransponderMode::LinearNonInverting:
            if (!std::isfinite(config.translation_hz)) {
                throw std::invalid_argument("Linear non-inverting transponder offset must be finite");
            }
            nom_up = nom_dn - config.translation_hz;
            break;
    }

    if (!std::isfinite(nom_dn) || nom_dn <= 0.0) {
        throw std::invalid_argument("Computed nominal downlink frequency must be positive");
    }

    DopplerSolution solution{};
    solution.radial_velocity_mps = radial_velocity_mps;
    solution.downlink_rx_hz =
        apply_downlink_doppler_hz(nom_dn, radial_velocity_mps, config.use_relativistic);
    solution.downlink_shift_hz = solution.downlink_rx_hz - nom_dn;

    if (nom_up > 0.0) {
        solution.uplink_tx_hz =
            apply_uplink_doppler_hz(nom_up, radial_velocity_mps, config.use_relativistic);
        solution.uplink_shift_hz = solution.uplink_tx_hz - nom_up;
    } else if (config.mode == TransponderMode::LinearInverting ||
               config.mode == TransponderMode::LinearNonInverting) {
        throw std::invalid_argument("Computed nominal uplink frequency must be positive");
    }

    return solution;
}

}  // namespace startrack
