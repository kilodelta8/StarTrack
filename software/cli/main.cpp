/**
 * @file main.cpp
 * @author John Durham
 * @date 2026-12-09
 * @brief Star Track command-line utility (startrack-cli) for field RF, alignment, and serial diagnostics.
 * @details Provides offline CLI subcommands built on startrack_core: cross-platform USB-CDC
 *          port discovery, Maidenhead/WGS84 geodetic calculations, VHF/UHF Doppler shift solver,
 *          3D IMU tilt/True-North alignment projection, and CRC-16 $ST wire frame generation.
 */

#include "startrack/constants.hpp"
#include "startrack/coordinates.hpp"
#include "startrack/doppler.hpp"
#include "startrack/imu_alignment.hpp"
#include "startrack/protocol.hpp"
#include "startrack/serial_port.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr const char* kVersion = "0.1.0";

void print_usage() {
    std::cout
        << "startrack-cli v" << kVersion << " — Star Track Field Utility\n"
        << "Usage:\n"
        << "  startrack-cli --version\n"
        << "  startrack-cli --help\n"
        << "  startrack-cli ports\n"
        << "  startrack-cli grid <lat_deg> <lon_deg> [alt_m]\n"
        << "  startrack-cli doppler <fm|cw|aprs|lin-inv|lin-noninv> <dn_mhz> <up_mhz> <vr_mps> [trans_mhz]\n"
        << "  startrack-cli align <roll_deg> <pitch_deg> <mag_hdg_deg> <decl_deg> <world_az> <world_el>\n"
        << "  startrack-cli frame <seq> <cmd> <payload>\n";
}

double parse_arg_double(const char* raw, const char* label) {
    char* end = nullptr;
    const double val = std::strtod(raw, &end);
    if (end == raw || *end != '\0') {
        throw std::invalid_argument(std::string("Invalid numeric argument for ") + label);
    }
    return val;
}

startrack::TransponderMode parse_mode(const std::string& mode) {
    if (mode == "fm") {
        return startrack::TransponderMode::FmVoice;
    }
    if (mode == "cw") {
        return startrack::TransponderMode::CwBeacon;
    }
    if (mode == "aprs") {
        return startrack::TransponderMode::AprsPacket;
    }
    if (mode == "lin-inv") {
        return startrack::TransponderMode::LinearInverting;
    }
    if (mode == "lin-noninv") {
        return startrack::TransponderMode::LinearNonInverting;
    }
    throw std::invalid_argument("Unknown transponder mode: " + mode);
}

}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc < 2) {
            print_usage();
            return 0;
        }

        const std::string cmd = argv[1];
        if (cmd == "--help" || cmd == "-h") {
            print_usage();
            return 0;
        }
        if (cmd == "--version" || cmd == "-v") {
            std::cout << "startrack-cli " << kVersion << "\n";
            return 0;
        }

        if (cmd == "ports") {
            const auto ports = startrack::serial::discover_serial_ports();
            if (ports.empty()) {
                std::cout << "No USB-CDC rotator serial ports discovered.\n";
                return 0;
            }
            for (const auto& p : ports) {
                std::cout << p.path << "\t[" << p.label << ", prio=" << p.priority << "]\n";
            }
            return 0;
        }

        if (cmd == "grid") {
            if (argc < 4) {
                throw std::invalid_argument("Usage: startrack-cli grid <lat_deg> <lon_deg> [alt_m]");
            }
            const double lat = parse_arg_double(argv[2], "lat_deg");
            const double lon = parse_arg_double(argv[3], "lon_deg");
            const double alt = (argc >= 5) ? parse_arg_double(argv[4], "alt_m") : 0.0;

            const std::string grid = startrack::maidenhead_grid(lat, lon);
            const startrack::Vec3 ecef = startrack::geodetic_to_ecef({lat, lon, alt});
            std::cout << std::fixed << std::setprecision(3)
                      << "Maidenhead: " << grid << "\n"
                      << "ECEF (m):   X=" << ecef.x << " Y=" << ecef.y << " Z=" << ecef.z << "\n";
            return 0;
        }

        if (cmd == "doppler") {
            if (argc < 6) {
                throw std::invalid_argument(
                    "Usage: startrack-cli doppler <fm|cw|aprs|lin-inv|lin-noninv> <dn_mhz> <up_mhz> <vr_mps> [trans_mhz]");
            }
            startrack::TransponderConfig cfg{};
            cfg.mode = parse_mode(argv[2]);
            cfg.nominal_downlink_hz = parse_arg_double(argv[3], "dn_mhz") * 1e6;
            cfg.nominal_uplink_hz = parse_arg_double(argv[4], "up_mhz") * 1e6;
            const double vr = parse_arg_double(argv[5], "vr_mps");
            if (argc >= 7) {
                cfg.translation_hz = parse_arg_double(argv[6], "trans_mhz") * 1e6;
            }

            const auto sol = startrack::solve_transponder_doppler(cfg, vr);
            std::cout << std::fixed << std::setprecision(1)
                      << "Downlink RX: " << sol.downlink_rx_hz << " Hz (shift "
                      << sol.downlink_shift_hz << " Hz)\n"
                      << "Uplink TX:   " << sol.uplink_tx_hz << " Hz (shift "
                      << sol.uplink_shift_hz << " Hz)\n";
            return 0;
        }

        if (cmd == "align") {
            if (argc < 8) {
                throw std::invalid_argument(
                    "Usage: startrack-cli align <roll> <pitch> <mag_hdg> <decl> <world_az> <world_el>");
            }
            const startrack::ImuOrientation ori{
                parse_arg_double(argv[2], "roll"),
                parse_arg_double(argv[3], "pitch"),
                parse_arg_double(argv[4], "mag_hdg"),
                parse_arg_double(argv[5], "decl")
            };
            const startrack::AzEl world{
                parse_arg_double(argv[6], "world_az"),
                parse_arg_double(argv[7], "world_el")
            };
            const startrack::ImuAlignment align(ori);
            const startrack::AzEl mount = align.world_to_mount(world);
            std::cout << std::fixed << std::setprecision(3)
                      << "True Heading: " << align.true_heading_deg() << " deg\n"
                      << "Mount Az/El:  Az=" << mount.az_deg << " deg, El=" << mount.el_deg << " deg\n";
            return 0;
        }

        if (cmd == "frame") {
            if (argc < 5) {
                throw std::invalid_argument("Usage: startrack-cli frame <seq> <cmd> <payload>");
            }
            const auto seq = static_cast<std::uint32_t>(std::strtoul(argv[2], nullptr, 10));
            const startrack::protocol::StarTrackFrame f{seq, argv[3], argv[4]};
            std::cout << startrack::protocol::serialize_startrack_frame(f);
            return 0;
        }

        throw std::invalid_argument("Unknown command: " + cmd);
    } catch (const std::exception& ex) {
        std::cerr << "[startrack-cli] ERROR: " << ex.what() << "\n";
        return 1;
    }
}
