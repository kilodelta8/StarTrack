/**
 * @file protocol.hpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Parsers and formatters for Hamlib rotctld, EasyComm II, Yaesu GS-232B, and StarTrack $ST frames.
 * @details Implements deterministic protocol parsing and formatting without dynamic regex overhead,
 *          including CRC-16/CCITT-FALSE verification for the internal USB-CDC MCU serial protocol.
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace startrack::protocol {

/**
 * @brief Canonical rotator command types normalized across rotctld, EasyComm II, and GS-232B.
 */
enum class RotatorCommandType {
    Invalid,
    GetPosition,
    SetPosition,
    Stop,
    Park,
    Reset,
    GetInfo,
    Quit
};

/**
 * @brief Parsed rotator command normalized from any supported external protocol.
 */
struct RotatorCommand {
    RotatorCommandType type{RotatorCommandType::Invalid};
    std::optional<double> az_deg{};         ///< Target azimuth in degrees (when provided).
    std::optional<double> el_deg{};         ///< Target elevation in degrees (when provided).
    std::optional<double> uplink_hz{};      ///< Optional EasyComm II UP frequency (Hz).
    std::optional<double> downlink_hz{};    ///< Optional EasyComm II DN frequency (Hz).
    bool extended_response{false};          ///< True if rotctld '+' extended response requested.
    int reset_code{0};                      ///< Reset code for rotctld 'R <n>' commands.
    std::string error_message{};            ///< Diagnostic reason when type == Invalid.
};

/**
 * @brief Decoded StarTrack internal wire protocol frame ($ST,<SEQ>,<CMD>,<PAYLOAD>*<CRC16>).
 */
struct StarTrackFrame {
    std::uint32_t sequence{0};
    std::string command{};
    std::string payload{};
};

/**
 * @brief Computes CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF, no reflection, no final XOR).
 */
[[nodiscard]] std::uint16_t crc16_ccitt_false(std::string_view data) noexcept;

/**
 * @brief Parses a single line of the Hamlib rotctld network protocol (short and long commands).
 * @details Supports p/get_pos, P/set_pos, S/stop, K/park, R/reset, _/get_info, q/quit,
 *          and optional '+' extended response prefix.
 */
[[nodiscard]] RotatorCommand parse_rotctld_command(std::string_view line);

/**
 * @brief Formats a Hamlib rotctld position response for 'p' / '+p' queries.
 */
[[nodiscard]] std::string format_rotctld_position(
    double az_deg,
    double el_deg,
    bool extended = false);

/**
 * @brief Formats a Hamlib rotctld RPRT return code line (e.g., "RPRT 0\n").
 */
[[nodiscard]] std::string format_rotctld_rprt(int error_code);

/**
 * @brief Parses an EasyComm II ASCII command line (AZ/EL move, query, SA/SE stop, RESET, PARK).
 */
[[nodiscard]] RotatorCommand parse_easycomm2_command(std::string_view line);

/**
 * @brief Formats an EasyComm II position response ("AZ123.4 EL045.6\n").
 */
[[nodiscard]] std::string format_easycomm2_position(double az_deg, double el_deg);

/**
 * @brief Parses a Yaesu GS-232B command line (W<aaa> <eee>, M<aaa>, C, C2, S, A, E).
 */
[[nodiscard]] RotatorCommand parse_gs232b_command(std::string_view line);

/**
 * @brief Formats a Yaesu GS-232B C2 dual-axis status reply ("AZ=180 EL=045\r\n").
 */
[[nodiscard]] std::string format_gs232b_position(double az_deg, double el_deg);

/**
 * @brief Serializes a StarTrack wire frame into "$ST,<SEQ>,<CMD>,<PAYLOAD>*<CRC16>\r\n".
 * @throws std::invalid_argument if command or payload contains framing delimiters ('*', '\r', '\n').
 */
[[nodiscard]] std::string serialize_startrack_frame(const StarTrackFrame& frame);

/**
 * @brief Parses and CRC-validates a StarTrack wire frame.
 * @return Populated StarTrackFrame on valid syntax & checksum, or std::nullopt on failure.
 */
[[nodiscard]] std::optional<StarTrackFrame> parse_startrack_frame(std::string_view raw_line);

}  // namespace startrack::protocol
