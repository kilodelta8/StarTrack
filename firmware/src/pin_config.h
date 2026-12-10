/**
 * @file pin_config.h
 * @author John Steven Durham (KD8UFZ)
 * @date 2026-12-09
 * @brief ESP32-S3 Rev 1.0 hardware GPIO pin map and stepper kinematics configuration.
 * @details Defines the exact ESP32-S3-DevKitC-1 pin assignments matching docs/WIRING_AND_BOM.md
 *          for dual BTT TMC2209 stepper drivers, Adafruit BNO055 9-DoF IMU (I2C), Adafruit
 *          Ultimate GPS PA1616D (UART2), and PiBot Mechanical Endstop V5 homing switches,
 *          along with planetary gearbox and microstepping resolution constants.
 */

#ifndef STARTRACK_FIRMWARE_PIN_CONFIG_H
#define STARTRACK_FIRMWARE_PIN_CONFIG_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * ESP32-S3-DevKitC-1 REV 1.0 GPIO ASSIGNMENTS
 * ============================================================================ */

/** @brief Azimuth BTT TMC2209 STEP pulse output GPIO. */
#define STARTRACK_PIN_STEP_AZ   4
/** @brief Azimuth BTT TMC2209 DIR direction output GPIO. */
#define STARTRACK_PIN_DIR_AZ    5
/** @brief Azimuth BTT TMC2209 ENABLE output GPIO (active LOW). */
#define STARTRACK_PIN_EN_AZ     6

/** @brief Elevation BTT TMC2209 STEP pulse output GPIO. */
#define STARTRACK_PIN_STEP_EL   7
/** @brief Elevation BTT TMC2209 DIR direction output GPIO. */
#define STARTRACK_PIN_DIR_EL    8
/** @brief Elevation BTT TMC2209 ENABLE output GPIO (active LOW). */
#define STARTRACK_PIN_EN_EL     9

/** @brief Adafruit BNO055 9-DoF IMU I2C SDA GPIO (3.3 V logic). */
#define STARTRACK_PIN_I2C_SDA   10
/** @brief Adafruit BNO055 9-DoF IMU I2C SCL GPIO (3.3 V logic). */
#define STARTRACK_PIN_I2C_SCL   11

/** @brief Adafruit Ultimate GPS PA1616D UART2 RX GPIO (connects to GPS TX). */
#define STARTRACK_PIN_GPS_RX    12
/** @brief Adafruit Ultimate GPS PA1616D UART2 TX GPIO (connects to GPS RX). */
#define STARTRACK_PIN_GPS_TX    13

/** @brief Azimuth PiBot Mechanical Endstop V5 input GPIO (INPUT_PULLUP, active LOW). */
#define STARTRACK_PIN_LIMIT_AZ  14
/** @brief Elevation PiBot Mechanical Endstop V5 input GPIO (INPUT_PULLUP, active LOW). */
#define STARTRACK_PIN_LIMIT_EL  15

/** @brief Optional single-wire UART TX/RX for TMC2209 dynamic IRUN/IHOLD control. */
#define STARTRACK_PIN_TMC_TX    17
#define STARTRACK_PIN_TMC_RX    18

/* Short-name convenience aliases matching schematic silkscreen labels */
#define STEP_AZ   STARTRACK_PIN_STEP_AZ
#define DIR_AZ    STARTRACK_PIN_DIR_AZ
#define EN_AZ     STARTRACK_PIN_EN_AZ
#define STEP_EL   STARTRACK_PIN_STEP_EL
#define DIR_EL    STARTRACK_PIN_DIR_EL
#define EN_EL     STARTRACK_PIN_EN_EL
#define I2C_SDA   STARTRACK_PIN_I2C_SDA
#define I2C_SCL   STARTRACK_PIN_I2C_SCL
#define GPS_RX    STARTRACK_PIN_GPS_RX
#define GPS_TX    STARTRACK_PIN_GPS_TX
#define LIMIT_AZ  STARTRACK_PIN_LIMIT_AZ
#define LIMIT_EL  STARTRACK_PIN_LIMIT_EL

/* ============================================================================
 * BUS & PERIPHERAL PARAMETERS
 * ============================================================================ */

/** @brief Adafruit BNO055 default 7-bit I2C address (ADR pin LOW). */
#define STARTRACK_BNO055_I2C_ADDR  0x28U
/** @brief I2C fast-mode clock frequency in Hz. */
#define STARTRACK_I2C_CLOCK_HZ     400000UL
/** @brief Adafruit Ultimate GPS PA1616D default NMEA baud rate. */
#define STARTRACK_GPS_BAUD_RATE    9600UL
/** @brief USB-CDC host serial baud rate for $ST CRC-16 protocol. */
#define STARTRACK_HOST_BAUD_RATE   115200UL

/* ============================================================================
 * ACTUATOR GEARBOX & MICROSTEPPING KINEMATICS
 * Default: StepperOnline 17HS24-2104S-MG50 (50:1 planetary, 1.8 deg / 200 full steps)
 * Define STARTRACK_GEARBOX_MG100 in build_flags for 17HS15-1584S-MG100 (100:1).
 * ============================================================================ */

/** @brief Native stepper full steps per motor shaft revolution (1.8 deg/step). */
static const uint16_t MOTOR_FULL_STEPS_PER_REV = 200U;

/** @brief BTT TMC2209 microstepping divisor (16x StealthChop2). */
static const uint16_t MICROSTEPS = 16U;

#if defined(STARTRACK_GEARBOX_MG100)
/** @brief Azimuth planetary gearbox reduction ratio (MG100 = 100:1). */
static const float GEAR_RATIO_AZ = 100.0f;
/** @brief Elevation planetary gearbox reduction ratio (MG100 = 100:1). */
static const float GEAR_RATIO_EL = 100.0f;
#else
/** @brief Azimuth planetary gearbox reduction ratio (MG50 = 50:1). */
static const float GEAR_RATIO_AZ = 50.0f;
/** @brief Elevation planetary gearbox reduction ratio (MG50 = 50:1). */
static const float GEAR_RATIO_EL = 50.0f;
#endif

/** @brief Total microsteps per full 360-degree output revolution (Azimuth). */
static inline float startrack_steps_per_rev_az(void) {
    return (float)MOTOR_FULL_STEPS_PER_REV * (float)MICROSTEPS * GEAR_RATIO_AZ;
}

/** @brief Total microsteps per full 360-degree output revolution (Elevation). */
static inline float startrack_steps_per_rev_el(void) {
    return (float)MOTOR_FULL_STEPS_PER_REV * (float)MICROSTEPS * GEAR_RATIO_EL;
}

/** @brief Microsteps per degree of Azimuth rotation (444.444 @ 50:1, 888.889 @ 100:1). */
static inline float startrack_steps_per_deg_az(void) {
    return startrack_steps_per_rev_az() / 360.0f;
}

/** @brief Microsteps per degree of Elevation rotation (444.444 @ 50:1, 888.889 @ 100:1). */
static inline float startrack_steps_per_deg_el(void) {
    return startrack_steps_per_rev_el() / 360.0f;
}

/* ============================================================================
 * MECHANICAL SOFT LIMITS & HOMING POLARITY
 * ============================================================================ */

/** @brief Mechanical soft azimuth limits in degrees (90-deg overlap prevents N crossover whips). */
static const float AZ_MIN_DEG = 0.0f;
static const float AZ_MAX_DEG = 450.0f;

/** @brief Mechanical soft elevation limits in degrees (0-90 standard; 0-180 with zenith flip). */
static const float EL_MIN_DEG = 0.0f;
static const float EL_MAX_DEG = 90.0f;

/** @brief PiBot Endstop V5 active logic state (0 = LOW when triggered). */
static const uint8_t LIMIT_ACTIVE_STATE = 0U;

#ifdef __cplusplus
}
#endif

#endif /* STARTRACK_FIRMWARE_PIN_CONFIG_H */
