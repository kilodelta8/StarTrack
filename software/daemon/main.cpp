/**
 * @file main.cpp
 * @author John Durham
 * @date 2026-12-09
 * @brief Star Track tracking daemon (startrackd) exposing a Hamlib rotctld-compatible TCP server.
 * @details Listens on TCP (default 127.0.0.1:4533) for Gpredict, SatDump, and Hamlib rotctl
 *          clients, transforms world True ENU Az/El targets through the 3D IMU alignment matrix
 *          and cable-wrap / zenith-flip resolver, and serves live telemetry in both simulation
 *          and hardware-attached operating modes on Ubuntu Linux (OrdnanceOS) and macOS.
 */

#include "startrack/coordinates.hpp"
#include "startrack/imu_alignment.hpp"
#include "startrack/protocol.hpp"
#include "startrack/serial_port.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

namespace {

constexpr const char* kVersion = "0.1.0";
std::atomic<bool> g_running{true};

void handle_signal(int /*sig*/) {
    g_running.store(false);
}

struct DaemonConfig {
    std::string bind_host{"127.0.0.1"};
    std::uint16_t port{4533};
    startrack::ImuOrientation imu{};
    startrack::MountLimits limits{};
    bool simulate{true};
    bool scan_ports_only{false};
};

void print_usage() {
    std::cout
        << "startrackd v" << kVersion << " — Star Track Rotator Daemon (Hamlib rotctld TCP)\n"
        << "Usage:\n"
        << "  startrackd [options]\n"
        << "Options:\n"
        << "  --host <ip>        Bind address (default: 127.0.0.1)\n"
        << "  --port <port>      TCP rotctld port (default: 4533)\n"
        << "  --roll <deg>       Tripod roll tilt in degrees (default: 0.0)\n"
        << "  --pitch <deg>      Tripod pitch tilt in degrees (default: 0.0)\n"
        << "  --heading <deg>    Mount magnetic heading in degrees (default: 0.0)\n"
        << "  --decl <deg>       Magnetic declination East-positive (default: 0.0)\n"
        << "  --flip             Enable 180-degree elevation zenith flip mode\n"
        << "  --port-scan        List discovered USB-CDC serial ports and exit\n"
        << "  --version          Print version and exit\n"
        << "  --help             Print this help message\n";
}

double parse_double_opt(const char* raw, const char* flag) {
    char* end = nullptr;
    const double val = std::strtod(raw, &end);
    if (end == raw || *end != '\0') {
        throw std::invalid_argument(std::string("Invalid numeric value for ") + flag);
    }
    return val;
}

void send_all(int fd, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const ssize_t n = ::send(fd, data.data() + sent, data.size() - sent, 0);
        if (n <= 0) {
            break;
        }
        sent += static_cast<std::size_t>(n);
    }
}

void handle_client(
    int client_fd,
    const startrack::ImuAlignment& alignment,
    const startrack::MountLimits& limits,
    startrack::AzEl& current_mount) {
    std::string rx_buffer;
    char chunk[512];

    while (g_running.load()) {
        pollfd pfd{};
        pfd.fd = client_fd;
        pfd.events = POLLIN;
        const int ready = ::poll(&pfd, 1, 250);
        if (ready < 0) {
            break;
        }
        if (ready == 0) {
            continue;
        }

        const ssize_t n = ::recv(client_fd, chunk, sizeof(chunk), 0);
        if (n <= 0) {
            break;
        }
        rx_buffer.append(chunk, static_cast<std::size_t>(n));

        std::size_t newline_pos = std::string::npos;
        while ((newline_pos = rx_buffer.find('\n')) != std::string::npos) {
            const std::string line = rx_buffer.substr(0, newline_pos);
            rx_buffer.erase(0, newline_pos + 1);

            const auto cmd = startrack::protocol::parse_rotctld_command(line);
            using startrack::protocol::RotatorCommandType;

            switch (cmd.type) {
                case RotatorCommandType::GetPosition: {
                    const startrack::AzEl world = alignment.mount_to_world(current_mount);
                    send_all(client_fd,
                             startrack::protocol::format_rotctld_position(
                                 world.az_deg, world.el_deg, cmd.extended_response));
                    break;
                }
                case RotatorCommandType::SetPosition: {
                    try {
                        const startrack::AzEl world_tgt{*cmd.az_deg, *cmd.el_deg};
                        const startrack::AzEl raw_mount = alignment.world_to_mount(world_tgt);
                        current_mount =
                            startrack::resolve_mount_angles(current_mount, raw_mount, limits);
                        send_all(client_fd, startrack::protocol::format_rotctld_rprt(0));
                    } catch (const std::exception&) {
                        send_all(client_fd, startrack::protocol::format_rotctld_rprt(-1));
                    }
                    break;
                }
                case RotatorCommandType::Stop:
                    send_all(client_fd, startrack::protocol::format_rotctld_rprt(0));
                    break;
                case RotatorCommandType::Park:
                case RotatorCommandType::Reset:
                    current_mount = {0.0, 0.0};
                    send_all(client_fd, startrack::protocol::format_rotctld_rprt(0));
                    break;
                case RotatorCommandType::GetInfo:
                    send_all(client_fd,
                             std::string("StarTrack ") + kVersion + " (Rev 1.0)\n");
                    break;
                case RotatorCommandType::Quit:
                    return;
                case RotatorCommandType::Invalid:
                    send_all(client_fd, startrack::protocol::format_rotctld_rprt(-1));
                    break;
            }
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    try {
        DaemonConfig cfg{};
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--help" || arg == "-h") {
                print_usage();
                return 0;
            }
            if (arg == "--version" || arg == "-v") {
                std::cout << "startrackd " << kVersion << "\n";
                return 0;
            }
            if (arg == "--port-scan") {
                cfg.scan_ports_only = true;
            } else if (arg == "--flip") {
                cfg.limits.allow_el_flip = true;
                cfg.limits.max_el_deg = 180.0;
            } else if (arg == "--host" && i + 1 < argc) {
                cfg.bind_host = argv[++i];
            } else if (arg == "--port" && i + 1 < argc) {
                const long p = std::strtol(argv[++i], nullptr, 10);
                if (p <= 0 || p > 65535) {
                    throw std::invalid_argument("Port must be in 1..65535");
                }
                cfg.port = static_cast<std::uint16_t>(p);
            } else if (arg == "--roll" && i + 1 < argc) {
                cfg.imu.roll_deg = parse_double_opt(argv[++i], "--roll");
            } else if (arg == "--pitch" && i + 1 < argc) {
                cfg.imu.pitch_deg = parse_double_opt(argv[++i], "--pitch");
            } else if (arg == "--heading" && i + 1 < argc) {
                cfg.imu.mag_heading_deg = parse_double_opt(argv[++i], "--heading");
            } else if (arg == "--decl" && i + 1 < argc) {
                cfg.imu.mag_declination_deg = parse_double_opt(argv[++i], "--decl");
            } else {
                throw std::invalid_argument("Unrecognized option: " + arg);
            }
        }

        if (cfg.scan_ports_only) {
            const auto ports = startrack::serial::discover_serial_ports();
            for (const auto& p : ports) {
                std::cout << p.path << " (" << p.label << ")\n";
            }
            return 0;
        }

        const startrack::ImuAlignment alignment(cfg.imu);
        std::signal(SIGINT, handle_signal);
        std::signal(SIGTERM, handle_signal);

        const int server_fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (server_fd < 0) {
            throw std::runtime_error("Failed to create TCP socket");
        }

        const int opt = 1;
        ::setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(cfg.port);
        if (::inet_pton(AF_INET, cfg.bind_host.c_str(), &addr.sin_addr) != 1) {
            ::close(server_fd);
            throw std::invalid_argument("Invalid IPv4 bind address: " + cfg.bind_host);
        }

        if (::bind(server_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            ::close(server_fd);
            throw std::runtime_error("Failed to bind TCP port " + std::to_string(cfg.port));
        }

        if (::listen(server_fd, 4) < 0) {
            ::close(server_fd);
            throw std::runtime_error("Failed to listen on TCP socket");
        }

        std::cout << "[startrackd] v" << kVersion << " listening on " << cfg.bind_host << ":"
                  << cfg.port << " (True North heading=" << alignment.true_heading_deg()
                  << " deg)\n";

        startrack::AzEl current_mount{0.0, 0.0};
        while (g_running.load()) {
            pollfd pfd{};
            pfd.fd = server_fd;
            pfd.events = POLLIN;
            const int ready = ::poll(&pfd, 1, 250);
            if (ready <= 0) {
                continue;
            }
            const int client_fd = ::accept(server_fd, nullptr, nullptr);
            if (client_fd >= 0) {
                handle_client(client_fd, alignment, cfg.limits, current_mount);
                ::close(client_fd);
            }
        }

        ::close(server_fd);
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[startrackd] ERROR: " << ex.what() << "\n";
        return 1;
    }
}
