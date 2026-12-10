# Star Track (`kilodelta8/StarTrack`)

![Star Track Logo](./assets/logo_final_001.png)

> **Portable, Tripod-Mounted Azimuth/Elevation VHF/UHF Satellite & Celestial Antenna Rotator and Cross-Platform Tracking Suite**  
> **Author:** John Steven Durham (`KD8UFZ`) · **Ecosystem:** [OrdnanceOS](https://github.com/kilodelta8) · **License:** MIT

![Star Track Architecture & Build Overview](./assets/StarTrackBuildInfo.jpeg)

---

## Overview

**Star Track** is an open-source hardware + software monorepo designed for off-grid amateur radio satellite operations, ISS contacts, lunar (EME) tracking, and celestial radio-source pointing. Engineered as a modular component of **OrdnanceOS**, it builds and runs natively on **Ubuntu Linux (`x86_64` / `ARM64` Raspberry Pi)** and **macOS (Apple Silicon & Intel)**.

### Core Capabilities
- **Portable Tripod Az/El Rig:** Heavy-duty 3/8"-16 (with 1/4"-20 adapter) tripod-mounted dual-axis yoke driven by geared **NEMA 17 / NEMA 23** stepper motors, counterweight boom balancing, and slip-ring / coax rotary-joint routing.
- **Auto-North & Auto-Leveling Hub:** Embedded **ESP32-S3** or **RP2040** controller fusing a 9-DoF IMU/magnetometer (**BNO055** or **ICM-20948 + QMC5883L**) with **GPS/GNSS (NMEA)** to automatically measure tripod pitch, roll, magnetic-declination-corrected True North heading, Maidenhead grid square, and UTC time—applying a 3D rotation matrix offset to Az/El commands with zero manual compass alignment.
- **C++20 Core Engine (`startrack_core`):**
  - WGS84 geodetic $\leftrightarrow$ ECEF $\leftrightarrow$ ENU topocentric look angles (`Az`, `El`, `Range`, `RangeRate`) and ECI/GMST rotation.
  - Real-time VHF (`145 MHz`) / UHF (`435 MHz`) Doppler shift solver supporting FM voice, CW beacons, APRS/packet, and inverting/non-inverting linear transponders.
  - Smart azimuth cable-wrap prevention ($0^\circ/360^\circ$ crossover) and $180^\circ$ elevation zenith-flip solver.
  - Native protocol parsers & formatters for **Hamlib `rotctld`**, **EasyComm II**, **Yaesu GS-232B**, and the CRC-16-protected **StarTrack Wire Protocol**.
  - Cross-platform automatic USB serial port discovery (`/dev/ttyACM*`, `/dev/ttyUSB*`, `/dev/cu.usbmodem*`, `/dev/cu.usbserial*`).
- **Upstream Interoperability:** Drop-in compatibility with **Gpredict**, **SatDump**, **Hamlib (`rotctld`/`rigctld`)**, **PREDICT**, **Flyby**, and **Look4Sat**.

---

## Repository Layout

```text
StarTrack/
├── CMakeLists.txt              # Cross-platform C++20 build (Linux & macOS)
├── README.md                   # Architecture overview, quickstart, wiring, and status
├── LICENSE                     # MIT License
├── docs/
│   ├── ARCHITECTURE.md         # Math, coordinate transforms, IMU matrix, wire protocol
│   ├── WIRING_AND_BOM.md       # NEMA steppers, TMC2209/TB6600, BNO055, GPS pinouts & BOM
│   └── UPSTREAM_OSS.md         # Roadmap for Hamlib / SatDump / Gpredict contributions
├── firmware/
│   └── platformio.ini          # ESP32-S3 & RP2040 PlatformIO build targets
├── software/
│   ├── core/                   # C++20 coordinates, Doppler, IMU matrix, protocols, serial
│   └── tests/                  # CTest unit test suite (offline, zero external dependencies)
├── hardware/
│   ├── openscad/               # Parametric 3D-printable NEMA 17/23 Az/El tripod fixture
│   └── plates/                 # 1:1 mm 2D SVG drill/cut templates for aluminum brackets
└── scripts/
    ├── install_linux.sh        # OrdnanceOS / Ubuntu dependency & udev/dialout setup
    └── install_macos.sh        # Homebrew / Xcode CLI dependency setup
```

> **Note on Legacy Prototypes:** Earlier proof-of-concept Arduino/ESP32 sketches (`StarTrack/`), Flask/Skyfield web prototypes (`WebApp/`), and initial draft notes (`BUILDPLANS.md`, `PI_SETUP.md`) remain preserved in the repository during transition to the modular C++20 + PlatformIO architecture.

---

## Quick Start (Build & Test)

### 1. Install Dependencies

**Ubuntu Linux / OrdnanceOS:**
```bash
chmod +x scripts/install_linux.sh
./scripts/install_linux.sh
```

**macOS (Apple Silicon & Intel):**
```bash
chmod +x scripts/install_macos.sh
./scripts/install_macos.sh
```

### 2. Configure, Build, and Run Unit Tests (C++20 / CMake)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

---

## Hardware Fabrication Quick Start

- **3D-Printable Mount (`hardware/openscad/startrack_az_el_mount.scad`):** Open in [OpenSCAD](https://openscad.org/) and set `motor_size = "NEMA17"` or `"NEMA23"` and `render_mode = "assembled"` (preview) or `"print_plate"` (printable parts).
- **Aluminum Plate Templates (`hardware/plates/`):** Print `tripod_base_plate.svg` and `yoke_side_plate.svg` at 100% scale (1:1 mm) onto adhesive paper, affix to 6 mm 6061-T6 aluminum flat bar, center-punch, drill, and cut—no CNC machining required.
- **Wiring & BOM:** See [`docs/WIRING_AND_BOM.md`](docs/WIRING_AND_BOM.md) for complete electrical schematics, driver current-limiting formulas, and pin assignments.

---

## Documentation Index

| Document | Description |
| :--- | :--- |
| [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) | Mathematical formulation (WGS84, ENU, GMST, Doppler, 3D IMU matrix) and MCU serial wire protocol |
| [`docs/WIRING_AND_BOM.md`](docs/WIRING_AND_BOM.md) | Hardware Bill of Materials, NEMA 17/23 sizing, TMC2209/TB6600 setup, ESP32-S3 & RP2040 pinouts |
| [`docs/UPSTREAM_OSS.md`](docs/UPSTREAM_OSS.md) | Upstream integration & PR roadmap for Hamlib, SatDump, and Gpredict |

---

## Development Roadmap & Status

| Phase | Milestone | Status |
| :--- | :--- | :--- |
| **Phase 1** | Repository scaffold, math/protocol spec, C++20 core library, CTest suite, parametric OpenSCAD mount & plate templates | **Complete** |
| **Phase 2** | `startrackd` daemon (`rotctld` TCP server, `rigctld` Doppler client, SGP4/OMM propagator & offline cache) + CLI pass predictor | Planned |
| **Phase 3** | ESP32-S3 / RP2040 PlatformIO firmware (S-curve stepper engine, TMC2209 UART, BNO055/GPS sensor fusion) | Planned |
| **Phase 4** | Field validation with VHF/UHF Yagi + upstream PRs to Hamlib, SatDump, and Gpredict | Planned |
