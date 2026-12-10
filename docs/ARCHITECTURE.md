# Star Track — System Architecture, Mathematical Formulation & Wire Protocol

**Author:** John Steven Durham (`KD8UFZ`)  
**Repository:** `https://github.com/kilodelta8/StarTrack`  
**Document Scope:** Reference specification for `startrack_core`, `startrackd`, and the ESP32-S3 / RP2040 embedded controller firmware.

---

## 1. End-to-End System Architecture

```mermaid
flowchart LR
    subgraph Sources["External & Sensor Inputs"]
        TLE["NORAD / CelesTrak\nTLE / OMM Cache"]
        GPS["GPS / GNSS NMEA\n(Lat, Lon, Alt, UTC)"]
        IMU["9-DoF IMU + Mag\n(Roll, Pitch, Yaw)"]
    end

    subgraph Host["Host Computer (OrdnanceOS Linux / macOS)"]
        CORE["startrack_core (C++20)\nWGS84 / ENU / GMST\nDoppler / IMU Matrix"]
        DAEMON["startrackd Daemon\nrotctld TCP :4533\nEasyComm II / GS-232B"]
        EXT["Gpredict / SatDump\nPREDICT / Flyby"]
        RIG["rigctld (:4532)\nTransceiver / SDR CAT"]
    end

    subgraph Rig["Tripod Embedded Hub (ESP32-S3 / RP2040)"]
        MCU["Motion Controller\nS-Curve Stepper Engine\nHoming & Limits"]
        DRV["TMC2209 / TB6600\nAz & El Drivers"]
        MOT["Geared NEMA 17/23\nYagi Az/El Rig"]
    end

    TLE --> CORE
    GPS --> MCU
    IMU --> MCU
    MCU <-->|"USB-CDC Serial\n$ST Wire Protocol (CRC-16)"| DAEMON
    CORE <--> DAEMON
    EXT <-->|"TCP :4533"| DAEMON
    DAEMON -->|"Doppler CAT\nTCP :4532"| RIG
    MCU --> DRV --> MOT
```

---

## 2. Geodetic & Topocentric Coordinate Transformations

### 2.1 WGS84 Ellipsoid Constants

All terrestrial observer coordinates use the **WGS84** reference ellipsoid:

| Parameter | Symbol | Value |
| :--- | :---: | :--- |
| Semi-major axis | $a$ | $6\,378\,137.0\text{ m}$ |
| Flattening | $f$ | $1 / 298.257223563$ |
| Semi-minor axis | $b$ | $a(1 - f) = 6\,356\,752.314245\text{ m}$ |
| First eccentricity squared | $e^2$ | $f(2 - f) = 6.69437999014 \times 10^{-3}$ |
| Earth rotation rate | $\omega_E$ | $7.2921151467 \times 10^{-5}\text{ rad/s}$ |
| Speed of light (exact) | $c$ | $299\,792\,458.0\text{ m/s}$ |

### 2.2 Geodetic $(\phi, \lambda, h) \rightarrow$ ECEF $(X, Y, Z)$

Given observer geodetic latitude $\phi$ (rad), east longitude $\lambda$ (rad), and ellipsoidal height $h$ (m), the prime vertical radius of curvature is:

$$N(\phi) = \frac{a}{\sqrt{1 - e^2 \sin^2\phi}}$$

The Earth-Centered Earth-Fixed (ECEF) Cartesian position vector $\mathbf{r}_{\text{obs}}^{\text{ECEF}}$ (in meters) is:

$$\mathbf{r}_{\text{obs}}^{\text{ECEF}} = \begin{bmatrix} (N(\phi) + h)\cos\phi\cos\lambda \\ (N(\phi) + h)\cos\phi\sin\lambda \\ \left(N(\phi)(1 - e^2) + h\right)\sin\phi \end{bmatrix}$$

### 2.3 ECI / TEME $\rightarrow$ ECEF Rotation via GMST

Orbital propagators (such as SGP4/SDP4) output satellite state vectors $(\mathbf{r}_{\text{ECI}}, \mathbf{v}_{\text{ECI}})$ in True Equator Mean Equinox (TEME) / Earth-Centered Inertial coordinates. Converting to ECEF requires Greenwich Mean Sidereal Time $\theta_{\text{GMST}}$ computed from Julian Date $\text{JD}_{\text{UT1}} \approx \text{JD}_{\text{UTC}}$:

$$T = \frac{\text{JD} - 2451545.0}{36525.0}$$

$$\theta_{\text{GMST}}^{\circ} = \left(280.46061837 + 360.98564736629\,(\text{JD} - 2451545.0) + 0.000387933\,T^2 - \frac{T^3}{38710000.0}\right) \bmod 360^\circ$$

The inertial-to-fixed rotation matrix $R_z(\theta_{\text{GMST}})$ transforms position and velocity (accounting for the transport theorem $\boldsymbol{\omega}_E = [0, 0, \omega_E]^T$):

$$\mathbf{r}_{\text{ECEF}} = R_z(\theta_{\text{GMST}})\,\mathbf{r}_{\text{ECI}}$$

$$\mathbf{v}_{\text{ECEF}} = R_z(\theta_{\text{GMST}})\,\mathbf{v}_{\text{ECI}} - \boldsymbol{\omega}_E \times \mathbf{r}_{\text{ECEF}}$$

where:

$$R_z(\theta) = \begin{bmatrix} \cos\theta & \sin\theta & 0 \\ -\sin\theta & \cos\theta & 0 \\ 0 & 0 & 1 \end{bmatrix}$$

### 2.4 ECEF $\rightarrow$ Local Topocentric ENU $(E, N, U)$

Let the line-of-sight range vector from the observer to the target in ECEF be:

$$\Delta\mathbf{r} = \mathbf{r}_{\text{tgt}}^{\text{ECEF}} - \mathbf{r}_{\text{obs}}^{\text{ECEF}}, \qquad \Delta\mathbf{v} = \mathbf{v}_{\text{tgt}}^{\text{ECEF}} - \mathbf{v}_{\text{obs}}^{\text{ECEF}}$$

(for a stationary tripod observer, $\mathbf{v}_{\text{obs}}^{\text{ECEF}} = \mathbf{0}$).

The orthogonal transformation matrix from ECEF to local **East-North-Up (ENU)** at $(\phi, \lambda)$ is:

$$R_{\text{ENU}\leftarrow\text{ECEF}}(\phi, \lambda) = \begin{bmatrix} -\sin\lambda & \cos\lambda & 0 \\ -\sin\phi\cos\lambda & -\sin\phi\sin\lambda & \cos\phi \\ \cos\phi\cos\lambda & \cos\phi\sin\lambda & \sin\phi \end{bmatrix}$$

Applying this matrix yields topocentric position and velocity:

$$\boldsymbol{\rho}_{\text{ENU}} = \begin{bmatrix} e \\ n \\ u \end{bmatrix} = R_{\text{ENU}\leftarrow\text{ECEF}}\,\Delta\mathbf{r}, \qquad \dot{\boldsymbol{\rho}}_{\text{ENU}} = \begin{bmatrix} \dot{e} \\ \dot{n} \\ \dot{u} \end{bmatrix} = R_{\text{ENU}\leftarrow\text{ECEF}}\,\Delta\mathbf{v}$$

### 2.5 Topocentric Look Angles $(Az, El, \rho, \dot{\rho})$

Slant range $\rho$, radial velocity (range rate) $v_r = \dot{\rho}$, azimuth $Az \in [0^\circ, 360^\circ)$ clockwise from True North, and elevation $El \in [-90^\circ, +90^\circ]$ above the local horizon are:

$$\rho = \sqrt{e^2 + n^2 + u^2}$$

$$v_r = \dot{\rho} = \frac{\boldsymbol{\rho}_{\text{ENU}} \cdot \dot{\boldsymbol{\rho}}_{\text{ENU}}}{\rho} = \frac{e\dot{e} + n\dot{n} + u\dot{u}}{\rho}$$

$$Az = \operatorname{atan2}(e, n) \bmod 2\pi$$

$$El = \arcsin\!\left(\frac{u}{\rho}\right) = \operatorname{atan2}\!\left(u, \sqrt{e^2 + n^2}\right)$$

**Sign Convention for Radial Velocity:**
- $v_r < 0$: Target is **approaching** observer (AOS $\rightarrow$ TCA).
- $v_r = 0$: **Time of Closest Approach (TCA)** / maximum elevation.
- $v_r > 0$: Target is **receding** from observer (TCA $\rightarrow$ LOS).

---

## 3. Real-Time Doppler Shift Formulation

### 3.1 First-Order and Relativistic Doppler Shift

For a nominal carrier frequency $f_0$ (Hz) and radial velocity $v_r$ (m/s), the received frequency shift $\Delta f$ and shifted frequency $f_{\text{rx}}$ are:

$$\Delta f = -f_0 \frac{v_r}{c}, \qquad f_{\text{rx}} = f_0 \left(1 - \frac{v_r}{c}\right)$$

Star Track also provides the exact longitudinal relativistic formula (for high-precision EME / deep-space checks), where $\beta = v_r / c$:

$$f_{\text{rx,rel}} = f_0 \sqrt{\frac{1 - \beta}{1 + \beta}}$$

At LEO orbital velocities ($|v_r| \le 7.7\text{ km/s}$, $\beta \le 2.6 \times 10^{-5}$), the second-order relativistic term $\frac{1}{2}\beta^2 f_0$ is $< 0.15\text{ Hz}$ at $435\text{ MHz}$.

### 3.2 Uplink Pre-Compensation & Transponder Modes

To arrive at the satellite receiver on nominal frequency $f_{\text{up},0}$, the ground station must **pre-compensate** its transmit frequency in the opposite direction:

$$f_{\text{tx}} = \frac{f_{\text{up},0}}{1 - v_r / c} \approx f_{\text{up},0}\left(1 + \frac{v_r}{c}\right)$$

| Mode | Downlink Tuning ($f_{\text{rx}}$) | Uplink Tuning ($f_{\text{tx}}$) | Typical Amateur Example |
| :--- | :--- | :--- | :--- |
| **FM Voice / Repeater** | $f_{\text{dn},0}(1 - v_r/c)$ | $f_{\text{up},0}/(1 - v_r/c)$ | ISS Crossband (`145.990` up / `437.800` dn) |
| **CW Beacon / Telemetry** | $f_{\text{dn},0}(1 - v_r/c)$ | N/A (`0 Hz`) | CubeSat / ISS `145.800 MHz` |
| **APRS / Packet** | $f_{\text{dn},0}(1 - v_r/c)$ | $f_{\text{up},0}/(1 - v_r/c)$ | ISS Digipeater (`145.825 MHz`) |
| **Linear Inverting** | $f_{\text{dn,nom}} = f_{\text{sum}} - f_{\text{up,nom}}$, then apply $(1 - v_r/c)$ | Pre-compensated $f_{\text{up,nom}}/(1 - v_r/c)$ | Mode U/V & V/U (FO-29, RS-44, AO-7 Mode B) |
| **Linear Non-Inverting** | $f_{\text{dn,nom}} = f_{\text{up,nom}} + f_{\text{offset}}$, then apply $(1 - v_r/c)$ | Pre-compensated $f_{\text{up,nom}}/(1 - v_r/c)$ | Non-inverting linear satellites |

---

## 4. 3D IMU Auto-Leveling & True North Rotation Matrix

When deployed rapidly in the field on uneven terrain without a compass or bubble level, the Star Track tripod has an arbitrary orientation relative to local True ENU.

### 4.1 Reference Frame Definitions

1. **World Frame ($\mathcal{W}$, True ENU):**
   - $+\hat{\mathbf{x}}_{\mathcal{W}}$: **True East** ($Az = 90^\circ, El = 0^\circ$)
   - $+\hat{\mathbf{y}}_{\mathcal{W}}$: **True North** ($Az = 0^\circ, El = 0^\circ$)
   - $+\hat{\mathbf{z}}_{\mathcal{W}}$: **True Local Up** ($El = 90^\circ$)

2. **Mount Frame ($\mathcal{M}$, Fixed to Tripod Base after Homing):**
   - $+\hat{\mathbf{x}}_{\mathcal{M}}$: Mount Right (mount $Az_m = 90^\circ, El_m = 0^\circ$)
   - $+\hat{\mathbf{y}}_{\mathcal{M}}$: Mount Home Forward (mount $Az_m = 0^\circ, El_m = 0^\circ$, aligned with Azimuth home switch)
   - $+\hat{\mathbf{z}}_{\mathcal{M}}$: Mount Azimuth Spindle Axis (mount $El_m = 90^\circ$)

A pointing direction $(Az, El)$ in either frame maps to a unit vector $\hat{\mathbf{u}}$:

$$\hat{\mathbf{u}}(Az, El) = \begin{bmatrix} \cos(El)\sin(Az) \\ \cos(El)\cos(Az) \\ \sin(El) \end{bmatrix}$$

### 4.2 Magnetic Declination & Intrinsic Z-X-Y Orientation Matrix

The IMU measures the mount base orientation relative to Magnetic ENU:
- **Magnetic Heading (Yaw) $\psi_m$:** Clockwise angle from Magnetic North to the mount's $+\hat{\mathbf{y}}_{\mathcal{M}}$ home axis.
- **Magnetic Declination $\delta$:** East-positive angle from True North to Magnetic North (obtained from WMM2025/IGRF lookup or GPS/host configuration).
- **True Heading:** $\psi_t = (\psi_m + \delta) \bmod 360^\circ$.
- **Pitch $\theta$:** Nose-up tilt of $+\hat{\mathbf{y}}_{\mathcal{M}}$ (rotation about $+\hat{\mathbf{x}}_{\mathcal{M}}$).
- **Roll $\phi$:** Right-wing-down tilt of $+\hat{\mathbf{x}}_{\mathcal{M}}$ (rotation about $+\hat{\mathbf{y}}_{\mathcal{M}}$; positive roll dips $+\hat{\mathbf{x}}_{\mathcal{M}}$ downward toward $-\hat{\mathbf{z}}_{\mathcal{W}}$).

The orthonormal rotation matrix transforming a vector from the **Mount frame $\mathcal{M}$ to the World True ENU frame $\mathcal{W}$** is:

$$R_{\mathcal{W}\leftarrow\mathcal{M}} = R_z(-\psi_t)\, R_x(\theta)\, R_y(\phi)$$

where:

$$R_z(-\psi_t) = \begin{bmatrix} \cos\psi_t & \sin\psi_t & 0 \\ -\sin\psi_t & \cos\psi_t & 0 \\ 0 & 0 & 1 \end{bmatrix}, \quad R_x(\theta) = \begin{bmatrix} 1 & 0 & 0 \\ 0 & \cos\theta & -\sin\theta \\ 0 & \sin\theta & \cos\theta \end{bmatrix}, \quad R_y(\phi) = \begin{bmatrix} \cos\phi & 0 & \sin\phi \\ 0 & 1 & 0 \\ -\sin\phi & 0 & \cos\phi \end{bmatrix}$$

**Verification of Sign Conventions:**
- If $\theta = 0, \phi = 0, \psi_t = +90^\circ$ (mount home points True East): $R_{\mathcal{W}\leftarrow\mathcal{M}} [0, 1, 0]^T = [1, 0, 0]^T$ (True East).
- If $\psi_t = 0, \phi = 0, \theta = +10^\circ$ (mount home tilted $10^\circ$ upward): $R_{\mathcal{W}\leftarrow\mathcal{M}} [0, 1, 0]^T = [0, \cos 10^\circ, \sin 10^\circ]^T$.
- If $\psi_t = 0, \theta = 0, \phi = +10^\circ$ (mount right side tilted $10^\circ$ downward): $R_{\mathcal{W}\leftarrow\mathcal{M}} [1, 0, 0]^T = [\cos 10^\circ, 0, -\sin 10^\circ]^T$.

### 4.3 Commanded Mount Angles & Telemetry Readback

Because $R_{\mathcal{W}\leftarrow\mathcal{M}} \in SO(3)$ is strictly orthogonal ($R^{-1} = R^T$, $\det R = +1$):

1. **World Target $\rightarrow$ Mount Stepper Command:**
   $$\hat{\mathbf{u}}_{\mathcal{M}} = R_{\mathcal{W}\leftarrow\mathcal{M}}^T\,\hat{\mathbf{u}}_{\mathcal{W}}(Az_{\text{true}}, El_{\text{true}})$$
   $$Az_m = \operatorname{atan2}(u_{\mathcal{M},x}, u_{\mathcal{M},y}) \bmod 360^\circ, \qquad El_m = \arcsin\!\left(\operatorname{clamp}(u_{\mathcal{M},z}, -1, 1)\right)$$

2. **Mount Encoder/Step Position $\rightarrow$ True World Telemetry (for `rotctld` `p` queries):**
   $$\hat{\mathbf{u}}_{\mathcal{W}} = R_{\mathcal{W}\leftarrow\mathcal{M}}\,\hat{\mathbf{u}}_{\mathcal{M}}(Az_m, El_m)$$

---

## 5. Azimuth Cable-Wrap Prevention & $180^\circ$ Zenith Flip Logic

To avoid coax/harness entanglement and zenith keyhole slew spikes:

1. **Azimuth Unwrapping ($[Az_{\min}, Az_{\max}]$, default $[0^\circ, 450^\circ]$ with $90^\circ$ overlap):**
   - Given current continuous azimuth $Az_{\text{cur}}$ and desired wrapped azimuth $Az_{\text{tgt}} \in [0^\circ, 360^\circ)$, evaluate candidate angles $Az_{\text{tgt}} + 360^\circ k$ within mechanical soft limits $[Az_{\min}, Az_{\max}]$ and select the candidate minimizing $|Az_{\text{cand}} - Az_{\text{cur}}|$.
2. **Optional $180^\circ$ Elevation Flip Mode (when hardware supports $El \in [0^\circ, 180^\circ]$):**
   - Any sky direction $(Az, El)$ is identically pointed by the flipped configuration:
     $$(Az_{\text{flip}}, El_{\text{flip}}) = \left((Az + 180^\circ) \bmod 360^\circ,\; 180^\circ - El\right)$$
   - When a high-elevation pass ($El_{\max} > 80^\circ$) would force a rapid $180^\circ$ azimuth whip across the zenith keyhole or hit an azimuth stop, `resolve_mount_angles()` evaluates both normal and flipped trajectories and picks the minimum-slew valid solution.

---

## 6. Deterministic Serial Wire Protocol (`startrackd` $\leftrightarrow$ MCU)

Communication over USB-CDC Serial (`115200 8N1`, LF or CRLF terminated) uses an ASCII/JSON framed protocol with **CRC-16/CCITT-FALSE** (polynomial `0x1021`, initial value `0xFFFF`, no reflection, no final XOR) to guarantee frame integrity in high-RF VHF/UHF shack environments.

### 6.1 Frame Format

```text
$ST,<SEQ>,<CMD>,<PAYLOAD>*<CRC16>\r\n
```

- **Prefix:** Literal `$ST,`
- **`SEQ`:** Unsigned 32-bit monotonically increasing sequence number (`0`–`4294967295`) for matching responses to commands.
- **`CMD`:** Uppercase ASCII command token (1–16 chars).
- **`PAYLOAD`:** Compact key-value or JSON object payload (must not contain `*`, `\r`, or `\n`).
- **`CRC16`:** 4-character uppercase hexadecimal CRC-16/CCITT-FALSE computed over every byte **strictly between `$` and `*`** (i.e., `ST,<SEQ>,<CMD>,<PAYLOAD>`).

### 6.2 Command Reference

| Command | Direction | Payload Example | Semantics |
| :--- | :---: | :--- | :--- |
| `PING` | Host $\to$ MCU | `{}` | Heartbeat & latency check |
| `HOME` | Host $\to$ MCU | `{"axes":"BOTH"}` | Run mechanical homing sequence (`AZ`, `EL`, or `BOTH`) |
| `MOVE` | Host $\to$ MCU | `{"az":142.35,"el":38.20,"vel":15.0}` | Command target mount Az/El (deg) and max slew rate (deg/s) |
| `STOP` | Host $\to$ MCU | `{"mode":"DECEL"}` | Controlled stop (`DECEL`) or immediate e-stop (`HARD`) |
| `PARK` | Host $\to$ MCU | `{"az":0.0,"el":0.0}` | Slew to stow/park position and reduce holding current |
| `STAT` | Host $\to$ MCU | `{}` | Request full telemetry packet |
| `CAL` | Host $\to$ MCU | `{"decl_deg":-7.42}` | Trigger IMU auto-north & tilt sample with magnetic declination |
| `ACK` | MCU $\to$ Host | `{"ok":true,"cmd":"MOVE"}` | Command accepted |
| `ERR` | MCU $\to$ Host | `{"code":4,"msg":"EL_LIMIT"}` | Command rejected or fault code |
| `TEL` | MCU $\to$ Host | `{"az":142.34,"el":38.21,"roll":1.2,"pitch":-0.8,"yaw":214.5,"lat":39.9612,"lon":-82.9988,"alt":275.0,"fix":1,"homed":1}` | Full telemetry snapshot |

### 6.3 External Protocol Emulation (Host Daemon)

In addition to the internal `$ST` wire protocol, `startrackd` exposes standard amateur radio interfaces (implemented in `software/core/include/startrack/protocol.hpp`):
- **Hamlib `rotctld` TCP (`:4533`):** `p`/`get_pos`, `P <az> <el>`/`set_pos`, `S`/`stop`, `K`/`park`, `R`/`reset`, `_`/`get_info`, `q`/`quit`, and `+` extended response syntax.
- **EasyComm II:** `AZ<az> EL<el> [UP<hz> DN<hz>]`, `AZ`, `EL`, `SA`, `SE`, `RESET`, `PARK`.
- **Yaesu GS-232B:** `W<aaa> <eee>`, `M<aaa>`, `C`, `C2`, `S`, `A`, `E`.
