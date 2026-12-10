/**
 * @file main.cpp
 * @author John Durham
 * @date 2026-12-09
 * @brief Star Track Rev 1.0 embedded motion & sensor controller firmware (ESP32-S3 / RP2040).
 * @details Drives dual geared NEMA 17 steppers (MG50/MG100 via BTT TMC2209 or TB6600) with
 *          non-blocking step pulse generation, active-LOW PiBot V5 homing endstops, Adafruit
 *          BNO055 9-DoF IMU fusion over I2C, Adafruit Ultimate GPS PA1616D NMEA decoding over
 *          UART2, and the CRC-16/CCITT-FALSE $ST USB-CDC wire protocol for startrackd.
 */

#include <Arduino.h>
#include <ArduinoJson.h>
#include <Adafruit_BNO055.h>
#include <Adafruit_Sensor.h>
#include <TinyGPSPlus.h>
#include <Wire.h>

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pin_config.h"

namespace {

constexpr uint32_t kMinStepIntervalUs = 250UL;     // 4000 steps/sec ceiling (~9 deg/s @ 50:1)
constexpr uint32_t kDefaultStepIntervalUs = 600UL; // Smooth field tracking slew rate
constexpr size_t kRxBufSize = 256U;

struct StepperAxis {
    uint8_t step_pin;
    uint8_t dir_pin;
    uint8_t en_pin;
    uint8_t limit_pin;
    float min_deg;
    float max_deg;
    float steps_per_deg;
    int32_t current_steps;
    int32_t target_steps;
    uint32_t step_interval_us;
    uint32_t last_step_us;
    bool homing;
    bool homed;
};

StepperAxis g_az{
    STEP_AZ, DIR_AZ, EN_AZ, LIMIT_AZ,
    AZ_MIN_DEG, AZ_MAX_DEG, 0.0f,
    0, 0, kDefaultStepIntervalUs, 0UL, false, false
};

StepperAxis g_el{
    STEP_EL, DIR_EL, EN_EL, LIMIT_EL,
    EL_MIN_DEG, EL_MAX_DEG, 0.0f,
    0, 0, kDefaultStepIntervalUs, 0UL, false, false
};

Adafruit_BNO055 g_bno(55, STARTRACK_BNO055_I2C_ADDR, &Wire);
bool g_bno_ready = false;

TinyGPSPlus g_gps;
#if defined(STARTRACK_MCU_ESP32S3)
HardwareSerial g_gps_serial(2);
#endif

char g_rx_buf[kRxBufSize];
size_t g_rx_len = 0U;

uint16_t crc16_ccitt_false(const char* data, size_t len) {
    uint16_t crc = 0xFFFFU;
    for (size_t i = 0; i < len; ++i) {
        crc ^= static_cast<uint16_t>(static_cast<uint8_t>(data[i])) << 8U;
        for (int b = 0; b < 8; ++b) {
            if ((crc & 0x8000U) != 0U) {
                crc = static_cast<uint16_t>((static_cast<uint32_t>(crc) << 1U) ^ 0x1021U);
            } else {
                crc = static_cast<uint16_t>(static_cast<uint32_t>(crc) << 1U);
            }
        }
    }
    return crc;
}

void send_frame(uint32_t seq, const char* cmd, const char* payload) {
    char body[240];
    const int n = snprintf(body, sizeof(body), "ST,%lu,%s,%s",
                           static_cast<unsigned long>(seq), cmd, payload);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(body)) {
        return;
    }
    const uint16_t crc = crc16_ccitt_false(body, static_cast<size_t>(n));
    char crc_hex[8];
    snprintf(crc_hex, sizeof(crc_hex), "%04X", static_cast<unsigned int>(crc));
    Serial.print('$');
    Serial.print(body);
    Serial.print('*');
    Serial.print(crc_hex);
    Serial.print("\r\n");
}

void init_axis(StepperAxis& axis, float steps_per_deg) {
    axis.steps_per_deg = steps_per_deg;
    pinMode(axis.step_pin, OUTPUT);
    pinMode(axis.dir_pin, OUTPUT);
    pinMode(axis.en_pin, OUTPUT);
    pinMode(axis.limit_pin, INPUT_PULLUP);
    digitalWrite(axis.step_pin, LOW);
    digitalWrite(axis.dir_pin, LOW);
    digitalWrite(axis.en_pin, LOW);  // Enable driver (active LOW)
}

void service_axis(StepperAxis& axis, uint32_t now_us) {
    if (axis.homing) {
        if (digitalRead(axis.limit_pin) == LIMIT_ACTIVE_STATE) {
            axis.homing = false;
            axis.homed = true;
            axis.current_steps = 0;
            axis.target_steps = 0;
            return;
        }
        if ((now_us - axis.last_step_us) >= kDefaultStepIntervalUs) {
            axis.last_step_us = now_us;
            digitalWrite(axis.dir_pin, LOW);
            digitalWrite(axis.step_pin, HIGH);
            delayMicroseconds(3);
            digitalWrite(axis.step_pin, LOW);
        }
        return;
    }

    if (axis.current_steps == axis.target_steps) {
        return;
    }
    if ((now_us - axis.last_step_us) < axis.step_interval_us) {
        return;
    }
    axis.last_step_us = now_us;

    const bool forward = (axis.target_steps > axis.current_steps);
    if (!forward && digitalRead(axis.limit_pin) == LIMIT_ACTIVE_STATE) {
        axis.current_steps = 0;
        axis.target_steps = 0;
        return;
    }

    digitalWrite(axis.dir_pin, forward ? HIGH : LOW);
    digitalWrite(axis.step_pin, HIGH);
    delayMicroseconds(3);
    digitalWrite(axis.step_pin, LOW);
    axis.current_steps += forward ? 1 : -1;
}

void send_telemetry(uint32_t seq) {
    JsonDocument doc;
    doc["az"] = static_cast<float>(g_az.current_steps) / g_az.steps_per_deg;
    doc["el"] = static_cast<float>(g_el.current_steps) / g_el.steps_per_deg;

    if (g_bno_ready) {
        const imu::Vector<3> euler = g_bno.getVector(Adafruit_BNO055::VECTOR_EULER);
        doc["yaw"] = euler.x();
        doc["roll"] = euler.y();
        doc["pitch"] = euler.z();
    } else {
        doc["yaw"] = 0.0;
        doc["roll"] = 0.0;
        doc["pitch"] = 0.0;
    }

    const bool gps_fix = g_gps.location.isValid();
    doc["fix"] = gps_fix ? 1 : 0;
    doc["lat"] = gps_fix ? g_gps.location.lat() : 0.0;
    doc["lon"] = gps_fix ? g_gps.location.lng() : 0.0;
    doc["alt"] = g_gps.altitude.isValid() ? g_gps.altitude.meters() : 0.0;
    doc["homed"] = (g_az.homed && g_el.homed) ? 1 : 0;

    char payload[200];
    serializeJson(doc, payload, sizeof(payload));
    send_frame(seq, "TEL", payload);
}

void handle_command(uint32_t seq, const char* cmd, const char* payload) {
    if (strcmp(cmd, "PING") == 0) {
        send_frame(seq, "ACK", "{\"ok\":true,\"cmd\":\"PING\"}");
        return;
    }

    if (strcmp(cmd, "STAT") == 0) {
        send_telemetry(seq);
        return;
    }

    if (strcmp(cmd, "STOP") == 0) {
        g_az.homing = false;
        g_el.homing = false;
        g_az.target_steps = g_az.current_steps;
        g_el.target_steps = g_el.current_steps;
        send_frame(seq, "ACK", "{\"ok\":true,\"cmd\":\"STOP\"}");
        return;
    }

    if (strcmp(cmd, "HOME") == 0) {
        g_az.homing = true;
        g_el.homing = true;
        send_frame(seq, "ACK", "{\"ok\":true,\"cmd\":\"HOME\"}");
        return;
    }

    if (strcmp(cmd, "PARK") == 0) {
        g_az.homing = false;
        g_el.homing = false;
        g_az.target_steps = 0;
        g_el.target_steps = 0;
        send_frame(seq, "ACK", "{\"ok\":true,\"cmd\":\"PARK\"}");
        return;
    }

    if (strcmp(cmd, "MOVE") == 0) {
        JsonDocument doc;
        const DeserializationError err = deserializeJson(doc, payload);
        if (err) {
            send_frame(seq, "ERR", "{\"code\":2,\"msg\":\"BAD_JSON\"}");
            return;
        }
        const float az_deg = doc["az"] | 0.0f;
        const float el_deg = doc["el"] | 0.0f;
        if (az_deg < g_az.min_deg || az_deg > g_az.max_deg ||
            el_deg < g_el.min_deg || el_deg > g_el.max_deg) {
            send_frame(seq, "ERR", "{\"code\":4,\"msg\":\"LIMIT\"}");
            return;
        }
        g_az.homing = false;
        g_el.homing = false;
        g_az.target_steps = static_cast<int32_t>(lroundf(az_deg * g_az.steps_per_deg));
        g_el.target_steps = static_cast<int32_t>(lroundf(el_deg * g_el.steps_per_deg));
        const float vel_deg_s = doc["vel"] | 0.0f;
        if (vel_deg_s > 0.1f) {
            const uint32_t az_us = static_cast<uint32_t>(1000000.0f / (vel_deg_s * g_az.steps_per_deg));
            const uint32_t el_us = static_cast<uint32_t>(1000000.0f / (vel_deg_s * g_el.steps_per_deg));
            g_az.step_interval_us = (az_us < kMinStepIntervalUs) ? kMinStepIntervalUs : az_us;
            g_el.step_interval_us = (el_us < kMinStepIntervalUs) ? kMinStepIntervalUs : el_us;
        }
        send_frame(seq, "ACK", "{\"ok\":true,\"cmd\":\"MOVE\"}");
        return;
    }

    if (strcmp(cmd, "CAL") == 0) {
        send_telemetry(seq);
        return;
    }

    send_frame(seq, "ERR", "{\"code\":1,\"msg\":\"UNKNOWN_CMD\"}");
}

void process_rx_line(char* line) {
    if (line[0] != '$') {
        return;
    }
    char* star = strrchr(line, '*');
    if (star == nullptr || strlen(star + 1) < 4U) {
        return;
    }

    const size_t body_len = static_cast<size_t>(star - (line + 1));
    const uint16_t expected_crc = crc16_ccitt_false(line + 1, body_len);
    const uint16_t provided_crc = static_cast<uint16_t>(strtoul(star + 1, nullptr, 16));
    if (expected_crc != provided_crc) {
        send_frame(0U, "ERR", "{\"code\":3,\"msg\":\"BAD_CRC\"}");
        return;
    }

    *star = '\0';
    char* body = line + 1;
    if (strncmp(body, "ST,", 3) != 0) {
        return;
    }

    char* seq_str = body + 3;
    char* c2 = strchr(seq_str, ',');
    if (c2 == nullptr) {
        return;
    }
    *c2 = '\0';

    char* cmd_str = c2 + 1;
    char* c3 = strchr(cmd_str, ',');
    if (c3 == nullptr) {
        return;
    }
    *c3 = '\0';

    const uint32_t seq = static_cast<uint32_t>(strtoul(seq_str, nullptr, 10));
    handle_command(seq, cmd_str, c3 + 1);
}

void service_host_serial() {
    while (Serial.available() > 0) {
        const char ch = static_cast<char>(Serial.read());
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            g_rx_buf[g_rx_len] = '\0';
            if (g_rx_len > 0U) {
                process_rx_line(g_rx_buf);
            }
            g_rx_len = 0U;
            continue;
        }
        if (g_rx_len + 1U < kRxBufSize) {
            g_rx_buf[g_rx_len++] = ch;
        } else {
            g_rx_len = 0U;  // Discard overlong frame cleanly
        }
    }
}

void service_gps() {
#if defined(STARTRACK_MCU_ESP32S3)
    while (g_gps_serial.available() > 0) {
        g_gps.encode(static_cast<char>(g_gps_serial.read()));
    }
#else
    while (Serial1.available() > 0) {
        g_gps.encode(static_cast<char>(Serial1.read()));
    }
#endif
}

}  // namespace

void setup() {
    Serial.begin(STARTRACK_HOST_BAUD_RATE);

    init_axis(g_az, startrack_steps_per_deg_az());
    init_axis(g_el, startrack_steps_per_deg_el());

#if defined(STARTRACK_MCU_ESP32S3)
    Wire.begin(I2C_SDA, I2C_SCL);
    Wire.setClock(STARTRACK_I2C_CLOCK_HZ);
    g_gps_serial.begin(STARTRACK_GPS_BAUD_RATE, SERIAL_8N1, GPS_RX, GPS_TX);
#else
    Wire.begin();
    Serial1.begin(STARTRACK_GPS_BAUD_RATE);
#endif

    g_bno_ready = g_bno.begin();
    if (g_bno_ready) {
        g_bno.setExtCrystalUse(true);
    }
}

void loop() {
    service_host_serial();
    service_gps();
    const uint32_t now_us = micros();
    service_axis(g_az, now_us);
    service_axis(g_el, now_us);
}
