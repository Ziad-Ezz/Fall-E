#pragma once

#include <stdint.h>
#include "types.h"

class MotorDriver {
 public:
  void begin();
  void setMotors(float leftCmd, float rightCmd, const RobotConfig& cfg);
  void stop();

  int16_t lastLeftPwm() const { return lastLeftPwm_; }
  int16_t lastRightPwm() const { return lastRightPwm_; }

 private:
  int16_t applySingle(int in1Pin, int in2Pin, uint8_t ledcCh,
                      float cmd, int16_t deadzone, int16_t maxPwm, bool invert);

  int16_t lastLeftPwm_ = 0;
  int16_t lastRightPwm_ = 0;
};
