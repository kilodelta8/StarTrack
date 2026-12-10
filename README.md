# Star Track (`kilodelta8/StarTrack`)

[![CI](https://github.com/kilodelta8/StarTrack/actions/workflows/ci.yml/badge.svg)](https://github.com/kilodelta8/StarTrack/actions/workflows/ci.yml)
[![Release](https://github.com/kilodelta8/StarTrack/actions/workflows/release.yml/badge.svg)](https://github.com/kilodelta8/StarTrack/actions/workflows/release.yml)
[![GitHub Pages](https://github.com/kilodelta8/StarTrack/actions/workflows/pages.yml/badge.svg)](https://kilodelta8.github.io/StarTrack/)

**Project Site:** [https://kilodelta8.github.io/StarTrack/](https://kilodelta8.github.io/StarTrack/) · **API Reference:** [https://kilodelta8.github.io/StarTrack/api/](https://kilodelta8.github.io/StarTrack/api/) · **Ecosystem:** [OrdnanceOS](https://kilodelta8.github.io/OrdnanceOS/)

![Star Track Logo](./assets/logo_final_001.png)

> **Portable, Tripod-Mounted Azimuth/Elevation VHF/UHF Satellite & Celestial Antenna Rotator and Tracking Suite**  
> **Author:** John Durham · **Platforms:** Ubuntu Linux (OrdnanceOS) & macOS Universal2 · **License:** MIT

---

## Overview

**Star Track** is an open-source hardware and software monorepo built for off-grid amateur satellite, ISS, lunar (EME), and celestial radio tracking. It integrates into the **OrdnanceOS** emergency communications stack on **Ubuntu Linux (`x86_64` & `ARM64` Raspberry Pi)** and runs natively on **macOS Universal2 (`arm64` + `x86_64`)**.

Set a dual-band VHF/UHF Yagi (144 MHz / 435 MHz) onto a standard 3/8"-16 camera tripod in the field without a compass or bubble level. The **ESP32-S3** controller reads an Adafruit **BNO055** 9-DoF IMU and **PA1616D** GPS receiver to measure tripod pitch, roll, magnetic-declination-corrected True North heading, Maidenhead grid square, and UTC time, then rotates all Az/El commands through a 3D $SO(3)$ alignment matrix.

---

## System & Hardware Diagrams

### Architecture & Signal Flow
![Star Track System Architecture & Build Overview](docs/images/StarTrackBuildInfo.jpeg)

### Tripod Head Unit — Mechanical & Wiring Views (Rev 1.0)
| Exploded Mechanical Assembly | Head Unit Wiring Schematic |
| :---: | :---: |
| ![Rev 1.0 Head Unit Exploded Assembly](docs/images/head_unit_exploded.jpg) | ![Rev 1.0 Head Unit Wiring Diagram](docs/images/head_unit_wiring.jpg) |

---

## Quick-Reference Hardware Specs (Head Unit Rev 1.0)

| Parameter | Rev 1.0 Specification |
| :--- | :--- |
| **Actuators** | 2× StepperOnline `17HS24-2104S-MG50` (50:1 planetary, 10 Nm, 8 mm shaft) or `17HS15-1584S-MG100` (100:1) |
| **Torque Margin** | 10 Nm max permissible gearbox torque (~10× static margin for a counterweighted VHF/UHF Yagi) |
| **Angular Resolution** | **0.036°** full-step / **0.00225°** @ 16× microstep (MG50) · **0.018°** full-step / **0.001125°** @ 16× microstep (MG100) |
| **Mechanical Interface** | 2× Pololu `#2266` NEMA 17 L-Brackets, 2× 8 mm rigid flange couplings (32 mm OD / 24 mm BCD), Impact 3/8"-16 tripod base plate, 51105 axial thrust bearing, SparkFun 6-wire capsule slip ring |
| **Controller & Drivers** | `ESP32-S3-DevKitC-1` + 2× BTT `TMC2209` StealthChop2 drivers (`MICROSTEPS = 16`) |
| **Auto-North & Leveling** | Adafruit `BNO055` 9-DoF IMU (I2C GPIO 10/11) + Adafruit Ultimate GPS `PA1616D` (UART2 GPIO 12/13) |
| **Homing Endstops** | 2× PiBot Mechanical Endstop V5 (GPIO 14 Azimuth / GPIO 15 Elevation) |
| **Power & RF Choking** | 12 V LiFePO4 battery (5 A fuse) + LM2596 5 V buck + Fair-Rite Type-31 / Type-43 ferrites on all RF-exposed leads |
| **COTS Test Alternative** | **Sky-Watcher AZ-GTi** WiFi GoTo Alt-Az mount head supported for testing `startrackd` before building the NEMA head |

---

## Software Stack (`software/`)

Written in **C++20 (CMake)** with zero third-party runtime dependencies so it builds and runs offline on OrdnanceOS and links strictly to system libraries on macOS:

- **Coordinate, Alignment & Pass Core (`startrack_core`):**
  - WGS84 geodetic $\leftrightarrow$ ECEF $\leftrightarrow$ local ENU topocentric look angles (`Az`, `El`, `Range`, `RangeRate`), IAU-82 GMST ECI $\to$ ECEF rotation, and 6-character Maidenhead grid encoding.
  - Azimuth cable-wrap overlap ($0^\circ\text{–}450^\circ$) and optional $180^\circ$ elevation zenith-flip solver.
  - 3D IMU pitch/roll/yaw + magnetic declination $SO(3)$ alignment solver (`world_to_mount()` / `mount_to_world()`).
- **VHF/UHF Doppler Solver:**
  - First-order and longitudinal relativistic Doppler shifts from radial velocity $v_r$:
    $$\Delta f = -f_0 \frac{v_r}{c}$$
  - Handles FM voice repeaters (e.g., ISS crossband `145.990 / 437.800 MHz`), CW beacons, APRS/packet, and inverting/non-inverting linear transponders.
- **Daemon (`startrackd`) & Field CLI (`startrack-cli`):**
  - Native **Hamlib `rotctld`** (`:4533`), **EasyComm II**, and **Yaesu GS-232B** protocol parsers/formatters plus **`rigctld`** (`:4532`) CAT tuning compatibility for **Gpredict**, **SatDump**, **PREDICT**, **Flyby**, and **Look4Sat**.
  - CRC-16/CCITT-FALSE USB-CDC wire protocol (`$ST,<SEQ>,<CMD>,<PAYLOAD>*<CRC16>`) with automatic Linux/macOS serial port discovery (`/dev/startrack`, `/dev/ttyACM*`, `/dev/ttyUSB*`, `/dev/cu.usbmodem*`, `/dev/cu.usbserial*`).

---

## Install & Build from Source

Prebuilt Linux `x86_64`, macOS Universal2 (`arm64` + `x86_64`), ESP32-S3 firmware `.bin`, and OpenSCAD `.stl` bundles are published on the [GitHub Releases](https://github.com/kilodelta8/StarTrack/releases) page.

### Ubuntu Linux / OrdnanceOS
```bash
./scripts/install_linux.sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### macOS Universal2 (Apple Silicon `arm64` + Intel `x86_64`, macOS 12.0+)
```bash
./scripts/install_macos.sh
cmake -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET="12.0"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
lipo -info build/software/daemon/startrackd build/software/cli/startrack-cli
```

### Generate Local Doxygen API Docs
```bash
doxygen Doxyfile
# Open docs/doxygen/html/index.html (live hosted mirror at https://kilodelta8.github.io/StarTrack/api/)
```

---

## Documentation & Hardware Links

| Resource | Path |
| :--- | :--- |
| **Live Project Site & Doxygen API** | [kilodelta8.github.io/StarTrack](https://kilodelta8.github.io/StarTrack/) · [API Reference](https://kilodelta8.github.io/StarTrack/api/) |
| **System Architecture, Math & Wire Protocol** | [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) |
| **Rev 1.0 BOM, ESP32-S3 Pinouts & AZ-GTi Guide** | [`docs/WIRING_AND_BOM.md`](docs/WIRING_AND_BOM.md) |
| **Upstream OSS Roadmap (Hamlib / SatDump / Gpredict)** | [`docs/UPSTREAM_OSS.md`](docs/UPSTREAM_OSS.md) |
| **Parametric OpenSCAD Head Unit CAD (Rev 1.0)** | [`hardware/openscad/startrack_az_el_mount.scad`](hardware/openscad/startrack_az_el_mount.scad) |
| **1:1 mm Aluminum Plate Drill Templates** | [`hardware/plates/tripod_base_plate.svg`](hardware/plates/tripod_base_plate.svg) · [`hardware/plates/yoke_side_plate.svg`](hardware/plates/yoke_side_plate.svg) |
| **ESP32-S3 Firmware Pin & Gearbox Definitions** | [`firmware/src/pin_config.h`](firmware/src/pin_config.h) |
| **PlatformIO Firmware Configuration** | [`firmware/platformio.ini`](firmware/platformio.ini) |
| **Doxygen API Configuration** | [`Doxyfile`](Doxyfile) |
