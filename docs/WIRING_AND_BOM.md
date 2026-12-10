# Star Track — Rev 1.0 Head Unit Wiring Reference & Bill of Materials (BOM)

**Author:** John Steven Durham (`KD8UFZ`)  
**Hardware Revision:** Tripod Head Unit **Rev 1.0**  
**Scope:** Complete Rev 1.0 mechanical & electronics BOM, torque/resolution engineering budget, ESP32-S3 GPIO pinout (synced with [`firmware/src/pin_config.h`](../firmware/src/pin_config.h)), RF choking guidelines, and turnkey COTS mount alternative.

---

## 1. Rev 1.0 Bill of Materials (BOM)

### 1.1 Actuators (Geared Stepper Motors)

| Qty | Component | Exact Part / Model | Key Specifications | Notes |
| :-: | :--- | :--- | :--- | :--- |
| 2 | Geared Az/El Stepper Motors (Standard) | **StepperOnline `17HS24-2104S-MG50`** | NEMA 17, 50:1 planetary gearbox, 10 Nm max permissible torque, 2.1 A/phase, 8 mm D-shaft | **0.036°** full-step / **0.00225°** @ 16× microstep; ~10× torque margin for VHF/UHF Yagi |
| 2 | Geared Az/El Stepper Motors (High-Ratio Alt.) | **StepperOnline `17HS15-1584S-MG100`** | NEMA 17, 100:1 planetary gearbox, 10 Nm max permissible torque, 1.58 A/phase, 8 mm D-shaft | **0.018°** full-step / **0.001125°** @ 16× microstep; higher holding detent for heavy dual-band booms |

### 1.2 Mechanical & Structural Hardware

| Qty | Component | Exact Part / Model | Key Specifications | Notes |
| :-: | :--- | :--- | :--- | :--- |
| 2 | NEMA 17 Mounting Brackets | **Pololu `#2266`** Aluminum L-Bracket | Precision anodized aluminum, 31.0 mm NEMA 17 pattern + slotted base | Rigid zero-flex Az & El motor anchoring |
| 2 | Shaft Couplings | **8 mm Rigid Flange Couplings** | 8 mm bore, 32 mm flange OD, 24 mm bolt circle diameter (BCD), 4× M4 | Couples MG50/MG100 8 mm shafts directly to `az_el_u_yoke()` and `yagi_boom_saddle()` |
| 1 | Tripod Interface | **Impact 3/8"-16 Tripod Base Plate** | Standard 3/8"-16 camera tripod stud interface (1/4"-20 bushing compatible) | Bolts directly to `tripod_base_plate()` |
| 1 | Azimuth Thrust Bearing | **51105 Axial Thrust Ball Bearing** | 25 mm ID × 42 mm OD × 11 mm H, hardened steel | Supports full vertical load of U-yoke + dual-band Yagi off the Az gearbox shaft |
| 1 | Electrical Slip Ring | **SparkFun 6-Wire Capsule Slip Ring** | 6 circuits @ 2 A / 240 V, 12.5 mm body OD, continuous 360° rotation | Routes 4 elevation stepper phase wires (`A1, A2, B1, B2`) + 2 elevation limit switch lines through rotating Az axis |
| 1 | 3D-Printed Head Unit Parts | PETG / ASA prints from [`startrack_az_el_mount.scad`](../hardware/openscad/startrack_az_el_mount.scad) | `base_plate`, `u_yoke`, `boom_saddle` (40% gyroid infill, 4 perimeters) | Optional 6 mm 6061-T6 aluminum reinforcement using [`hardware/plates/`](../hardware/plates/) |
| 1 | Counterweight Hardware | M12 (or 1/2"-13) threaded rod + 0.5–1.5 kg steel washers/weights | Fits rear socket on `yagi_boom_saddle()` | Static-balances boom center of gravity at the El shaft |
| 1 | Dual-Band Satellite Yagi | Arrow II 146/437-10WBP or Elk 2M/440L5 | 144 MHz / 435 MHz, 20–25.4 mm square/round boom | Clamped directly by `yagi_boom_saddle()` |

### 1.3 Embedded Electronics, Sensors & Power

| Qty | Component | Exact Part / Model | Interface / Rating | Notes |
| :-: | :--- | :--- | :--- | :--- |
| 1 | Primary MCU | **Espressif `ESP32-S3-DevKitC-1`** | USB-CDC Serial (`115200 8N1`), dual-core 240 MHz | Host interface to `startrackd` (`/dev/ttyACM*` or `/dev/cu.usbmodem*`) |
| 2 | Silent Stepper Drivers | **BigTreeTech (BTT) `TMC2209`** (v1.3) | STEP/DIR/EN + optional single-wire UART, 2.0 A RMS max | Configure for 16× microstepping (`MICROSTEPS = 16`), StealthChop2 quiet tracking |
| 1 | 9-DoF IMU + Magnetometer | **Adafruit `BNO055`** Breakout | I2C (`GPIO 10` SDA / `GPIO 11` SCL, addr `0x28`) | On-chip NDOF sensor fusion for auto-leveling (roll/pitch) & magnetic heading |
| 1 | GPS / GNSS Module | **Adafruit Ultimate GPS `PA1616D`** (MTK3339) | UART2 (`GPIO 12` RX / `GPIO 13` TX, NMEA @ 9600 bps) | Auto-populates observer Lat/Lon/Alt, Maidenhead grid, magnetic declination lookup & UTC |
| 2 | Homing Limit Switches | **PiBot Mechanical Endstop V5** | Digital active-LOW (`GPIO 14` Az / `GPIO 15` El) | Onboard LED indicator + hardware RC debounce; mounts to endstop bosses |
| 1 | Field Battery | **12 V LiFePO4 Battery Pack** (12.8 V nominal, ≥ 6 Ah) | XT60 / Anderson Powerpole, fused @ 10 A | Powers TMC2209 `VMOT` directly (OrdnanceOS field power standard) |
| 1 | Logic Buck Converter | **LM2596 5 V DC-DC Buck Regulator** | 12 V in → 5.0 V @ 3 A out | Powers ESP32-S3 `5V` rail, BNO055, GPS, and endstops |
| 4–6 | RF Suppression Chokes | **Fair-Rite Type-31 & Type-43 Snap-On Ferrites** | 3–5 turns per lead (USB, stepper leads, IMU/GPS harnesses) | Mandatory for VHF (144 MHz) & UHF (435 MHz) transmit RF immunity |

---

## 2. ESP32-S3 Rev 1.0 GPIO Pinout Table

All pin assignments below match [`firmware/src/pin_config.h`](../firmware/src/pin_config.h) 1:1.

| Subsystem | Signal / Macro | ESP32-S3 GPIO | Direction | Connects To | Electrical Notes |
| :--- | :--- | :---: | :---: | :--- | :--- |
| **Azimuth Drive** | `PIN_STEP_AZ` | `GPIO 4` | Output | BTT TMC2209 #1 `STEP` | Hardware timer / RMT pulse train |
| **Azimuth Drive** | `PIN_DIR_AZ` | `GPIO 5` | Output | BTT TMC2209 #1 `DIR` | CW / CCW rotation direction |
| **Azimuth Drive** | `PIN_EN_AZ` | `GPIO 6` | Output | BTT TMC2209 #1 `EN` | Active **LOW** (HIGH disables coils) |
| **Elevation Drive** | `PIN_STEP_EL` | `GPIO 7` | Output | BTT TMC2209 #2 `STEP` | Hardware timer / RMT pulse train |
| **Elevation Drive** | `PIN_DIR_EL` | `GPIO 8` | Output | BTT TMC2209 #2 `DIR` | Up / Down elevation direction |
| **Elevation Drive** | `PIN_EN_EL` | `GPIO 9` | Output | BTT TMC2209 #2 `EN` | Active **LOW** (HIGH disables coils) |
| **9-DoF IMU** | `PIN_I2C_SDA` | `GPIO 10` | Bidir | Adafruit BNO055 `SDA` | 3.3 V I2C bus (400 kHz, onboard pull-ups) |
| **9-DoF IMU** | `PIN_I2C_SCL` | `GPIO 11` | Output | Adafruit BNO055 `SCL` | 3.3 V I2C clock |
| **GPS / GNSS** | `PIN_GPS_RX` | `GPIO 12` | Input | Adafruit PA1616D `TX` | UART2 RX (NMEA 0183 @ 9600 bps) |
| **GPS / GNSS** | `PIN_GPS_TX` | `GPIO 13` | Output | Adafruit PA1616D `RX` | UART2 TX (PMTK update-rate commands) |
| **Homing Limits** | `PIN_LIMIT_AZ` | `GPIO 14` | Input | PiBot Endstop V5 (Az) `SIG` | `INPUT_PULLUP`, active LOW at Az Home ($0^\circ$) |
| **Homing Limits** | `PIN_LIMIT_EL` | `GPIO 15` | Input | PiBot Endstop V5 (El) `SIG` | `INPUT_PULLUP`, active LOW at El Home ($0^\circ$) |
| **Driver UART (Opt.)** | `PIN_TMC_TX` / `PIN_TMC_RX` | `GPIO 17` / `GPIO 18` | Bidir | TMC2209 `PDN_UART` (via 1 kΩ) | Dynamic `IRUN`/`IHOLD` & 16× microstep config |
| **Host Interface** | Native USB-CDC | USB-C Port | Bidir | Host PC / Raspberry Pi | `$ST` CRC-16 protocol @ `115200 8N1` |

---

## 3. Power Distribution, TMC2209 Current Limiting & RF Hardening

1. **Power Rails:**
   - **12 V LiFePO4 (`VMOT`):** Run 14–16 AWG wire from the battery through a 5 A inline fuse and main power switch directly to both TMC2209 `VMOT`/`GND` terminals (add a `100 µF / 35 V` low-ESR electrolytic capacitor across `VMOT`/`GND` at each driver to absorb back-EMF spikes).
   - **5 V Regulated (`LM2596`):** Adjust the LM2596 output potentiometer to **5.00 V** *before* connecting the ESP32-S3 `5V` pin. Never power stepper motors through the LM2596.
   - **3.3 V Sensor & Logic Rail:** Feed TMC2209 `VIO`, Adafruit BNO055 `VIN (3.3V)`, and Adafruit PA1616D `VIN (3.3V)` from the ESP32-S3 `3V3` regulator output.
   - **Common Ground:** Tie battery negative, LM2596 `GND`, TMC2209 `GND`, ESP32-S3 `GND`, BNO055 `GND`, PA1616D `GND`, and both PiBot Endstop `GND` pins to a single star-ground bus.

2. **TMC2209 `VREF` Current Setting (Standalone Mode):**
   - For BTT TMC2209 modules ($R_{\text{sense}} = 0.11\,\Omega$):
     $$V_{\text{ref}} \approx I_{\text{RMS}} \times 1.41 \approx I_{\text{peak}}$$
   - For the **`17HS24-2104S-MG50`** (2.1 A/phase): set `IRUN` to **1.4–1.6 A RMS** ($V_{\text{ref}} \approx 1.95\text{–}2.15\text{ V}$) for cool, reliable tracking with passive heatsinks.
   - For the **`17HS15-1584S-MG100`** (1.58 A/phase): set `IRUN` to **1.1–1.2 A RMS** ($V_{\text{ref}} \approx 1.55\text{–}1.70\text{ V}$).
   - Configure microstepping pins `MS1 = HIGH`, `MS2 = HIGH` on BTT TMC2209 for standalone `1/16` microstepping (`MICROSTEPS = 16`), or override via UART.

3. **VHF/UHF Transmit RF Immunity & Magnetic Hygiene:**
   - Clamp **Fair-Rite Type-31** (VHF/HF common-mode) and **Type-43** (VHF/UHF 144/435 MHz) ferrite cores onto the USB-C host cable, both stepper motor harnesses, and both PiBot endstop leads directly at the enclosure entry glands (3–5 turns where cable gauge permits).
   - Mount the **Adafruit BNO055** on a non-ferrous plastic/aluminum standoff **at least 15 cm away** from the NEMA 17 motor magnets and 12 V high-current leads so hard-iron distortion does not bias True North auto-alignment.

---

## 4. Turnkey COTS Alternative (Software-First Testing)

If you want to validate **`startrackd`**, SGP4 tracking, Hamlib `rotctld`/`rigctld` Doppler control, Gpredict, and SatDump in the field **before** fabricating and wiring the custom NEMA 17 Rev 1.0 head unit, you can use a turnkey Commercial Off-The-Shelf (COTS) alt-azimuth mount:

- **Recommended COTS Head:** **Sky-Watcher AZ-GTi** WiFi GoTo Alt-Az Mount Head (~5 kg payload capacity, standard 3/8"-16 tripod base, dual-axis closed-loop encoders, 12 V DC or AA power).
- **Integration Path:** Drive the AZ-GTi over Wi-Fi/SynScan UDP or USB-to-EQDirect serial via `indi_skywatcherAltAzMount` / SynScan bridge or Hamlib `rotctld` while exercising the exact same Star Track orbital/Doppler software stack, then swap seamlessly to the custom ESP32-S3 + MG50/MG100 Rev 1.0 head unit once assembled.
