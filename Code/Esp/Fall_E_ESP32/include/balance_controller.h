#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include "encoder_manager.h"
#include "motor_driver.h"
#include "mpu6050_driver.h"
#include "pid_controller.h"
#include "types.h"

class BalanceController {
 public:
  void begin(const RobotConfig& initialCfg);

  RobotConfig getConfig();
  void setConfig(const RobotConfig& newCfg);
  RobotTelemetry getTelemetry();

  void setArmed(bool armed);
  void forceDisarmForOta();
  void setDriveCommand(float speedNorm, float turnNorm);

  void requestCalibration();
  void setZeroBalancePoint();
  void requestEncoderReset();
  // side: 0 = left, 1 = right; pwm: -255..255 (safe timed pulse while DISARMED)
  void requestMotorTest(int side, int pwm);

 private:
  static void taskEntry(void* arg);
  void runLoop();
  void updateStatusLed(RobotState st, uint32_t nowMs);

  MPU6050Driver imu_;
  EncoderManager encoders_;
  MotorDriver motors_;
  PIDController anglePid_;
  PIDController velPid_;

  SemaphoreHandle_t mutex_ = nullptr;
  TaskHandle_t taskHandle_ = nullptr;

  // Protected by mutex_
  RobotConfig cfg_;
  RobotTelemetry telemetry_{};
  DriveCommand drive_{};
  RobotState state_ = RobotState::DISARMED;

  // Pending commands processed safely on Core 1
  bool pendingCalibrate_ = false;
  bool pendingZeroOffset_ = false;
  bool pendingResetEncoders_ = false;
  bool pendingMotorTest_ = false;
  int motorTestSide_ = 0;
  int motorTestPwm_ = 0;

  // Core 1 internal runtime state
  uint32_t motorTestEndMs_ = 0;
  int motorTestActiveSide_ = -1;
  int motorTestActivePwm_ = 0;
  uint32_t autoRearmStartMs_ = 0;
  bool autoRearmTiming_ = false;
  uint8_t velLoopCounter_ = 0;
  float velTiltOffset_ = 0.0f;
  float measuredLoopHz_ = static_cast<float>(CONTROL_LOOP_HZ);
};
