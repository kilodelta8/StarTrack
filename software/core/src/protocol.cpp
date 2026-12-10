/**
 * @file protocol.cpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Implementation of Hamlib rotctld, EasyComm II, Yaesu GS-232B, and StarTrack $ST parsers.
 * @details Provides strict, allocation-light command parsing, formatting, and CRC-16/CCITT-FALSE
 *          verification for field-reliable RF/serial rotator operation.
 */

#include "startrack/protocol.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace startrack::protocol {

namespace {

std::string trim_copy(std::string_view sv) {
    std::size_t start = 0;
    while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start])) != 0) {
        ++start;
    }
    std::size_t end = sv.size();
    while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1])) != 0) {
        --end;
    }
    return std::string(sv.substr(start, end - start));
}

std::string to_upper_copy(std::string_view sv) {
    std::string out(sv);
    for (char& ch : out) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::vector<std::string> split_whitespace(std::string_view sv) {
    std::vector<std::string> tokens;
    std::size_t i = 0;
    while (i < sv.size()) {
        while (i < sv.size() && std::isspace(static_cast<unsigned char>(sv[i])) != 0) {
            ++i;
        }
        if (i >= sv.size()) {
            break;
        }
        const std::size_t start = i;
        while (i < sv.size() && std::isspace(static_cast<unsigned char>(sv[i])) == 0) {
            ++i;
        }
        tokens.emplace_back(sv.substr(start, i - start));
    }
    return tokens;
}

bool parse_double_strict(const std::string& token, double& out) {
    if (token.empty()) {
        return false;
    }
    char* end_ptr = nullptr;
    const double val = std::strtod(token.c_str(), &end_ptr);
    if (end_ptr == token.c_str() || *end_ptr != '\0' || !std::isfinite(val)) {
        return false;
    }
    out = val;
    return true;
}

bool parse_int_strict(const std::string& token, int& out) {
    if (token.empty()) {
        return false;
    }
    char* end_ptr = nullptr;
    const long val = std::strtol(token.c_str(), &end_ptr, 10);
    if (end_ptr == token.c_str() || *end_ptr != '\0') {
        return false;
    }
    out = static_cast<int>(val);
    return true;
}

bool parse_uint32_strict(const std::string& token, std::uint32_t& out) {
    if (token.empty()) {
        return false;
    }
    for (char ch : token) {
        if (std::isdigit(static_cast<unsigned char>(ch)) == 0) {
            return false;
        }
    }
    char* end_ptr = nullptr;
    const unsigned long long val = std::strtoull(token.c_str(), &end_ptr, 10);
    if (end_ptr == token.c_str() || *end_ptr != '\0' || val > 0xFFFFFFFFULL) {
        return false;
    }
    out = static_cast<std::uint32_t>(val);
    return true;
}

bool parse_hex_uint16(std::string_view hex, std::uint16_t& out) {
    if (hex.size() != 4) {
        return false;
    }
    std::uint16_t acc = 0;
    for (char ch : hex) {
        acc = static_cast<std::uint16_t>(acc << 4U);
        if (ch >= '0' && ch <= '9') {
            acc = static_cast<std::uint16_t>(acc | static_cast<std::uint16_t>(ch - '0'));
        } else if (ch >= 'A' && ch <= 'F') {
            acc = static_cast<std::uint16_t>(acc | static_cast<std::uint16_t>(10 + (ch - 'A')));
        } else if (ch >= 'a' && ch <= 'f') {
            acc = static_cast<std::uint16_t>(acc | static_cast<std::uint16_t>(10 + (ch - 'a')));
        } else {
            return false;
        }
    }
    out = acc;
    return true;
}

}  // namespace

std::uint16_t crc16_ccitt_false(std::string_view data) noexcept {
    std::uint16_t crc = 0xFFFFU;
    for (char ch : data) {
        crc = static_cast<std::uint16_t>(
            crc ^ (static_cast<std::uint16_t>(static_cast<unsigned char>(ch)) << 8U));
        for (int bit = 0; bit < 8; ++bit) {
            if ((crc & 0x8000U) != 0U) {
                crc = static_cast<std::uint16_t>(
                    (static_cast<unsigned int>(crc) << 1U) ^ 0x1021U);
            } else {
                crc = static_cast<std::uint16_t>(static_cast<unsigned int>(crc) << 1U);
            }
        }
    }
    return crc;
}

RotatorCommand parse_rotctld_command(std::string_view line) {
    RotatorCommand cmd{};
    std::string trimmed = trim_copy(line);
    if (trimmed.empty()) {
        cmd.error_message = "Empty rotctld command";
        return cmd;
    }

    if (trimmed[0] == '+') {
        cmd.extended_response = true;
        trimmed = trim_copy(std::string_view(trimmed).substr(1));
        if (trimmed.empty()) {
            cmd.error_message = "Missing command after '+' prefix";
            return cmd;
        }
    }

    const auto tokens = split_whitespace(trimmed);
    const std::string& verb = tokens[0];

    if (verb == "p" || verb == "\\get_pos") {
        if (tokens.size() != 1) {
            cmd.error_message = "get_pos takes no arguments";
            return cmd;
        }
        cmd.type = RotatorCommandType::GetPosition;
        return cmd;
    }

    if (verb == "P" || verb == "\\set_pos") {
        if (tokens.size() != 3) {
            cmd.error_message = "set_pos requires exactly 2 arguments: <az> <el>";
            return cmd;
        }
        double az = 0.0;
        double el = 0.0;
        if (!parse_double_strict(tokens[1], az) || !parse_double_strict(tokens[2], el)) {
            cmd.error_message = "Invalid numeric arguments for set_pos";
            return cmd;
        }
        if (az < -360.0 || az > 720.0 || el < -90.0 || el > 180.0) {
            cmd.error_message = "set_pos Az/El out of valid range";
            return cmd;
        }
        cmd.type = RotatorCommandType::SetPosition;
        cmd.az_deg = az;
        cmd.el_deg = el;
        return cmd;
    }

    if (verb == "S" || verb == "\\stop") {
        cmd.type = RotatorCommandType::Stop;
        return cmd;
    }

    if (verb == "K" || verb == "\\park") {
        cmd.type = RotatorCommandType::Park;
        return cmd;
    }

    if (verb == "R" || verb == "\\reset") {
        if (tokens.size() == 2) {
            int code = 0;
            if (!parse_int_strict(tokens[1], code)) {
                cmd.error_message = "Invalid reset code";
                return cmd;
            }
            cmd.reset_code = code;
        } else if (tokens.size() > 2) {
            cmd.error_message = "Too many arguments for reset";
            return cmd;
        }
        cmd.type = RotatorCommandType::Reset;
        return cmd;
    }

    if (verb == "_" || verb == "\\get_info") {
        cmd.type = RotatorCommandType::GetInfo;
        return cmd;
    }

    if (verb == "q" || verb == "Q" || verb == "\\quit") {
        cmd.type = RotatorCommandType::Quit;
        return cmd;
    }

    cmd.error_message = "Unsupported rotctld command: " + verb;
    return cmd;
}

std::string format_rotctld_position(double az_deg, double el_deg, bool extended) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    if (extended) {
        oss << "get_pos:\n"
            << "Azimuth: " << az_deg << "\n"
            << "Elevation: " << el_deg << "\n"
            << "RPRT 0\n";
    } else {
        oss << az_deg << "\n" << el_deg << "\n";
    }
    return oss.str();
}

std::string format_rotctld_rprt(int error_code) {
    return "RPRT " + std::to_string(error_code) + "\n";
}

RotatorCommand parse_easycomm2_command(std::string_view line) {
    RotatorCommand cmd{};
    const std::string upper = to_upper_copy(trim_copy(line));
    if (upper.empty()) {
        cmd.error_message = "Empty EasyComm II command";
        return cmd;
    }

    const auto tokens = split_whitespace(upper);
    bool is_query = false;
    bool is_move = false;
    bool is_stop = false;

    for (const auto& tok : tokens) {
        if (tok == "RESET") {
            cmd.type = RotatorCommandType::Reset;
            return cmd;
        }
        if (tok == "PARK") {
            cmd.type = RotatorCommandType::Park;
            return cmd;
        }
        if (tok == "SA" || tok == "SE") {
            is_stop = true;
            continue;
        }
        if (tok == "AZ" || tok == "EL") {
            is_query = true;
            continue;
        }
        if (tok.rfind("AZ", 0) == 0 && tok.size() > 2) {
            double az = 0.0;
            if (!parse_double_strict(tok.substr(2), az)) {
                cmd.error_message = "Malformed EasyComm II AZ value: " + tok;
                return cmd;
            }
            cmd.az_deg = az;
            is_move = true;
            continue;
        }
        if (tok.rfind("EL", 0) == 0 && tok.size() > 2) {
            double el = 0.0;
            if (!parse_double_strict(tok.substr(2), el)) {
                cmd.error_message = "Malformed EasyComm II EL value: " + tok;
                return cmd;
            }
            cmd.el_deg = el;
            is_move = true;
            continue;
        }
        if (tok.rfind("UP", 0) == 0 && tok.size() > 2) {
            double up = 0.0;
            if (!parse_double_strict(tok.substr(2), up) || up < 0.0) {
                cmd.error_message = "Malformed EasyComm II UP frequency: " + tok;
                return cmd;
            }
            cmd.uplink_hz = up;
            continue;
        }
        if (tok.rfind("DN", 0) == 0 && tok.size() > 2) {
            double dn = 0.0;
            if (!parse_double_strict(tok.substr(2), dn) || dn < 0.0) {
                cmd.error_message = "Malformed EasyComm II DN frequency: " + tok;
                return cmd;
            }
            cmd.downlink_hz = dn;
            continue;
        }

        cmd.error_message = "Unrecognized EasyComm II token: " + tok;
        return cmd;
    }

    if (is_stop && !is_move) {
        cmd.type = RotatorCommandType::Stop;
        return cmd;
    }
    if (is_move) {
        cmd.type = RotatorCommandType::SetPosition;
        return cmd;
    }
    if (is_query) {
        cmd.type = RotatorCommandType::GetPosition;
        return cmd;
    }

    cmd.error_message = "Incomplete EasyComm II command";
    return cmd;
}

std::string format_easycomm2_position(double az_deg, double el_deg) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1)
        << "AZ" << az_deg << " EL" << el_deg << "\n";
    return oss.str();
}

RotatorCommand parse_gs232b_command(std::string_view line) {
    RotatorCommand cmd{};
    const std::string upper = to_upper_copy(trim_copy(line));
    if (upper.empty()) {
        cmd.error_message = "Empty GS-232B command";
        return cmd;
    }

    if (upper == "C" || upper == "C2") {
        cmd.type = RotatorCommandType::GetPosition;
        return cmd;
    }
    if (upper == "S" || upper == "A" || upper == "E") {
        cmd.type = RotatorCommandType::Stop;
        return cmd;
    }
    if (upper[0] == 'M' && upper.size() >= 2) {
        double az = 0.0;
        if (!parse_double_strict(upper.substr(1), az) || az < 0.0 || az > 450.0) {
            cmd.error_message = "Invalid GS-232B M azimuth value";
            return cmd;
        }
        cmd.type = RotatorCommandType::SetPosition;
        cmd.az_deg = az;
        return cmd;
    }
    if (upper[0] == 'W' && upper.size() >= 4) {
        const auto tokens = split_whitespace(upper.substr(1));
        if (tokens.size() != 2) {
            cmd.error_message = "GS-232B W command requires <aaa> <eee>";
            return cmd;
        }
        double az = 0.0;
        double el = 0.0;
        if (!parse_double_strict(tokens[0], az) || !parse_double_strict(tokens[1], el)) {
            cmd.error_message = "Invalid GS-232B W numeric arguments";
            return cmd;
        }
        if (az < 0.0 || az > 450.0 || el < 0.0 || el > 180.0) {
            cmd.error_message = "GS-232B W angles out of valid range";
            return cmd;
        }
        cmd.type = RotatorCommandType::SetPosition;
        cmd.az_deg = az;
        cmd.el_deg = el;
        return cmd;
    }

    cmd.error_message = "Unsupported GS-232B command: " + upper;
    return cmd;
}

std::string format_gs232b_position(double az_deg, double el_deg) {
    const int az_int = static_cast<int>(std::lround(std::clamp(az_deg, 0.0, 450.0)));
    const int el_int = static_cast<int>(std::lround(std::clamp(el_deg, 0.0, 180.0)));
    char buf[32];
    std::snprintf(buf, sizeof(buf), "AZ=%03d EL=%03d\r\n", az_int, el_int);
    return std::string(buf);
}

std::string serialize_startrack_frame(const StarTrackFrame& frame) {
    if (frame.command.empty() || frame.command.size() > 16) {
        throw std::invalid_argument("StarTrack frame command must be 1..16 characters");
    }
    for (char ch : frame.command) {
        if (std::isalnum(static_cast<unsigned char>(ch)) == 0 && ch != '_') {
            throw std::invalid_argument("StarTrack frame command contains invalid characters");
        }
    }
    if (frame.payload.find('*') != std::string::npos ||
        frame.payload.find('\r') != std::string::npos ||
        frame.payload.find('\n') != std::string::npos) {
        throw std::invalid_argument("StarTrack frame payload contains forbidden delimiter");
    }

    std::ostringstream body;
    body << "ST," << frame.sequence << "," << frame.command << "," << frame.payload;
    const std::string body_str = body.str();
    const std::uint16_t crc = crc16_ccitt_false(body_str);

    char crc_hex[8];
    std::snprintf(crc_hex, sizeof(crc_hex), "%04X", static_cast<unsigned int>(crc));
    return "$" + body_str + "*" + crc_hex + "\r\n";
}

std::optional<StarTrackFrame> parse_startrack_frame(std::string_view raw_line) {
    const std::string trimmed = trim_copy(raw_line);
    if (trimmed.size() < 10 || trimmed[0] != '$') {
        return std::nullopt;
    }

    const std::size_t star_pos = trimmed.rfind('*');
    if (star_pos == std::string::npos || star_pos + 5 != trimmed.size()) {
        return std::nullopt;
    }

    const std::string_view body(trimmed.data() + 1, star_pos - 1);
    const std::string_view crc_str(trimmed.data() + star_pos + 1, 4);

    std::uint16_t provided_crc = 0;
    if (!parse_hex_uint16(crc_str, provided_crc)) {
        return std::nullopt;
    }
    if (crc16_ccitt_false(body) != provided_crc) {
        return std::nullopt;
    }

    // Split body into exactly 4 comma-delimited fields: ST, <SEQ>, <CMD>, <PAYLOAD...>
    const std::size_t c1 = body.find(',');
    if (c1 == std::string_view::npos || body.substr(0, c1) != "ST") {
        return std::nullopt;
    }
    const std::size_t c2 = body.find(',', c1 + 1);
    if (c2 == std::string_view::npos) {
        return std::nullopt;
    }
    const std::size_t c3 = body.find(',', c2 + 1);
    if (c3 == std::string_view::npos) {
        return std::nullopt;
    }

    std::uint32_t seq = 0;
    if (!parse_uint32_strict(std::string(body.substr(c1 + 1, c2 - c1 - 1)), seq)) {
        return std::nullopt;
    }

    const std::string cmd(body.substr(c2 + 1, c3 - c2 - 1));
    if (cmd.empty() || cmd.size() > 16) {
        return std::nullopt;
    }
    for (char ch : cmd) {
        if (std::isalnum(static_cast<unsigned char>(ch)) == 0 && ch != '_') {
            return std::nullopt;
        }
    }

    StarTrackFrame frame{};
    frame.sequence = seq;
    frame.command = cmd;
    frame.payload = std::string(body.substr(c3 + 1));
    return frame;
}

}  // namespace startrack::protocol
