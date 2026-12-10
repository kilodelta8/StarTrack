# Star Track — Wiring Reference & Bill of Materials (BOM)

**Author:** John Steven Durham (`KD8UFZ`)  
**Scope:** Mechanical hardware, motor sizing, stepper drivers, sensor hub, power distribution, and MCU pinouts for **ESP32-S3** and **Raspberry Pi Pico (RP2040)**.

---

## 1. Mechanical & Actuator Bill of Materials

| Qty | Component | Specification / Recommended Part | Notes |
| :-: | :--- | :--- | :--- |
| 1 | Heavy-Duty Camera Tripod | 3/8"-16 stud (min. 10 kg load rating) + leveling base | Standard 3/8"-16 interface (1/4"-20 bushing adapter supported) |
| 2 | Stepper Motors + Gearboxes | **Option A (Portable):** NEMA 17 + 19:1 or 27:1 planetary (or 30:1 worm) gearbox<br>**Option B (Heavy Yagi):** NEMA 23 (1.9–2.8 Nm) + 10:1–20:1 planetary or NMRV030 worm gearbox | Worm gears are self-locking against wind/gravity on Elevation |
| 2 | Stepper Drivers | **Option A (Silent):** BigTreeTech TMC2209 v1.3 (UART, 2.0 A RMS max)<br>**Option B (High-Torque):** External TB6600 / DM542T (up to 4.0 A) | Both supported via PlatformIO build targets |
| 1 | Azimuth Thrust / Radial Bearing | 6808-2RS (40×52×7 mm) or 6008-2RS + 51108 axial thrust bearing | Carries entire yoke + Yagi weight (~2.5 kg) |
| 2 | Elevation Pivot Bearings | 608-2RS (8×22×7 mm) or 6000-2RS (10×26×8 mm) | Seated in U-yoke side arms |
| 1 | Coax Rotary Joint / Slip Ring | 6–12 wire hollow-bore slip ring (22 mm bore) + SMA/N-type RF rotary joint (DC–3 GHz) | Prevents coax & motor cable wind-up on $360^\circ$ passes |
| 3 | Limit / Homing Sensors | NJK-5002C Hall-effect sensors (or SS49E / microswitches wired NC) | Azimuth Home ($0^\circ$), Elevation Min ($0^\circ$), Elevation Max ($90^\circ$/$180^\circ$) |
| 1 | Structural Plates & Hardware | 6 mm 6061-T6 aluminum flat bar (for base & yoke plates) + PETG/ASA 3D-printed brackets | Use `hardware/plates/*.svg` 1:1 drill templates (no CNC required) |
| 1 | Counterweight Kit | M12 (or 1/2"-13) threaded rod + 0.5–1.5 kg barbell/steel washers | Balances Yagi boom around elevation pivot |
| 1 | Dual-Band Yagi Antenna | VHF/UHF (144/435 MHz), e.g., Arrow II 146/437-10WBP or Elk 2M/440L5 | Boom clamp fits 20–25.4 mm square/round booms |

---

## 2. Electronics & Sensor Hub BOM

| Qty | Component | Specification | Interface |
| :-: | :--- | :--- | :--- |
| 1 | Microcontroller (Choice) | **ESP32-S3-DevKitC-1** (N16R8) **OR** **Raspberry Pi Pico (RP2040)** | USB-CDC Serial (`115200 8N1`) |
| 1 | 9-DoF IMU + Magnetometer | **Bosch BNO055** (integrated NDOF sensor fusion) **OR** **ICM-20948 + QMC5883L** | I2C (`0x28`/`0x29`, 400 kHz) |
| 1 | GPS / GNSS Receiver | u-blox **NEO-M8N** or **NEO-M9N** with active ceramic patch antenna | UART (`9600`/`38400` NMEA) + 1PPS |
| 1 | Power Supply | 12 V or 24 V DC LiFePO4 battery pack (OrdnanceOS field power) | XT60 / Anderson Powerpole |
| 1 | Buck Converter (5 V) | Pololu / LM2596 5 V 3 A regulated buck converter | Powers MCU, IMU, GPS, logic |
| 1 | Weatherproof Enclosure | IP65 polycarbonate box (150×110×70 mm) + PG9 cable glands | Mounts under Azimuth base |

---

## 3. MCU Pinout Tables

### 3.1 ESP32-S3 (`esp32-s3-devkitc-1`)

| Function | ESP32-S3 GPIO | Connects To | Notes |
| :--- | :---: | :--- | :--- |
| Azimuth `STEP` | `GPIO 4` | Driver 1 `STEP` / `PUL+` | Hardware RMT / Timer pulse output |
| Azimuth `DIR` | `GPIO 5` | Driver 1 `DIR` / `DIR+` | Direction control |
| Azimuth `ENABLE` | `GPIO 6` | Driver 1 `EN` / `ENA+` | Active LOW (TMC2209) |
| Elevation `STEP` | `GPIO 7` | Driver 2 `STEP` / `PUL+` | Hardware RMT / Timer pulse output |
| Elevation `DIR` | `GPIO 15` | Driver 2 `DIR` / `DIR+` | Direction control |
| Elevation `ENABLE` | `GPIO 16` | Driver 2 `EN` / `ENA+` | Active LOW (TMC2209) |
| TMC2209 UART `TX` / `RX` | `GPIO 17` / `GPIO 18` | Shared single-wire UART (`1 kΩ` resistor) | Addr `0x00` (Az), `0x01` (El) |
| IMU I2C `SDA` / `SCL` | `GPIO 8` / `GPIO 9` | BNO055 / ICM-20948 `SDA` / `SCL` | 3.3 V logic, 4.7 kΩ pull-ups |
| GPS UART `RX` / `TX` | `GPIO 10` / `GPIO 11` | GPS `TX` / `RX` | NMEA 0183 @ 9600/38400 bps |
| GPS `1PPS` | `GPIO 12` | GPS `PPS` | Rising-edge UTC discipline |
| Limit Switch: Az Home | `GPIO 13` | Hall / NC Microswitch | Internal pull-up, active LOW |
| Limit Switch: El Min ($0^\circ$) | `GPIO 14` | Hall / NC Microswitch | Internal pull-up, active LOW |
| Limit Switch: El Max ($90^\circ/180^\circ$) | `GPIO 21` | Hall / NC Microswitch | Internal pull-up, active LOW |
| Host Link | Native USB-CDC | Linux `/dev/ttyACM*` / macOS `/dev/cu.usbmodem*` | `$ST` CRC-16 protocol |

### 3.2 Raspberry Pi Pico (`RP2040`)

| Function | RP2040 GPIO | Connects To | Notes |
| :--- | :---: | :--- | :--- |
| Azimuth `STEP` / `DIR` / `EN` | `GP2` / `GP3` / `GP4` | Driver 1 `STEP` / `DIR` / `EN` | PIO/Timer step generation |
| Elevation `STEP` / `DIR` / `EN` | `GP5` / `GP6` / `GP7` | Driver 2 `STEP` / `DIR` / `EN` | PIO/Timer step generation |
| TMC2209 UART1 `TX` / `RX` | `GP8` / `GP9` | Shared single-wire UART (`1 kΩ` resistor) | Addr `0x00` (Az), `0x01` (El) |
| IMU I2C0 `SDA` / `SCL` | `GP12` / `GP13` | BNO055 / ICM-20948 `SDA` / `SCL` | 3.3 V logic |
| GPS UART0 `TX` / `RX` | `GP0` / `GP1` | GPS `RX` / `TX` | NMEA 0183 |
| GPS `1PPS` | `GP14` | GPS `PPS` | Rising-edge UTC discipline |
| Limit Switches (`AZ_HOME`, `EL_MIN`, `EL_MAX`) | `GP15`, `GP16`, `GP17` | Hall / NC Microswitches | Internal pull-up, active LOW |
| Host Link | Native USB-CDC | Linux `/dev/ttyACM*` / macOS `/dev/cu.usbmodem*` | `$ST` CRC-16 protocol |

---

## 4. Motor Driver Current Limiting & RF Suppression

1. **TMC2209 (UART Mode):** Motor RMS current (`IRUN` / `IHOLD`) is configured dynamically in firmware via UART (`stealthChop` enabled for near-silent field operation; `IHOLD` dropped to 40% when parked on worm gears).
2. **TB6600 (External DIP-Switch Mode):** Set DIP switches `S4–S6` to $\le 85\%$ of motor rated phase current and `S1–S3` to `1/8` or `1/16` microstepping. Use 5 V common-cathode or 3.3 V logic-level shifter (`TXS0108E` / `74AHCT125`) if TB6600 optocouplers require $> 3.3\text{ V}$.
3. **RF Immunity (VHF/UHF Transmit Field):**
   - Place Mix-31 or Mix-43 snap-on ferrite chokes on the USB cable, motor leads, and limit-switch harnesses immediately where they exit the electronics enclosure.
   - Mount the BNO055/magnetometer **at least 15 cm away** from stepper motors and DC power buses (e.g., on an elevated non-ferrous PVC/carbon mast or base outrigger) to prevent hard-iron magnetic distortion during auto-north calibration.
   - Use shielded twisted-pair cable for limit switches with 100 nF ceramic bypass capacitors to GND at the MCU input pins.
