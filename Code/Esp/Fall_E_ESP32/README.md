# Fall-E Self-Balancing Robot — ESP32 Firmware & Tuning Platform

Modular PlatformIO firmware for the **Fall-E** 2-wheeled self-balancing robot (`nodemcu-32s`, Arduino-ESP32 2.x). Includes a **200 Hz dual-core real-time balance controller**, a **live browser-based PID tuning dashboard**, **NVS flash persistence**, and **dual wireless OTA firmware upload** (both PlatformIO `espota` and Web UI `.bin` upload).

Zero external library dependencies are required — everything uses built-in ESP32 Arduino libraries (`Wire`, `WiFi`, `WebServer`, `ESPmDNS`, `ArduinoOTA`, `Update`, `Preferences`).

---

## Hardware Pin Mapping

| Subsystem | Signal | ESP32 GPIO | Notes |
| --- | --- | --- | --- |
| **MPU6050 (I2C)** | SDA | `GPIO 23` | Custom pin (not default 21) |
| | SCL | `GPIO 22` | 400 kHz I2C, 5 ms timeout |
| | INT | `GPIO 13` | `DATA_RDY` interrupt counter |
| | AD0 | Floating / GND | Probes `0x68`, falls back to `0x69` |
| **L298N Left Motor** | ENA (PWM) | `GPIO 4` | LEDC Ch 0, 5 kHz, 8-bit |
| | IN1 | `GPIO 16` | Direction |
| | IN2 | `GPIO 17` | Direction |
| **L298N Right Motor** | ENB (PWM) | `GPIO 27` | LEDC Ch 1, 5 kHz, 8-bit |
| | IN3 | `GPIO 26` | Direction |
| | IN4 | `GPIO 25` | Direction |
| **Left Encoder** | A | `GPIO 18` | 4× quadrature, `INPUT_PULLUP` |
| | B | `GPIO 19` | 4× quadrature, `INPUT_PULLUP` |
| **Right Encoder** | A | `GPIO 33` | 4× quadrature, `INPUT_PULLUP` |
| | B | `GPIO 32` | 4× quadrature, `INPUT_PULLUP` |
| **Status LED** | Onboard | `GPIO 2` | Slow blink = disarmed, solid = armed, fast = fallen/fault |

---

## File Architecture

```text
Code/Esp/Fall_E_ESP32/
├── platformio.ini                 # USB + OTA environments, min_spiffs.csv (2× ~1.9 MB OTA slots)
├── include/
│   ├── config.h                   # Exact pinout, loop timing, Wi-Fi/OTA & safety constants
│   ├── types.h                    # RobotConfig, RobotTelemetry, RobotState, defaults
│   ├── mpu6050_driver.h           # Direct I2C MPU6050 + 1D Kalman filter + gyro calibration
│   ├── encoder_manager.h          # IRAM 4× quadrature encoder ISRs & smoothed RPM
│   ├── motor_driver.h             # L298N direction & deadzone-compensated LEDC PWM
│   ├── pid_controller.h           # Anti-windup PID (supports gyro-rate derivative)
│   ├── balance_controller.h       # Core 1 FreeRTOS 200 Hz cascaded balance task
│   ├── storage_manager.h          # NVS flash persistence (Preferences)
│   ├── network_ota.h              # Wi-Fi STA/AP fallback, mDNS, ArduinoOTA
│   ├── web_dashboard.h            # Core 0 HTTP REST API + streaming .bin OTA handler
│   └── web_ui.h                   # Self-contained PROGMEM dark-mode dashboard HTML/CSS/JS
└── src/
    ├── main.cpp                   # System init & task launch
    ├── mpu6050_driver.cpp
    ├── encoder_manager.cpp
    ├── motor_driver.cpp
    ├── pid_controller.cpp
    ├── balance_controller.cpp
    ├── storage_manager.cpp
    ├── network_ota.cpp
    └── web_dashboard.cpp
```

### Dual-Core Task Separation
- **Core 1 (priority 4, 200 Hz)**: `BalanceController` exclusively owns the I2C bus (`MPU6050`), reads encoders, updates the 1D Kalman filter, runs the outer 50 Hz Velocity PID + inner 200 Hz Angle PID, enforces fall-cutoff safety, and drives the L298N.
- **Core 0 (priority 1)**: `WebDashboard` (`WebServer` on port 80) and `ArduinoOTA`. Config and telemetry pass through a mutex-protected snapshot so Wi-Fi traffic never causes control-loop jitter.

---

## First-Time USB Upload

Run from `Code/Esp/Fall_E_ESP32`:

```bash
pio run -e nodemcu-32s -t upload
pio device monitor
```

By default (no Wi-Fi STA configured yet), the ESP32 starts its own hotspot:
- **SSID:** `Fall-E-Bot`
- **Password:** `12345678`
- **Dashboard:** `http://192.168.4.1` (or `http://fall-e.local`)

*(Optional)* Open the **OTA & Wi-Fi** tab in the dashboard to save your 2.4 GHz router SSID/password. On reboot, the ESP32 tries STA for 8 seconds and automatically falls back to AP mode if unreachable.

---

## Wireless Code Upload (No Cable)

Both methods lock and stop the motors (`OTA_LOCKED`) before flashing.

### Option A: PlatformIO Wireless Upload (`ArduinoOTA`)
1. Connect your PC to `Fall-E-Bot` (or the same router as the robot).
2. Run:
   ```bash
   pio run -e nodemcu-32s-ota -t upload
   ```
   If `fall-e.local` does not resolve on your network, change `upload_port` in `platformio.ini` to `192.168.4.1` (AP mode) or the STA IP printed on Serial / header bar.

### Option B: Web Browser `.bin` Upload
1. Build the firmware: `pio run -e nodemcu-32s`
2. Open the dashboard → **OTA & Wi-Fi** tab.
3. Select `.pio/build/nodemcu-32s/firmware.bin` and click **Upload Firmware**.

---

## Step-by-Step Commissioning & PID Tuning

1. **Check IMU orientation (DISARMED):**
   - Tilt the robot forward by hand and watch **Pitch Angle** on the dashboard.
   - If the wrong axis responds, pick the matching **MPU6050 Pitch Axis** in **Hardware & Cal**.
   - Keep the robot completely still on a flat surface and click **Calibrate Gyro**.
2. **Check motor & encoder directions (DISARMED, wheels lifted):**
   - Click **Left +110** and **Right +110** to verify both wheels spin forward and **Live Ticks** count **up** (`+`).
   - Use **Invert Left/Right Motor** or **Invert Left/Right Encoder** if any direction is reversed.
   - Find each wheel's minimum moving PWM and set **Left/Right Deadzone PWM**.
3. **Measure Encoder CPR (optional):**
   - Click **Reset Encoders**, rotate one wheel exactly 1 full turn by hand, and enter the tick count into **Encoder CPR (4x)**.
4. **Set mechanical balance point:**
   - Hold the robot upright at its natural balance point and click **Set Angle as Zero**.
5. **Tune Inner Angle PID (Velocity Loop OFF first):**
   - Start with `Ki = 0`, `Kd = 0`, slowly raise `angleKp` until the robot oscillates around upright.
   - Increase `angleKd` to damp the oscillation until it holds upright smoothly.
   - Verify falling forward makes the wheels drive forward (if it runs away, toggle **Invert Pitch Sign** or flip both motor directions).
   - Add a small `angleKi` only if needed to eliminate steady-state lean.
6. **Enable Outer Velocity PID (optional anti-drift & driving):**
   - Turn on **Enable Velocity Loop** and gently raise `velKp` and `velKi` so the robot stays parked in place instead of slowly creeping away.
   - Use the **Drive** tab (or WASD / Arrow keys) to drive; press **Spacebar** anytime for instant E-Stop.
7. Click **Save to Flash** to keep all gains and calibrations across reboots.
