# Star Track — Upstream Open-Source Contribution & Integration Roadmap

**Author:** John Steven Durham (`KD8UFZ`)  
**Target Ecosystems:** Hamlib (`Hamlib/Hamlib`), SatDump (`SatDump/SatDump`), Gpredict (`csete/gpredict`), PREDICT / Flyby / Look4Sat.

---

## 1. Zero-Modification Compatibility (Works Today)

Before any upstream Pull Requests are merged, Star Track provides full drop-in interoperability through three standard protocols implemented in `software/core/include/startrack/protocol.hpp`:

| Ecosystem Tool | Transport | Protocol | Default Port / Device |
| :--- | :--- | :--- | :--- |
| **Gpredict** | TCP (`rotctld` / `rigctld`) | Hamlib `rotctld` net protocol | `127.0.0.1:4533` (rotor), `:4532` (rig) |
| **SatDump** | TCP (`rotctld`) or Serial | Hamlib `rotctld` / EasyComm II | `127.0.0.1:4533` or USB-CDC serial |
| **Hamlib (`rotctl`)** | Serial (`-m 202` / `-m 603`) | EasyComm II (`202`) / GS-232B (`603`) | `/dev/ttyACM0` or `/dev/cu.usbmodem*` |
| **Look4Sat / Flyby / PREDICT** | TCP / UDP | Hamlib `rotctld` (`p`, `P`, `S`, `K`) | `127.0.0.1:4533` |

---

## 2. Hamlib Native Backend PR Roadmap (`ROT_MODEL_STARTRACK`)

Adding a first-class native rotator backend to [Hamlib](https://github.com/Hamlib/Hamlib) enables tools to access Star Track's extended telemetry (IMU tilt/heading, GPS fix, homing status, and CRC-16 framed reliability) directly via `rotctl -m <ID>` without falling back to legacy ASCII protocols.

### 2.1 Architectural Files to Add/Modify in Hamlib

1. **`include/hamlib/rotlist.h`:**
   - Allocate a new backend family or model ID (e.g., `ROT_STARTRACK` / `ROT_MODEL_STARTRACK`, coordinating with Hamlib maintainers via GitHub Issue first to reserve the numeric range).
2. **`rotators/startrack/startrack.c` & `rotators/startrack/startrack.h`:**
   - Implement `const struct rot_caps startrack_rot_caps` with:
     - `port_type = RIG_PORT_SERIAL` (`115200 8N1`, `RIG_PARITY_NONE`, `RIG_HANDSHAKE_NONE`)
     - `min_az = 0.0`, `max_az = 450.0` (software configurable), `min_el = 0.0`, `max_el = 180.0`
     - Callbacks: `rot_init`, `rot_open`, `rot_set_position` (`$ST,<seq>,MOVE,...`), `rot_get_position` (`$ST,<seq>,STAT,...`), `rot_stop` (`$ST,<seq>,STOP,...`), `rot_park` (`$ST,<seq>,PARK,...`), `rot_reset` (`$ST,<seq>,HOME,...`), `rot_get_info`.
   - Reuse the deterministic CRC-16/CCITT-FALSE frame validator (`docs/ARCHITECTURE.md` §6).
3. **`rotators/startrack/Android.mk` & `Makefile.am` / `configure.ac`:**
   - Register `startrack` in `ROT_BACKEND_LIST` in `configure.ac` and `src/rot_reg.c`.
4. **License Compatibility:**
   - Star Track's wire protocol specification and core reference code are **MIT-licensed**, allowing clean dual/LGPLv2.1+ contribution into Hamlib with zero license friction.

### 2.2 Pre-PR Compliance Checklist
- [ ] Open upstream issue in `Hamlib/Hamlib` requesting a reserved `ROT_MODEL_STARTRACK` ID.
- [ ] Validate against `tests/rotctl` interactive & automated mock-serial harness (`tests/testrig.c` / `rotctl -m <ID> -vvvvv`).
- [ ] Verify clean builds with `./bootstrap && ./configure && make check` on Ubuntu LTS (`x86_64` & `aarch64`) and macOS.
- [ ] Confirm zero warnings under `-Wall -Wextra` and Valgrind/ASan leak-free execution.

---

## 3. SatDump Integration Roadmap

[SatDump](https://github.com/SatDump/SatDump) supports rotator plugins under `src-core/common/tracking/rotator/`.

### 3.1 Immediate Integration (Zero Patch)
- In SatDump **Tracking -> Rotator**, select **Rotctld** (`127.0.0.1:4533`) and connect directly to `startrackd`.
- Alternatively, select **EasyComm** pointed at the Star Track serial port (`/dev/ttyACM*` or `/dev/cu.usbmodem*`) at `115200` baud.

### 3.2 Native SatDump Plugin PR Plan
- Add `StarTrackRotatorHandler` subclassing `rotator::RotatorHandler` in `plugins/rotator_support/` (or `src-core/common/tracking/rotator/`):
  - Implements `set_pos(float az, float el)`, `get_pos(float *az, float *el)`, `is_connected()`, and `render()` (ImGui panel displaying live IMU roll/pitch/yaw, GPS grid square, and one-click `HOME` / `CAL` buttons).
  - Opens a GitHub Discussion / PR with sample bench logs and cross-platform CMake verification.

---

## 4. Gpredict Integration Guide

1. Start `startrackd` listening on default Hamlib ports (`4533` for rotator, optionally connecting out to `rigctld` on `4532`).
2. In **Gpredict -> Edit -> Preferences -> Interfaces -> Rotators**, add a new rotator:
   - **Name:** `StarTrack`
   - **Host:** `localhost` · **Port:** `4533`
   - **Az Type:** `0° -> 180° -> 360°` (or `0° -> 450°` if overlap enabled)
   - **Min El / Max El:** `0°` / `90°` (or `180°` if flip mode enabled)
3. Open **Antenna Control**, engage `StarTrack`, and enable **Track** during satellite passes.
4. Submit a documentation PR to `csete/gpredict` listing Star Track as a verified open-source `rotctld`-compatible portable Az/El rotator hardware reference.
