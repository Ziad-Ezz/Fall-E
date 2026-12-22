#pragma once

#include <stdint.h>
#include <string.h>
#include "config.h"

// =============================================================================
// Fall-E Shared Data Structures & Defaults
// =============================================================================

enum class PitchAxis : uint8_t {
  FLAT_X = 0,  // Board flat, wheel axle along X (pitch rotates around X)
  FLAT_Y = 1,  // Board flat, wheel axle along Y (pitch rotates around Y)
  VERT_X = 2,  // Board upright, wheel axle along X
  VERT_Y = 3   // Board upright, wheel axle along Y
};

enum class RobotState : uint8_t {
  DISARMED = 0,
  ARMED = 1,
  FALLEN = 2,
  CALIBRATING = 3,
  FAULT_IMU = 4,
  OTA_LOCKED = 5
};

inline const char* robotStateToString(RobotState s) {
  switch (s) {
    case RobotState::DISARMED:    return "DISARMED";
    case RobotState::ARMED:       return "ARMED";
    case RobotState::FALLEN:      return "FALLEN";
    case RobotState::CALIBRATING: return "CALIBRATING";
    case RobotState::FAULT_IMU:   return "FAULT_IMU";
    case RobotState::OTA_LOCKED:  return "OTA_LOCKED";
    default:                      return "UNKNOWN";
  }
}

struct RobotConfig {
  // Inner Angle (Balance) PID
  float angleKp;
  float angleKi;
  float angleKd;
  float angleIMax;
  float angleOffset;  // Mechanical zero balance angle (deg)

  // Outer Velocity PID (cascaded into target angle offset)
  bool velEnabled;
  float velKp;
  float velKi;
  float velKd;
  float velIMax;
  float maxTiltCmd;   // Max tilt offset commanded by velocity loop (deg)

  // Steering & Drive
  float yawKd;
  float maxDriveRpm;
  float maxTurnPwm;

  // Motors (L298N)
  int16_t leftDeadzone;
  int16_t rightDeadzone;
  int16_t maxPwm;
  bool invertLeftMotor;
  bool invertRightMotor;

  // IMU & Encoders
  uint8_t pitchAxis;  // Cast of PitchAxis (0..3)
  bool invertPitch;
  bool invertLeftEncoder;
  bool invertRightEncoder;
  float encoderCpr;

  // 1D Kalman Filter tuning
  float kalmanQAngle;
  float kalmanQBias;
  float kalmanRMeasure;

  // Gyro bias offsets (dps)
  float gyroOffsetX;
  float gyroOffsetY;
  float gyroOffsetZ;

  // Safety
  float maxFallAngle;
  bool autoRearm;

  // Optional Wi-Fi STA credentials (empty -> AP mode)
  char wifiSsid[33];
  char wifiPass[65];

  static RobotConfig defaults() {
    RobotConfig c{};
    c.angleKp = 18.0f;
    c.angleKi = 0.0f;
    c.angleKd = 0.8f;
    c.angleIMax = 120.0f;
    c.angleOffset = 0.0f;

    c.velEnabled = false;
    c.velKp = 0.08f;
    c.velKi = 0.02f;
    c.velKd = 0.0f;
    c.velIMax = 6.0f;
    c.maxTiltCmd = 8.0f;

    c.yawKd = 0.35f;
    c.maxDriveRpm = 120.0f;
    c.maxTurnPwm = 90.0f;

    c.leftDeadzone = 35;
    c.rightDeadzone = 35;
    c.maxPwm = 255;
    c.invertLeftMotor = false;
    c.invertRightMotor = false;

    c.pitchAxis = static_cast<uint8_t>(PitchAxis::FLAT_X);
    c.invertPitch = false;
    c.invertLeftEncoder = false;
    c.invertRightEncoder = false;
    c.encoderCpr = DEFAULT_ENCODER_CPR;

    c.kalmanQAngle = 0.001f;
    c.kalmanQBias = 0.003f;
    c.kalmanRMeasure = 0.03f;

    c.gyroOffsetX = 0.0f;
    c.gyroOffsetY = 0.0f;
    c.gyroOffsetZ = 0.0f;

    c.maxFallAngle = 45.0f;
    c.autoRearm = false;

    strncpy(c.wifiSsid, DEFAULT_STA_SSID, sizeof(c.wifiSsid) - 1);
    strncpy(c.wifiPass, DEFAULT_STA_PASS, sizeof(c.wifiPass) - 1);
    return c;
  }
};

struct RobotTelemetry {
  float pitchDeg;
  float targetAngleDeg;
  float pitchRateDps;
  float yawRateDps;
  int16_t leftPwm;
  int16_t rightPwm;
  float leftRpm;
  float rightRpm;
  float linearVelMs;
  int32_t leftTicks;
  int32_t rightTicks;
  float loopHz;
  RobotState state;
  bool imuOk;
  uint32_t imuIntCount;
  uint32_t freeHeap;
  uint32_t uptimeMs;
};

struct DriveCommand {
  float speedNorm;     // -1.0 .. +1.0
  float turnNorm;      // -1.0 .. +1.0
  uint32_t lastUpdateMs;
};
