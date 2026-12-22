#include "encoder_manager.h"

#include <Arduino.h>
#include "config.h"

namespace {
// 4x quadrature transition lookup table: index = (prevState << 2) | currState
constexpr int8_t QUAD_TABLE[16] = {
    0, -1,  1,  0,
    1,  0,  0, -1,
   -1,  0,  0,  1,
    0,  1, -1,  0
};
constexpr float RPM_SMOOTH_ALPHA = 0.25f;
}  // namespace

portMUX_TYPE EncoderManager::leftMux_ = portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE EncoderManager::rightMux_ = portMUX_INITIALIZER_UNLOCKED;
volatile int32_t EncoderManager::leftRawDelta_ = 0;
volatile int32_t EncoderManager::rightRawDelta_ = 0;
volatile uint8_t EncoderManager::leftPrevState_ = 0;
volatile uint8_t EncoderManager::rightPrevState_ = 0;

void IRAM_ATTR EncoderManager::leftIsr() {
  portENTER_CRITICAL_ISR(&leftMux_);
  const uint8_t a = static_cast<uint8_t>(digitalRead(PIN_ENC_L_A));
  const uint8_t b = static_cast<uint8_t>(digitalRead(PIN_ENC_L_B));
  const uint8_t curr = static_cast<uint8_t>((a << 1) | b);
  const uint8_t idx = static_cast<uint8_t>((leftPrevState_ << 2) | curr);
  leftRawDelta_ += QUAD_TABLE[idx];
  leftPrevState_ = curr;
  portEXIT_CRITICAL_ISR(&leftMux_);
}

void IRAM_ATTR EncoderManager::rightIsr() {
  portENTER_CRITICAL_ISR(&rightMux_);
  const uint8_t a = static_cast<uint8_t>(digitalRead(PIN_ENC_R_A));
  const uint8_t b = static_cast<uint8_t>(digitalRead(PIN_ENC_R_B));
  const uint8_t curr = static_cast<uint8_t>((a << 1) | b);
  const uint8_t idx = static_cast<uint8_t>((rightPrevState_ << 2) | curr);
  rightRawDelta_ += QUAD_TABLE[idx];
  rightPrevState_ = curr;
  portEXIT_CRITICAL_ISR(&rightMux_);
}

void EncoderManager::begin() {
  pinMode(PIN_ENC_L_A, INPUT_PULLUP);
  pinMode(PIN_ENC_L_B, INPUT_PULLUP);
  pinMode(PIN_ENC_R_A, INPUT_PULLUP);
  pinMode(PIN_ENC_R_B, INPUT_PULLUP);

  leftPrevState_ = static_cast<uint8_t>((digitalRead(PIN_ENC_L_A) << 1) | digitalRead(PIN_ENC_L_B));
  rightPrevState_ = static_cast<uint8_t>((digitalRead(PIN_ENC_R_A) << 1) | digitalRead(PIN_ENC_R_B));
  leftRawDelta_ = 0;
  rightRawDelta_ = 0;

  attachInterrupt(digitalPinToInterrupt(PIN_ENC_L_A), leftIsr, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_L_B), leftIsr, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_R_A), rightIsr, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_R_B), rightIsr, CHANGE);

  Serial.printf("[Encoders] Ready L=(A:%d,B:%d) R=(A:%d,B:%d)\n",
                PIN_ENC_L_A, PIN_ENC_L_B, PIN_ENC_R_A, PIN_ENC_R_B);
}

void EncoderManager::update(float dt, const RobotConfig& cfg) {
  int32_t dLeft = 0;
  int32_t dRight = 0;

  portENTER_CRITICAL(&leftMux_);
  dLeft = leftRawDelta_;
  leftRawDelta_ = 0;
  portEXIT_CRITICAL(&leftMux_);

  portENTER_CRITICAL(&rightMux_);
  dRight = rightRawDelta_;
  rightRawDelta_ = 0;
  portEXIT_CRITICAL(&rightMux_);

  if (cfg.invertLeftEncoder) dLeft = -dLeft;
  if (cfg.invertRightEncoder) dRight = -dRight;

  leftTicks_ += dLeft;
  rightTicks_ += dRight;

  const float cpr = (cfg.encoderCpr > 1.0f) ? cfg.encoderCpr : DEFAULT_ENCODER_CPR;
  if (dt > 1e-5f) {
    const float rawLeftRpm = (static_cast<float>(dLeft) / cpr) * (60.0f / dt);
    const float rawRightRpm = (static_cast<float>(dRight) / cpr) * (60.0f / dt);
    leftRpm_ = (1.0f - RPM_SMOOTH_ALPHA) * leftRpm_ + RPM_SMOOTH_ALPHA * rawLeftRpm;
    rightRpm_ = (1.0f - RPM_SMOOTH_ALPHA) * rightRpm_ + RPM_SMOOTH_ALPHA * rawRightRpm;
    linearVelMs_ = (avgRpm() / 60.0f) * WHEEL_CIRCUMFERENCE_M;
  }
}

void EncoderManager::resetCounts() {
  portENTER_CRITICAL(&leftMux_);
  leftRawDelta_ = 0;
  portEXIT_CRITICAL(&leftMux_);

  portENTER_CRITICAL(&rightMux_);
  rightRawDelta_ = 0;
  portEXIT_CRITICAL(&rightMux_);

  leftTicks_ = 0;
  rightTicks_ = 0;
  leftRpm_ = 0.0f;
  rightRpm_ = 0.0f;
  linearVelMs_ = 0.0f;
}
