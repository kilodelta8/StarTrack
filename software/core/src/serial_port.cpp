/**
 * @file serial_port.cpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Cross-platform USB-CDC serial port classification and discovery for Linux and macOS.
 * @details Inspects /dev (or a specified mock directory during unit testing) to locate and
 *          prioritize ESP32-S3, RP2040, and USB-UART rotator ports across Ubuntu/OrdnanceOS
 *          and macOS without hardcoding platform-specific paths.
 */

#include "startrack/serial_port.hpp"

#include <algorithm>
#include <filesystem>

namespace startrack::serial {

namespace {

HostPlatform resolve_platform(HostPlatform requested) noexcept {
    if (requested != HostPlatform::Auto) {
        return requested;
    }
#if defined(__APPLE__)
    return HostPlatform::MacOS;
#else
    return HostPlatform::Linux;
#endif
}

std::string_view basename_of(std::string_view path) noexcept {
    const std::size_t slash = path.find_last_of('/');
    return (slash == std::string_view::npos) ? path : path.substr(slash + 1);
}

bool starts_with(std::string_view sv, std::string_view prefix) noexcept {
    return sv.size() >= prefix.size() && sv.substr(0, prefix.size()) == prefix;
}

std::string classify_label(std::string_view name, HostPlatform plat) {
    if (plat == HostPlatform::Linux) {
        if (name == "startrack" || starts_with(name, "startrack")) {
            return "linux-startrack-udev";
        }
        if (starts_with(name, "ttyACM")) {
            return "linux-usb-cdc";
        }
        if (starts_with(name, "ttyUSB")) {
            return "linux-usb-uart";
        }
    } else {
        if (starts_with(name, "cu.usbmodem")) {
            return "macos-usb-cdc";
        }
        if (starts_with(name, "cu.usbserial")) {
            return "macos-usb-serial";
        }
        if (starts_with(name, "cu.SLAB_USBtoUART") || starts_with(name, "cu.wchusbserial")) {
            return "macos-usb-bridge";
        }
    }
    return "unknown";
}

}  // namespace

int classify_serial_port_priority(std::string_view device_path, HostPlatform platform) noexcept {
    const HostPlatform plat = resolve_platform(platform);
    const std::string_view name = basename_of(device_path);

    if (plat == HostPlatform::Linux) {
        if (name == "startrack" || starts_with(name, "startrack")) {
            return 100;
        }
        if (starts_with(name, "ttyACM")) {
            return 80;
        }
        if (starts_with(name, "ttyUSB")) {
            return 70;
        }
        return 0;
    }

    // macOS: strictly prefer /dev/cu.* callout devices over /dev/tty.* dial-in devices
    if (starts_with(name, "cu.usbmodem")) {
        return 90;
    }
    if (starts_with(name, "cu.usbserial")) {
        return 80;
    }
    if (starts_with(name, "cu.SLAB_USBtoUART") || starts_with(name, "cu.wchusbserial")) {
        return 75;
    }
    return 0;
}

std::vector<PortCandidate> discover_serial_ports(
    const std::string& dev_directory,
    HostPlatform platform) {
    const HostPlatform plat = resolve_platform(platform);
    std::vector<PortCandidate> candidates;

    std::error_code ec;
    const std::filesystem::path dir(dev_directory);
    if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) {
        return candidates;
    }

    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (ec) {
            break;
        }
        const std::string full_path = entry.path().string();
        const int prio = classify_serial_port_priority(full_path, plat);
        if (prio > 0) {
            const std::string name = entry.path().filename().string();
            candidates.push_back({full_path, classify_label(name, plat), prio});
        }
    }

    std::sort(candidates.begin(), candidates.end(),
              [](const PortCandidate& a, const PortCandidate& b) {
                  if (a.priority != b.priority) {
                      return a.priority > b.priority;
                  }
                  return a.path < b.path;
              });

    return candidates;
}

}  // namespace startrack::serial
