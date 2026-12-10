/**
 * @file test_protocol.cpp
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief Unit tests for rotctld, EasyComm II, GS-232B, StarTrack $ST CRC-16, and serial discovery.
 * @details Verifies protocol command parsing, response formatting, standard CRC-16/CCITT-FALSE
 *          test vector ("123456789" -> 0x29B1), frame corruption rejection, and Linux/macOS
 *          serial port auto-discovery ranking.
 */

#include "startrack/protocol.hpp"
#include "startrack/serial_port.hpp"
#include "test_framework.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>

int main() {
    using namespace startrack::protocol;
    using namespace startrack::serial;
    startrack::test::TestRunner runner;

    runner.add("CRC-16/CCITT-FALSE Standard Check Vector", [] {
        // Canonical check value for CRC-16/CCITT-FALSE over ASCII "123456789" is 0x29B1
        STARTRACK_EXPECT_EQ(crc16_ccitt_false("123456789"), static_cast<std::uint16_t>(0x29B1U));
    });

    runner.add("Hamlib rotctld Parser & Formatter", [] {
        const auto p = parse_rotctld_command("p\n");
        STARTRACK_EXPECT_TRUE(p.type == RotatorCommandType::GetPosition);
        STARTRACK_EXPECT_FALSE(p.extended_response);

        const auto ext_p = parse_rotctld_command("+\\get_pos\r\n");
        STARTRACK_EXPECT_TRUE(ext_p.type == RotatorCommandType::GetPosition);
        STARTRACK_EXPECT_TRUE(ext_p.extended_response);

        const auto set = parse_rotctld_command("P 142.35 38.20\n");
        STARTRACK_EXPECT_TRUE(set.type == RotatorCommandType::SetPosition);
        STARTRACK_EXPECT_TRUE(set.az_deg.has_value() && set.el_deg.has_value());
        STARTRACK_EXPECT_NEAR(*set.az_deg, 142.35, 1e-9);
        STARTRACK_EXPECT_NEAR(*set.el_deg, 38.20, 1e-9);

        const auto stop = parse_rotctld_command("S");
        STARTRACK_EXPECT_TRUE(stop.type == RotatorCommandType::Stop);

        const auto park = parse_rotctld_command("\\park");
        STARTRACK_EXPECT_TRUE(park.type == RotatorCommandType::Park);

        const auto rst = parse_rotctld_command("R 1");
        STARTRACK_EXPECT_TRUE(rst.type == RotatorCommandType::Reset);
        STARTRACK_EXPECT_EQ(rst.reset_code, 1);

        const auto bad = parse_rotctld_command("P 999.0 10.0");
        STARTRACK_EXPECT_TRUE(bad.type == RotatorCommandType::Invalid);

        STARTRACK_EXPECT_EQ(format_rotctld_position(142.35, 38.2, false),
                            std::string("142.35\n38.20\n"));
        STARTRACK_EXPECT_EQ(format_rotctld_rprt(0), std::string("RPRT 0\n"));
    });

    runner.add("EasyComm II Parser & Formatter", [] {
        const auto move = parse_easycomm2_command("AZ185.4 EL042.5 UP145990000 DN437800000\n");
        STARTRACK_EXPECT_TRUE(move.type == RotatorCommandType::SetPosition);
        STARTRACK_EXPECT_NEAR(*move.az_deg, 185.4, 1e-9);
        STARTRACK_EXPECT_NEAR(*move.el_deg, 42.5, 1e-9);
        STARTRACK_EXPECT_NEAR(*move.uplink_hz, 145990000.0, 1e-6);
        STARTRACK_EXPECT_NEAR(*move.downlink_hz, 437800000.0, 1e-6);

        const auto query = parse_easycomm2_command("AZ EL");
        STARTRACK_EXPECT_TRUE(query.type == RotatorCommandType::GetPosition);

        const auto stop = parse_easycomm2_command("SA SE");
        STARTRACK_EXPECT_TRUE(stop.type == RotatorCommandType::Stop);

        STARTRACK_EXPECT_EQ(format_easycomm2_position(185.4, 42.5),
                            std::string("AZ185.4 EL42.5\n"));
    });

    runner.add("Yaesu GS-232B Parser & Formatter", [] {
        const auto w = parse_gs232b_command("W180 045\r\n");
        STARTRACK_EXPECT_TRUE(w.type == RotatorCommandType::SetPosition);
        STARTRACK_EXPECT_NEAR(*w.az_deg, 180.0, 1e-9);
        STARTRACK_EXPECT_NEAR(*w.el_deg, 45.0, 1e-9);

        const auto m = parse_gs232b_command("M090");
        STARTRACK_EXPECT_TRUE(m.type == RotatorCommandType::SetPosition);
        STARTRACK_EXPECT_NEAR(*m.az_deg, 90.0, 1e-9);
        STARTRACK_EXPECT_FALSE(m.el_deg.has_value());

        const auto c2 = parse_gs232b_command("C2");
        STARTRACK_EXPECT_TRUE(c2.type == RotatorCommandType::GetPosition);

        STARTRACK_EXPECT_EQ(format_gs232b_position(180.4, 44.6),
                            std::string("AZ=180 EL=045\r\n"));
    });

    runner.add("StarTrack $ST Wire Protocol Serialize, Parse & CRC Rejection", [] {
        const StarTrackFrame tx{42U, "MOVE", R"({"az":142.35,"el":38.20,"vel":15.0})"};
        const std::string wire = serialize_startrack_frame(tx);

        const auto rx = parse_startrack_frame(wire);
        STARTRACK_EXPECT_TRUE(rx.has_value());
        STARTRACK_EXPECT_EQ(rx->sequence, 42U);
        STARTRACK_EXPECT_EQ(rx->command, std::string("MOVE"));
        STARTRACK_EXPECT_EQ(rx->payload, tx.payload);

        // Corrupt a single payload digit -> CRC must reject
        std::string corrupted = wire;
        const std::size_t pos = corrupted.find("142");
        STARTRACK_EXPECT_TRUE(pos != std::string::npos);
        corrupted[pos] = '2';
        STARTRACK_EXPECT_FALSE(parse_startrack_frame(corrupted).has_value());

        // Forbidden delimiter in payload throws on serialize
        STARTRACK_EXPECT_THROW(
            serialize_startrack_frame({1U, "MOVE", "bad*payload"}),
            std::invalid_argument);
    });

    runner.add("Cross-Platform Serial Port Classification & Discovery (Linux & macOS)", [] {
        // Linux ranking: /dev/startrack > /dev/ttyACM0 > /dev/ttyUSB0, ignore ttyS0
        STARTRACK_EXPECT_TRUE(
            classify_serial_port_priority("/dev/startrack", HostPlatform::Linux) >
            classify_serial_port_priority("/dev/ttyACM0", HostPlatform::Linux));
        STARTRACK_EXPECT_TRUE(
            classify_serial_port_priority("/dev/ttyACM0", HostPlatform::Linux) >
            classify_serial_port_priority("/dev/ttyUSB0", HostPlatform::Linux));
        STARTRACK_EXPECT_EQ(classify_serial_port_priority("/dev/ttyS0", HostPlatform::Linux), 0);

        // macOS ranking: /dev/cu.usbmodem* > /dev/cu.usbserial* > SLAB, ignore /dev/tty.*
        STARTRACK_EXPECT_TRUE(
            classify_serial_port_priority("/dev/cu.usbmodem14101", HostPlatform::MacOS) >
            classify_serial_port_priority("/dev/cu.usbserial-0001", HostPlatform::MacOS));
        STARTRACK_EXPECT_EQ(
            classify_serial_port_priority("/dev/tty.usbmodem14101", HostPlatform::MacOS), 0);

        // Live filesystem discovery test against a temporary mock /dev directory
        const auto mock_dev = std::filesystem::temp_directory_path() / "startrack_mock_dev_test";
        std::filesystem::remove_all(mock_dev);
        std::filesystem::create_directories(mock_dev);
        for (const char* name : {"cu.usbserial-1", "cu.usbmodem2101", "tty.Bluetooth-Incoming-Port",
                                 "ttyACM0", "startrack", "ttyUSB0"}) {
            std::ofstream ofs(mock_dev / name);
            ofs << "";
        }

        const auto mac_ports = discover_serial_ports(mock_dev.string(), HostPlatform::MacOS);
        STARTRACK_EXPECT_EQ(mac_ports.size(), static_cast<std::size_t>(2));
        STARTRACK_EXPECT_EQ(mac_ports[0].label, std::string("macos-usb-cdc"));

        const auto linux_ports = discover_serial_ports(mock_dev.string(), HostPlatform::Linux);
        STARTRACK_EXPECT_EQ(linux_ports.size(), static_cast<std::size_t>(3));
        STARTRACK_EXPECT_EQ(linux_ports[0].label, std::string("linux-startrack-udev"));

        std::filesystem::remove_all(mock_dev);
    });

    return runner.run();
}
