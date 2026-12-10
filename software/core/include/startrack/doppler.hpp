/**
 * @file doppler.hpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Real-time Doppler shift and amateur radio satellite transponder frequency solver.
 * @details Computes first-order and longitudinal relativistic Doppler shifts across VHF/UHF
 *          amateur satellite bands (145 MHz / 435 MHz), handling FM voice, CW beacons, APRS,
 *          and inverting / non-inverting linear transponders.
 */

#pragma once

namespace startrack {

/**
 * @brief Supported amateur radio satellite operating modes for Doppler tracking.
 */
enum class TransponderMode {
    FmVoice,           ///< Fixed nominal uplink and downlink FM channels (e.g., ISS crossband).
    CwBeacon,          ///< Receive-only CW/telemetry beacon (uplink = 0 Hz).
    AprsPacket,        ///< Simplex or split packet/APRS digipeater.
    LinearInverting,   ///< Inverting SSB/CW linear transponder: f_up_nom + f_dn_nom = f_sum.
    LinearNonInverting ///< Non-inverting linear transponder: f_dn_nom = f_up_nom + f_offset.
};

/**
 * @brief Input configuration describing a satellite radio channel or transponder passband.
 */
struct TransponderConfig {
    TransponderMode mode{TransponderMode::FmVoice};
    double nominal_downlink_hz{0.0};  ///< Nominal satellite downlink frequency (Hz).
    double nominal_uplink_hz{0.0};    ///< Nominal satellite uplink frequency (Hz, 0 for RX-only).
    double translation_hz{0.0};       ///< Sum freq (inverting) or offset (dn - up, non-inverting).
    bool use_relativistic{false};     ///< Use exact longitudinal relativistic formula when true.
};

/**
 * @brief Computed Doppler-compensated radio tuning frequencies for host CAT / rigctld control.
 */
struct DopplerSolution {
    double downlink_rx_hz{0.0};      ///< Frequency to tune ground receiver (Hz).
    double uplink_tx_hz{0.0};        ///< Pre-compensated frequency to tune ground transmitter (Hz).
    double downlink_shift_hz{0.0};   ///< Signed shift applied to downlink: rx - nominal (Hz).
    double uplink_shift_hz{0.0};     ///< Signed shift applied to uplink: tx - nominal (Hz).
    double radial_velocity_mps{0.0}; ///< Radial velocity used in computation (m/s).
};

/**
 * @brief Computes first-order Doppler frequency shift: delta_f = -f0 * (v_r / c).
 * @param nominal_hz Nominal carrier frequency in Hz (must be > 0).
 * @param radial_velocity_mps Target radial velocity in m/s (< 0 approaching, > 0 receding).
 * @return Signed Doppler frequency shift in Hz.
 * @throws std::invalid_argument if frequency is non-positive or |v_r| >= c.
 */
[[nodiscard]] double compute_doppler_shift_hz(double nominal_hz, double radial_velocity_mps);

/**
 * @brief Computes received frequency applying first-order or exact longitudinal relativistic Doppler.
 * @param nominal_hz Nominal transmitted carrier frequency in Hz (> 0).
 * @param radial_velocity_mps Radial velocity in m/s (< 0 approaching).
 * @param relativistic When true, uses f0 * sqrt((1 - beta) / (1 + beta)).
 * @return Doppler-shifted received frequency in Hz.
 */
[[nodiscard]] double apply_downlink_doppler_hz(
    double nominal_hz,
    double radial_velocity_mps,
    bool relativistic = false);

/**
 * @brief Computes ground transmit frequency pre-compensated to arrive on nominal_hz at satellite.
 * @param nominal_hz Desired arrival frequency at the satellite receiver (Hz, > 0).
 * @param radial_velocity_mps Radial velocity in m/s (< 0 approaching).
 * @param relativistic When true, uses exact inverse relativistic factor.
 * @return Pre-compensated transmit frequency in Hz.
 */
[[nodiscard]] double apply_uplink_doppler_hz(
    double nominal_hz,
    double radial_velocity_mps,
    bool relativistic = false);

/**
 * @brief Solves full uplink/downlink Doppler tuning for FM, CW, APRS, or linear transponders.
 * @param config Transponder mode and nominal/translation frequencies.
 * @param radial_velocity_mps Radial velocity in m/s (< 0 approaching, > 0 receding).
 * @param user_downlink_offset_hz Optional tuning offset within a linear passband (Hz).
 * @return Complete DopplerSolution for driving rigctld / SDR CAT loops.
 */
[[nodiscard]] DopplerSolution solve_transponder_doppler(
    const TransponderConfig& config,
    double radial_velocity_mps,
    double user_downlink_offset_hz = 0.0);

}  // namespace startrack
