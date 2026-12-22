#pragma once

#include <stdint.h>
#include <freertos/FreeRTOS.h>

// =============================================================================
// Fall-E Self-Balancing Robot — Hardware & System Configuration
// =============================================================================

// --- MPU6050 (I2C) ---
// NOTE: Custom SDA pin (GPIO 23) instead of ESP32 default GPIO 21.
constexpr int PIN_MPU_SDA = 23;
constexpr int PIN_MPU_SCL = 22;
constexpr int PIN_MPU_INT = 13;
constexpr uint8_t MPU_ADDR_PRIMARY = 0x68;    // AD0 low / floating
constexpr uint8_t MPU_ADDR_SECONDARY = 0x69;  // AD0 high fallback
constexpr uint32_t I2C_CLOCK_HZ = 400000;
constexpr uint16_t I2C_TIMEOUT_MS = 5;

// --- L298N Motor Driver ---
constexpr int PIN_MOTOR_L_ENA = 4;   // PWM (LEDC ch 0)
constexpr int PIN_MOTOR_L_IN1 = 16;
constexpr int PIN_MOTOR_L_IN2 = 17;

constexpr int PIN_MOTOR_R_ENB = 27;  // PWM (LEDC ch 1)
constexpr int PIN_MOTOR_R_IN3 = 26;
constexpr int PIN_MOTOR_R_IN4 = 25;

// --- Arduino-ESP32 2.x LEDC PWM Configuration ---
constexpr uint32_t MOTOR_PWM_FREQ = 5000;
constexpr uint8_t MOTOR_PWM_RES_BITS = 8;
constexpr int MOTOR_PWM_MAX_DUTY = (1 << MOTOR_PWM_RES_BITS) - 1;  // 255
constexpr uint8_t MOTOR_L_LEDC_CH = 0;
constexpr uint8_t MOTOR_R_LEDC_CH = 1;

// --- Quadrature Encoders (4x, INPUT_PULLUP) ---
constexpr int PIN_ENC_R_A = 33;
constexpr int PIN_ENC_R_B = 32;
constexpr int PIN_ENC_L_A = 18;
constexpr int PIN_ENC_L_B = 19;

// --- Status LED (Onboard NodeMCU-32S Blue LED) ---
constexpr int PIN_STATUS_LED = 2;

// --- Robot Geometry (from CAD) ---
constexpr float WHEEL_DIAMETER_M = 0.068f;  // 68 mm outer diameter
constexpr float WHEEL_CIRCUMFERENCE_M = 3.14159265f * WHEEL_DIAMETER_M;
constexpr float DEFAULT_ENCODER_CPR = 937.0f;  // Typical JGA25-371 250 RPM 4x CPR

// --- Real-Time Control Loop Timing (Core 1) ---
constexpr uint32_t CONTROL_LOOP_HZ = 200;
constexpr float CONTROL_DT_SEC = 1.0f / static_cast<float>(CONTROL_LOOP_HZ);  // 0.005 s
constexpr uint32_t CONTROL_PERIOD_MS = 1000 / CONTROL_LOOP_HZ;                // 5 ms
constexpr uint8_t VELOCITY_LOOP_DIV = 4;  // 200 Hz / 4 = 50 Hz outer velocity loop

// --- Wi-Fi, mDNS & OTA ---
constexpr char DEFAULT_AP_SSID[] = "Fall-E-Bot";
constexpr char DEFAULT_AP_PASS[] = "12345678";
constexpr char MDNS_HOSTNAME[] = "fall-e";
constexpr char OTA_HOSTNAME[] = "fall-e";
constexpr char DEFAULT_STA_SSID[] = "West_Dorms";
constexpr char DEFAULT_STA_PASS[] = "Ejust@P@ssw0rd$$";
constexpr uint32_t WIFI_STA_TIMEOUT_MS = 14000;

// --- Safety & Watchdogs ---
constexpr uint32_t DRIVE_WATCHDOG_MS = 600;
constexpr uint32_t MOTOR_TEST_DURATION_MS = 400;
constexpr uint32_t AUTO_REARM_HOLD_MS = 500;
constexpr float AUTO_REARM_BAND_DEG = 5.0f;
constexpr uint16_t GYRO_CALIB_SAMPLES = 400;
constexpr uint32_t IMU_FAIL_THRESHOLD = 10;

// --- FreeRTOS Task Layout ---
constexpr uint32_t BALANCE_TASK_STACK = 4096;
constexpr uint8_t BALANCE_TASK_PRIORITY = 4;
constexpr BaseType_t BALANCE_TASK_CORE = 1;

constexpr uint32_t WEB_TASK_STACK = 8192;
constexpr uint8_t WEB_TASK_PRIORITY = 1;
constexpr BaseType_t WEB_TASK_CORE = 0;

// --- NVS Storage ---
constexpr char NVS_NAMESPACE[] = "fall_e";
constexpr uint32_t CONFIG_MAGIC = 0xFA11E001u;
