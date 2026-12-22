#include "balance_controller.h"

#include <Arduino.h>
#include <math.h>
#include "config.h"

void BalanceController::begin(const RobotConfig& initialCfg) {
  mutex_ = xSemaphoreCreateMutex();
  cfg_ = initialCfg;

  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);

  motors_.begin();
  motors_.stop();
  encoders_.begin();

  const bool imuOk = imu_.begin(cfg_);
  state_ = imuOk ? RobotState::DISARMED : RobotState::FAULT_IMU;

  telemetry_.state = state_;
  telemetry_.imuOk = imuOk;
  telemetry_.freeHeap = ESP.getFreeHeap();
  telemetry_.uptimeMs = millis();

  xTaskCreatePinnedToCore(
      taskEntry,
      "balance_task",
      BALANCE_TASK_STACK,
      this,
      BALANCE_TASK_PRIORITY,
      &taskHandle_,
      BALANCE_TASK_CORE);
}

void BalanceController::taskEntry(void* arg) {
  static_cast<BalanceController*>(arg)->runLoop();
}

RobotConfig BalanceController::getConfig() {
  RobotConfig copy{};
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) == pdTRUE) {
    copy = cfg_;
    xSemaphoreGive(mutex_);
  }
  return copy;
}

void BalanceController::setConfig(const RobotConfig& newCfg) {
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) == pdTRUE) {
    const bool axisChanged = (cfg_.pitchAxis != newCfg.pitchAxis) ||
                             (cfg_.invertPitch != newCfg.invertPitch);
    cfg_ = newCfg;
    if (axisChanged) {
      imu_.resetFilter();
    }
    xSemaphoreGive(mutex_);
  }
}

RobotTelemetry BalanceController::getTelemetry() {
  RobotTelemetry snap{};
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) == pdTRUE) {
    snap = telemetry_;
    xSemaphoreGive(mutex_);
  }
  return snap;
}

void BalanceController::setArmed(bool armed) {
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) == pdTRUE) {
    if (state_ == RobotState::OTA_LOCKED) {
      xSemaphoreGive(mutex_);
      return;
    }
    if (!armed) {
      if (state_ != RobotState::FAULT_IMU && state_ != RobotState::CALIBRATING) {
        state_ = RobotState::DISARMED;
      }
      motorTestEndMs_ = 0;
      drive_.speedNorm = 0.0f;
      drive_.turnNorm = 0.0f;
    } else {
      if (imu_.isHealthy() && state_ != RobotState::CALIBRATING) {
        state_ = RobotState::ARMED;
        anglePid_.reset();
        velPid_.reset();
        velTiltOffset_ = 0.0f;
        velLoopCounter_ = 0;
        motorTestEndMs_ = 0;
      }
    }
    xSemaphoreGive(mutex_);
  }
}

void BalanceController::forceDisarmForOta() {
  motors_.stop();
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
    state_ = RobotState::OTA_LOCKED;
    motorTestEndMs_ = 0;
    drive_.speedNorm = 0.0f;
    drive_.turnNorm = 0.0f;
    xSemaphoreGive(mutex_);
  }
}

void BalanceController::setDriveCommand(float speedNorm, float turnNorm) {
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(10)) == pdTRUE) {
    drive_.speedNorm = constrain(speedNorm, -1.0f, 1.0f);
    drive_.turnNorm = constrain(turnNorm, -1.0f, 1.0f);
    drive_.lastUpdateMs = millis();
    xSemaphoreGive(mutex_);
  }
}

void BalanceController::requestCalibration() {
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) == pdTRUE) {
    if (state_ != RobotState::OTA_LOCKED) {
      pendingCalibrate_ = true;
    }
    xSemaphoreGive(mutex_);
  }
}

void BalanceController::setZeroBalancePoint() {
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) == pdTRUE) {
    pendingZeroOffset_ = true;
    xSemaphoreGive(mutex_);
  }
}

void BalanceController::requestEncoderReset() {
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) == pdTRUE) {
    pendingResetEncoders_ = true;
    xSemaphoreGive(mutex_);
  }
}

void BalanceController::requestMotorTest(int side, int pwm) {
  if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) == pdTRUE) {
    if (state_ == RobotState::DISARMED && (side == 0 || side == 1)) {
      pendingMotorTest_ = true;
      motorTestSide_ = side;
      motorTestPwm_ = constrain(pwm, -MOTOR_PWM_MAX_DUTY, MOTOR_PWM_MAX_DUTY);
    }
    xSemaphoreGive(mutex_);
  }
}

void BalanceController::updateStatusLed(RobotState st, uint32_t nowMs) {
  bool on = false;
  switch (st) {
    case RobotState::ARMED:
      on = true;  // Solid ON when armed
      break;
    case RobotState::DISARMED:
      on = ((nowMs / 750) % 2) == 0;  // Slow blink
      break;
    case RobotState::FALLEN:
    case RobotState::FAULT_IMU:
      on = ((nowMs / 120) % 2) == 0;  // Fast blink
      break;
    case RobotState::CALIBRATING:
    case RobotState::OTA_LOCKED:
      on = ((nowMs / 250) % 2) == 0;  // Medium blink
      break;
  }
  digitalWrite(PIN_STATUS_LED, on ? HIGH : LOW);
}

void BalanceController::runLoop() {
  TickType_t lastWake = xTaskGetTickCount();
  uint32_t prevMicros = micros();

  for (;;) {
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(CONTROL_PERIOD_MS));

    const uint32_t nowMicros = micros();
    float dt = static_cast<float>(nowMicros - prevMicros) * 1e-6f;
    prevMicros = nowMicros;
    if (dt < 0.001f || dt > 0.05f) {
      dt = CONTROL_DT_SEC;
    }
    measuredLoopHz_ = 0.9f * measuredLoopHz_ + 0.1f * (1.0f / dt);

    const uint32_t nowMs = millis();

    // Snapshot shared config, state, drive, and pending commands
    RobotConfig cfg{};
    RobotState st = RobotState::DISARMED;
    DriveCommand drive{};
    bool doCalib = false;
    bool doZero = false;
    bool doResetEnc = false;
    bool doMotorTest = false;
    int reqTestSide = 0;
    int reqTestPwm = 0;

    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(2)) == pdTRUE) {
      cfg = cfg_;
      st = state_;
      drive = drive_;
      if (pendingCalibrate_) {
        doCalib = true;
        pendingCalibrate_ = false;
        state_ = RobotState::CALIBRATING;
        st = state_;
      }
      if (pendingZeroOffset_) {
        doZero = true;
        pendingZeroOffset_ = false;
      }
      if (pendingResetEncoders_) {
        doResetEnc = true;
        pendingResetEncoders_ = false;
      }
      if (pendingMotorTest_) {
        doMotorTest = true;
        reqTestSide = motorTestSide_;
        reqTestPwm = motorTestPwm_;
        pendingMotorTest_ = false;
      }
      xSemaphoreGive(mutex_);
    }

    if (doResetEnc) {
      encoders_.resetCounts();
    }

    // Gyro calibration executes exclusively on Core 1 (owns I2C bus)
    if (doCalib) {
      motors_.stop();
      float ox = 0.0f, oy = 0.0f, oz = 0.0f;
      const bool ok = imu_.calibrateGyro(GYRO_CALIB_SAMPLES, ox, oy, oz);
      if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) == pdTRUE) {
        if (ok) {
          cfg_.gyroOffsetX = ox;
          cfg_.gyroOffsetY = oy;
          cfg_.gyroOffsetZ = oz;
          cfg = cfg_;
          Serial.printf("[Calib] Gyro offsets: X=%.3f Y=%.3f Z=%.3f dps\n", ox, oy, oz);
        } else {
          Serial.println("[Calib] Gyro calibration failed (I2C read error)");
        }
        if (state_ == RobotState::CALIBRATING) {
          state_ = imu_.isHealthy() ? RobotState::DISARMED : RobotState::FAULT_IMU;
        }
        st = state_;
        xSemaphoreGive(mutex_);
      }
      prevMicros = micros();
      lastWake = xTaskGetTickCount();
      continue;
    }

    // Always stop motors and skip I2C if OTA is in progress
    if (st == RobotState::OTA_LOCKED) {
      motors_.stop();
      updateStatusLed(st, nowMs);
      continue;
    }

    // Read IMU & encoders (Core 1 exclusive I2C ownership)
    const bool imuReadOk = imu_.update(dt, cfg);
    encoders_.update(dt, cfg);

    if (!imu_.isHealthy()) {
      motors_.stop();
      st = RobotState::FAULT_IMU;
    } else if (st == RobotState::FAULT_IMU && imuReadOk) {
      st = RobotState::DISARMED;
    }

    if (doZero && imu_.isHealthy()) {
      cfg.angleOffset = imu_.pitchDeg();
      if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(20)) == pdTRUE) {
        cfg_.angleOffset = cfg.angleOffset;
        xSemaphoreGive(mutex_);
      }
      Serial.printf("[Calib] Zero balance angle set to %.2f deg\n", cfg.angleOffset);
    }

    if (doMotorTest && st == RobotState::DISARMED) {
      motorTestActiveSide_ = reqTestSide;
      motorTestActivePwm_ = reqTestPwm;
      motorTestEndMs_ = nowMs + MOTOR_TEST_DURATION_MS;
    }

    const float pitch = imu_.pitchDeg();
    const float pitchRate = imu_.pitchRateDps();
    const float yawRate = imu_.yawRateDps();
    float targetAngle = cfg.angleOffset;

    if (st == RobotState::ARMED) {
      motorTestEndMs_ = 0;

      // Fall-cutoff safety check
      if (fabsf(pitch - cfg.angleOffset) > cfg.maxFallAngle) {
        motors_.stop();
        anglePid_.reset();
        velPid_.reset();
        velTiltOffset_ = 0.0f;
        st = RobotState::FALLEN;
        autoRearmTiming_ = false;
      } else {
        // Drive command watchdog
        float cmdSpeed = 0.0f;
        float cmdTurn = 0.0f;
        if ((nowMs - drive.lastUpdateMs) <= DRIVE_WATCHDOG_MS) {
          cmdSpeed = drive.speedNorm;
          cmdTurn = drive.turnNorm;
        }

        // Outer Velocity PID @ 50 Hz (cascaded into target angle offset)
        if (cfg.velEnabled) {
          velLoopCounter_++;
          if (velLoopCounter_ >= VELOCITY_LOOP_DIV) {
            velLoopCounter_ = 0;
            const float outerDt = dt * static_cast<float>(VELOCITY_LOOP_DIV);
            const float targetRpm = cmdSpeed * cfg.maxDriveRpm;
            const float velError = targetRpm - encoders_.avgRpm();
            velPid_.setGains(cfg.velKp, cfg.velKi, cfg.velKd, cfg.velIMax, cfg.maxTiltCmd);
            velTiltOffset_ = velPid_.compute(velError, outerDt);
          }
          targetAngle = cfg.angleOffset + velTiltOffset_;
        } else {
          velTiltOffset_ = 0.0f;
          velPid_.reset();
          targetAngle = cfg.angleOffset + (cmdSpeed * cfg.maxTiltCmd);
        }

        // Inner Angle PID @ 200 Hz (derivative uses gyro rate directly)
        const float angleError = targetAngle - pitch;
        anglePid_.setGains(cfg.angleKp, cfg.angleKi, cfg.angleKd,
                           cfg.angleIMax, static_cast<float>(cfg.maxPwm));
        const float balanceOut = anglePid_.computeWithDerivative(angleError, pitchRate, dt);

        // Steering mix with yaw damping
        const float turnOut = (cmdTurn * cfg.maxTurnPwm) - (cfg.yawKd * yawRate);
        const float leftCmd = balanceOut + turnOut;
        const float rightCmd = balanceOut - turnOut;
        motors_.setMotors(leftCmd, rightCmd, cfg);
      }
    } else if (st == RobotState::FALLEN) {
      motors_.stop();
      if (cfg.autoRearm && fabsf(pitch - cfg.angleOffset) < AUTO_REARM_BAND_DEG) {
        if (!autoRearmTiming_) {
          autoRearmTiming_ = true;
          autoRearmStartMs_ = nowMs;
        } else if ((nowMs - autoRearmStartMs_) >= AUTO_REARM_HOLD_MS) {
          anglePid_.reset();
          velPid_.reset();
          velTiltOffset_ = 0.0f;
          st = RobotState::ARMED;
          autoRearmTiming_ = false;
        }
      } else {
        autoRearmTiming_ = false;
      }
    } else if (st == RobotState::DISARMED && motorTestEndMs_ != 0 &&
               static_cast<int32_t>(motorTestEndMs_ - nowMs) > 0) {
      // Safe timed motor test pulse while disarmed
      if (motorTestActiveSide_ == 0) {
        motors_.setMotors(static_cast<float>(motorTestActivePwm_), 0.0f, cfg);
      } else {
        motors_.setMotors(0.0f, static_cast<float>(motorTestActivePwm_), cfg);
      }
    } else {
      motorTestEndMs_ = 0;
      motors_.stop();
    }

    updateStatusLed(st, nowMs);

    // Publish telemetry & updated state snapshot
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(2)) == pdTRUE) {
      // Only commit state if Core 0 hasn't locked for OTA in the meantime
      if (state_ != RobotState::OTA_LOCKED) {
        state_ = st;
      }
      telemetry_.pitchDeg = pitch;
      telemetry_.targetAngleDeg = targetAngle;
      telemetry_.pitchRateDps = pitchRate;
      telemetry_.yawRateDps = yawRate;
      telemetry_.leftPwm = motors_.lastLeftPwm();
      telemetry_.rightPwm = motors_.lastRightPwm();
      telemetry_.leftRpm = encoders_.leftRpm();
      telemetry_.rightRpm = encoders_.rightRpm();
      telemetry_.linearVelMs = encoders_.linearVelMs();
      telemetry_.leftTicks = encoders_.leftTicks();
      telemetry_.rightTicks = encoders_.rightTicks();
      telemetry_.loopHz = measuredLoopHz_;
      telemetry_.state = state_;
      telemetry_.imuOk = imu_.isHealthy();
      telemetry_.imuIntCount = imu_.intCount();
      telemetry_.freeHeap = ESP.getFreeHeap();
      telemetry_.uptimeMs = nowMs;
      xSemaphoreGive(mutex_);
    }
  }
}
