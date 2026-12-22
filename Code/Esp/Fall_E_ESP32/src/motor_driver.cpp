#include "motor_driver.h"

#include <Arduino.h>
#include <math.h>
#include "config.h"

void MotorDriver::begin() {
  pinMode(PIN_MOTOR_L_IN1, OUTPUT);
  pinMode(PIN_MOTOR_L_IN2, OUTPUT);
  pinMode(PIN_MOTOR_R_IN3, OUTPUT);
  pinMode(PIN_MOTOR_R_IN4, OUTPUT);

  digitalWrite(PIN_MOTOR_L_IN1, LOW);
  digitalWrite(PIN_MOTOR_L_IN2, LOW);
  digitalWrite(PIN_MOTOR_R_IN3, LOW);
  digitalWrite(PIN_MOTOR_R_IN4, LOW);

  // Arduino-ESP32 2.x LEDC API
  ledcSetup(MOTOR_L_LEDC_CH, MOTOR_PWM_FREQ, MOTOR_PWM_RES_BITS);
  ledcAttachPin(PIN_MOTOR_L_ENA, MOTOR_L_LEDC_CH);
  ledcWrite(MOTOR_L_LEDC_CH, 0);

  ledcSetup(MOTOR_R_LEDC_CH, MOTOR_PWM_FREQ, MOTOR_PWM_RES_BITS);
  ledcAttachPin(PIN_MOTOR_R_ENB, MOTOR_R_LEDC_CH);
  ledcWrite(MOTOR_R_LEDC_CH, 0);

  lastLeftPwm_ = 0;
  lastRightPwm_ = 0;

  Serial.printf("[Motors] Ready L=(ENA:%d,IN1:%d,IN2:%d) R=(ENB:%d,IN3:%d,IN4:%d)\n",
                PIN_MOTOR_L_ENA, PIN_MOTOR_L_IN1, PIN_MOTOR_L_IN2,
                PIN_MOTOR_R_ENB, PIN_MOTOR_R_IN3, PIN_MOTOR_R_IN4);
}

int16_t MotorDriver::applySingle(int in1Pin, int in2Pin, uint8_t ledcCh,
                                 float cmd, int16_t deadzone, int16_t maxPwm,
                                 bool invert) {
  const int16_t safeMax = constrain(maxPwm, 0, static_cast<int16_t>(MOTOR_PWM_MAX_DUTY));
  const int16_t safeDz = constrain(deadzone, 0, safeMax);

  float value = constrain(cmd, -static_cast<float>(safeMax), static_cast<float>(safeMax));
  if (invert) value = -value;

  const float mag = fabsf(value);
  if (mag < 1.0f || safeMax == 0) {
    digitalWrite(in1Pin, LOW);
    digitalWrite(in2Pin, LOW);
    ledcWrite(ledcCh, 0);
    return 0;
  }

  // Map [1 .. safeMax] linearly into [safeDz .. safeMax] to overcome motor stiction
  const float norm = mag / static_cast<float>(safeMax);
  int duty = static_cast<int>(roundf(safeDz + norm * (safeMax - safeDz)));
  duty = constrain(duty, 0, safeMax);

  if (value > 0.0f) {
    digitalWrite(in1Pin, HIGH);
    digitalWrite(in2Pin, LOW);
  } else {
    digitalWrite(in1Pin, LOW);
    digitalWrite(in2Pin, HIGH);
  }
  ledcWrite(ledcCh, static_cast<uint32_t>(duty));

  return static_cast<int16_t>((cmd >= 0.0f) ? duty : -duty);
}

void MotorDriver::setMotors(float leftCmd, float rightCmd, const RobotConfig& cfg) {
  lastLeftPwm_ = applySingle(PIN_MOTOR_L_IN1, PIN_MOTOR_L_IN2, MOTOR_L_LEDC_CH,
                             leftCmd, cfg.leftDeadzone, cfg.maxPwm, cfg.invertLeftMotor);
  lastRightPwm_ = applySingle(PIN_MOTOR_R_IN3, PIN_MOTOR_R_IN4, MOTOR_R_LEDC_CH,
                              rightCmd, cfg.rightDeadzone, cfg.maxPwm, cfg.invertRightMotor);
}

void MotorDriver::stop() {
  digitalWrite(PIN_MOTOR_L_IN1, LOW);
  digitalWrite(PIN_MOTOR_L_IN2, LOW);
  digitalWrite(PIN_MOTOR_R_IN3, LOW);
  digitalWrite(PIN_MOTOR_R_IN4, LOW);
  ledcWrite(MOTOR_L_LEDC_CH, 0);
  ledcWrite(MOTOR_R_LEDC_CH, 0);
  lastLeftPwm_ = 0;
  lastRightPwm_ = 0;
}
