# ESP32-CAM Test Firmware (AI-Thinker)

Simple PlatformIO test firmware to verify that an **AI-Thinker ESP32-CAM** board and its camera module are working.

## What It Tests

- **LED self-test:** Blinks the onboard red status LED (`GPIO 33`, active LOW) twice and briefly pulses the white flash LED (`GPIO 4`) at boot.
- **Board & PSRAM diagnostics:** Prints chip model, CPU frequency, and PSRAM size/free bytes over Serial (`115200` baud).
- **Camera init & test capture:** Initializes the camera, prints the sensor PID (e.g. `0x26` for OV2640), and captures one JPEG frame over Serial (works even without Wi-Fi). If initialization fails, it prints the hex error code and fast-blinks the red status LED.
- **Web interface:** Serves a live MJPEG stream (`:81/stream`), snapshot button (`/capture`), and flash LED toggle (`/flash`) on a dark-themed web page (`/`).
- **Heartbeat:** Gently pulses the red status LED once every 2 seconds while running.

## Project Structure

- `platformio.ini` — PlatformIO configuration (`esp32cam`, `115200` monitor, `huge_app.csv`).
- `include/camera_pins.h` — AI-Thinker ESP32-CAM camera and LED pin mapping.
- `include/config.h` — Serial baud rate and Wi-Fi mode/credentials.
- `src/main.cpp` — Diagnostics, camera initialization, Wi-Fi setup, and HTTP/MJPEG servers.

## Wiring for Flashing (FTDI / USB-to-TTL)

Use **5V** power if possible (3.3V from many USB-TTL adapters can cause brownouts).

| USB-TTL / FTDI | ESP32-CAM |
| --- | --- |
| 5V | 5V |
| GND | GND |
| TX | U0R (RX) |
| RX | U0T (TX) |
| — | **IO0 -> GND** (only while uploading) |

1. Connect **IO0 to GND** before powering on to enter bootloader/upload mode.
2. Upload the firmware.
3. Disconnect **IO0 from GND**.
4. Press the **RST** button on the back of the ESP32-CAM to run the test.

## Build, Upload & Monitor (PlatformIO)

From this directory (`Code/Esp_cam/Fall_E_ESP_CAM`):

```bash
pio run
pio run --target upload
pio device monitor
```

The serial monitor uses **115200** baud.

## Viewing the Camera Stream

By default (`WIFI_USE_AP 1` in `include/config.h`), the ESP32-CAM creates its own Wi-Fi hotspot:

- **SSID:** `ESP32-CAM-Test`
- **Password:** `12345678`
- **URL:** `http://192.168.4.1`

Connect your phone or PC to `ESP32-CAM-Test` and open `http://192.168.4.1` in a browser.

### Optional: Connect to Your Own Wi-Fi

Edit `include/config.h`:

1. Set `#define WIFI_USE_AP 0`
2. Set `STA_SSID` and `STA_PASSWORD` to your 2.4 GHz Wi-Fi network.
3. Re-upload and check the Serial Monitor for the assigned IP address.
