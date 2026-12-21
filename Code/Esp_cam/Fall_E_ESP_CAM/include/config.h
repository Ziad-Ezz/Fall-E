#pragma once

// Serial monitor baud rate
static const unsigned long SERIAL_BAUD = 115200;

// Set to 1 for SoftAP mode (ESP32-CAM creates its own Wi-Fi hotspot).
// Set to 0 to connect to an existing 2.4 GHz Wi-Fi network (STA mode).
#define WIFI_USE_AP 1

// SoftAP credentials (used when WIFI_USE_AP == 1)
static const char *AP_SSID = "ESP32-CAM-Test";
static const char *AP_PASSWORD = "12345678";

// Station credentials (used when WIFI_USE_AP == 0)
static const char *STA_SSID = "West_Dorms";
static const char *STA_PASSWORD = "Ejust@P@ssw0rd$$";
