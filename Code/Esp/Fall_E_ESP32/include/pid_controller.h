#pragma once

class PIDController {
 public:
  void setGains(float kp, float ki, float kd, float iMax, float outMax);
  void reset();

  // Standard error-based PID (uses filtered derivative of error)
  float compute(float error, float dt);

  // PID with externally measured derivative of process variable (dMeasurement = d(pv)/dt)
  // Uses -Kd * dMeasurement so derivative kick is avoided (ideal for gyro rate!).
  float computeWithDerivative(float error, float dMeasurement, float dt);

  float integral() const { return integral_; }

 private:
  float kp_ = 0.0f;
  float ki_ = 0.0f;
  float kd_ = 0.0f;
  float iMax_ = 0.0f;
  float outMax_ = 0.0f;

  float integral_ = 0.0f;
  float prevError_ = 0.0f;
  bool firstRun_ = true;
};
