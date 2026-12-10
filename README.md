# Star Track (`kilodelta8/StarTrack`)

[![CI](https://github.com/kilodelta8/StarTrack/actions/workflows/ci.yml/badge.svg)](https://github.com/kilodelta8/StarTrack/actions/workflows/ci.yml)
[![Release](https://github.com/kilodelta8/StarTrack/actions/workflows/release.yml/badge.svg)](https://github.com/kilodelta8/StarTrack/actions/workflows/release.yml)
[![GitHub Pages](https://github.com/kilodelta8/StarTrack/actions/workflows/pages.yml/badge.svg)](https://kilodelta8.github.io/StarTrack/)

**Project Website:** [https://kilodelta8.github.io/StarTrack/](https://kilodelta8.github.io/StarTrack/) · **Ecosystem:** [OrdnanceOS](https://kilodelta8.github.io/OrdnanceOS/)

![Star Track Logo](./assets/logo_final_001.png)

> **Portable, Tripod-Mounted Azimuth/Elevation VHF/UHF Satellite & Celestial Antenna Rotator and Cross-Platform Tracking Suite**  
> **Author:** John Durham · **Ecosystem:** OrdnanceOS (Ubuntu Linux & macOS) · **License:** MIT

---

## Mission & Project Overview

**Star Track** is an open-source hardware + software monorepo engineered as a modular component of the **OrdnanceOS** off-grid emergency communications suite, with first-class native support for **Ubuntu Linux (`x86_64` & `ARM64` Raspberry Pi)** and **macOS (Apple Silicon & Intel)**.

Deploy a dual-band VHF/UHF Yagi (144 MHz / 435 MHz) on a standard 3/8"-16 camera tripod anywhere in the field—no manual compass alignment or bubble leveling required. The embedded **ESP32-S3** controller fuses a 9-DoF **BNO055** IMU/magnetometer and **PA1616D** GPS receiver to compute tripod roll, pitch, magnetic-declination-corrected True North heading, Maidenhead grid square, and UTC time automatically, applying a 3D $SO(3)$ rotation matrix directly to horizon-to-horizon orbital and celestial pointing commands.

---

## System & Hardware Diagrams

### Architecture & Signal Flow
![Star Track System Architecture & Build Overview](docs/images/StarTrackBuildInfo.jpeg)

### Tripod Head Unit — Mechanical & Wiring Views (Rev 1.0)
| Exploded Mechanical Assembly | Head Unit Wiring Schematic |
| :---: | :---: |
| ![Rev 1.0 Head Unit Exploded Assembly](docs/images/head_unit_exploded.jpg) | ![Rev 1.0 Head Unit Wiring Diagram](docs/images/head_unit_wiring.jpg) |

---

## Quick-Reference Hardware Specifications (Head Unit Rev 1.0)

| Parameter | Rev 1.0 Specification |
| :--- | :--- |
| **Actuators** | 2× StepperOnline `17HS24-2104S-MG50` (50:1 planetary, 10 Nm, 8 mm shaft) or `17HS15-1584S-MG100` (100:1) |
| **Torque Margin** | 10 Nm max permissible gearbox torque (~10× static margin for counterweighted dual-band VHF/UHF Yagi) |
| **Angular Resolution** | **0.036°** full-step / **0.00225°** @ 16× microstep (MG50) · **0.018°** full-step / **0.001125°** @ 16× microstep (MG100) |
| **Mechanical Interface** | 2× Pololu `#2266` NEMA 17 L-Brackets, 2× 8 mm rigid flange couplings (32 mm OD / 24 mm BCD), Impact 3/8"-16 tripod base plate, 51105 axial thrust bearing, SparkFun 6-wire capsule slip ring |
| **Controller & Drivers** | `ESP32-S3-DevKitC-1` + 2× BTT `TMC2209` silent StealthChop2 drivers (`MICROSTEPS = 16`) |
| **Auto-North & Auto-Leveling** | Adafruit `BNO055` 9-DoF IMU (I2C GPIO 10/11) + Adafruit Ultimate GPS `PA1616D` (UART2 GPIO 12/13) |
| **Homing Endstops** | 2× PiBot Mechanical Endstop V5 (GPIO 14 Azimuth / GPIO 15 Elevation) |
| **Power & RF Hardening** | 12 V LiFePO4 battery + LM2596 5 V logic buck + Fair-Rite Type-31 / Type-43 ferrite chokes on all RF-exposed harnesses |
| **Turnkey COTS Alternative** | **Sky-Watcher AZ-GTi** WiFi GoTo Alt-Az mount head supported for immediate software-first testing of `startrackd` |

---

## Software Stack Overview (`software/`)

Built in clean, warning-free **C++20 (CMake)** with zero third-party runtime dependencies for offline OrdnanceOS deployment:

- **Orbital, Celestial & Coordinate Core (`startrack_core`):**
  - WGS84 geodetic $\leftrightarrow$ ECEF $\leftrightarrow$ local ENU topocentric look angles (`Az`, `El`, `Range`, `RangeRate`), IAU-82 GMST ECI $\to$ ECEF rotation, and 6-character Maidenhead grid square encoding.
  - SGP4 / SDP4 orbital & astronomical ephemeris tracking architecture with offline TLE/OMM caching for field deployments.
  - Smart azimuth cable-wrap overlap ($0^\circ\text{–}450^\circ$) and optional $180^\circ$ elevation zenith-flip solver.
  - 3D IMU pitch/roll/yaw + magnetic declination $SO(3)$ alignment solver (`world_to_mount()` / `mount_to_world()`).
- **Real-Time VHF/UHF Doppler Engine:**
  - Computes first-order and longitudinal relativistic Doppler shifts from radial velocity $v_r$:
    $$\Delta f = -f_0 \frac{v_r}{c}$$
  - Supports FM voice repeaters (e.g., ISS crossband `145.990 / 437.800 MHz`), CW beacons, APRS/packet, and inverting/non-inverting linear transponders across VHF (`145 MHz`) and UHF (`435 MHz`).
- **Daemon & Amateur Radio Ecosystem Integration (`startrackd`):**
  - Native **Hamlib `rotctld`** (`:4533`), **EasyComm II**, and **Yaesu GS-232B** protocol parsers/formatters plus **`rigctld`** (`:4532`) CAT Doppler tuning loop.
  - Drop-in compatibility with **Gpredict**, **SatDump**, **PREDICT**, **Flyby**, and **Look4Sat**.
  - CRC-16/CCITT-FALSE framed USB-CDC wire protocol (`$ST,<SEQ>,<CMD>,<PAYLOAD>*<CRC16>`) with cross-platform automatic port discovery (`/dev/startrack`, `/dev/ttyACM*`, `/dev/ttyUSB*`, `/dev/cu.usbmodem*`, `/dev/cu.usbserial*`).

---

## Build & Test (Ubuntu Linux / OrdnanceOS & macOS)

### 1. Install Platform Dependencies
- **Ubuntu Linux / OrdnanceOS:**
  ```bash
  ./scripts/install_linux.sh
  ```
- **macOS (Apple Silicon & Intel):**
  ```bash
  ./scripts/install_macos.sh
  ```

### 2. Configure, Build & Run Unit Tests
```bash
cmake -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

---

## Key Documentation & Hardware Links

| Resource | Path |
| :--- | :--- |
| **System Architecture, Math & Wire Protocol** | [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) |
| **Rev 1.0 BOM, ESP32-S3 Pinouts & COTS AZ-GTi Guide** | [`docs/WIRING_AND_BOM.md`](docs/WIRING_AND_BOM.md) |
| **Upstream OSS Contribution Roadmap (Hamlib / SatDump / Gpredict)** | [`docs/UPSTREAM_OSS.md`](docs/UPSTREAM_OSS.md) |
| **Parametric OpenSCAD Head Unit CAD (Rev 1.0)** | [`hardware/openscad/startrack_az_el_mount.scad`](hardware/openscad/startrack_az_el_mount.scad) |
| **1:1 mm Aluminum Plate Drill Templates** | [`hardware/plates/tripod_base_plate.svg`](hardware/plates/tripod_base_plate.svg) · [`hardware/plates/yoke_side_plate.svg`](hardware/plates/yoke_side_plate.svg) |
| **ESP32-S3 Firmware Pin & Gearbox Definitions** | [`firmware/src/pin_config.h`](firmware/src/pin_config.h) |
| **PlatformIO Multi-Target Firmware Config** | [`firmware/platformio.ini`](firmware/platformio.ini) |
