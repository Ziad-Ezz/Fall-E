#include "pid_controller.h"

#include <Arduino.h>

void PIDController::setGains(float kp, float ki, float kd, float iMax, float outMax) {
  kp_ = kp;
  ki_ = ki;
  kd_ = kd;
  iMax_ = (iMax >= 0.0f) ? iMax : 0.0f;
  outMax_ = (outMax >= 0.0f) ? outMax : 0.0f;
}

void PIDController::reset() {
  integral_ = 0.0f;
  prevError_ = 0.0f;
  firstRun_ = true;
}

float PIDController::compute(float error, float dt) {
  if (dt <= 1e-6f) {
    return 0.0f;
  }

  integral_ += error * dt;
  if (iMax_ > 0.0f) {
    integral_ = constrain(integral_, -iMax_, iMax_);
  }

  float derivative = 0.0f;
  if (!firstRun_) {
    derivative = (error - prevError_) / dt;
  }
  prevError_ = error;
  firstRun_ = false;

  float output = kp_ * error + ki_ * integral_ + kd_ * derivative;
  if (outMax_ > 0.0f) {
    output = constrain(output, -outMax_, outMax_);
  }
  return output;
}

float PIDController::computeWithDerivative(float error, float dMeasurement, float dt) {
  if (dt <= 1e-6f) {
    return 0.0f;
  }

  integral_ += error * dt;
  if (iMax_ > 0.0f) {
    integral_ = constrain(integral_, -iMax_, iMax_);
  }

  prevError_ = error;
  firstRun_ = false;

  // Since error = setpoint - measurement, d(error)/dt = -d(measurement)/dt
  float output = kp_ * error + ki_ * integral_ - kd_ * dMeasurement;
  if (outMax_ > 0.0f) {
    output = constrain(output, -outMax_, outMax_);
  }
  return output;
}
