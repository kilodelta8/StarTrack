/**
 * @file serial_port.hpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Cross-platform USB-CDC serial port discovery for Ubuntu Linux (OrdnanceOS) and macOS.
 * @details Enumerates and ranks candidate serial device paths across Linux (/dev/startrack,
 *          /dev/ttyACM*, /dev/ttyUSB*, /dev/serial/by-id/) and macOS (/dev/cu.usbmodem*,
 *          /dev/cu.usbserial*, /dev/cu.SLAB_USBtoUART*, /dev/cu.wchusbserial*), avoiding
 *          hardcoded OS-specific device assumptions.
 */

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace startrack::serial {

/**
 * @brief Target operating system classification for serial path matching.
 */
enum class HostPlatform {
    Linux,
    MacOS,
    Auto
};

/**
 * @brief Candidate serial port discovered on the host system.
 */
struct PortCandidate {
    std::string path{};      ///< Full device path (e.g. /dev/ttyACM0 or /dev/cu.usbmodem14101).
    std::string label{};     ///< Human-readable category (e.g. "startrack-udev", "macos-usbmodem").
    int priority{0};         ///< Higher priority ports are tried first during auto-discovery.
};

/**
 * @brief Evaluates whether a device path matches a valid USB serial rotator candidate.
 * @param device_path Full path or basename in /dev.
 * @param platform Platform rules to apply (defaults to HostPlatform::Auto).
 * @return Priority > 0 if matched, or 0 if the path is not a recognized USB serial port.
 */
[[nodiscard]] int classify_serial_port_priority(
    std::string_view device_path,
    HostPlatform platform = HostPlatform::Auto) noexcept;

/**
 * @brief Scans a device directory (default "/dev") and returns sorted candidate rotator serial ports.
 * @details Automatically adapts to Linux and macOS naming conventions and sorts candidates
 *          by descending priority and ascending lexicographical path order.
 */
[[nodiscard]] std::vector<PortCandidate> discover_serial_ports(
    const std::string& dev_directory = "/dev",
    HostPlatform platform = HostPlatform::Auto);

}  // namespace startrack::serial
