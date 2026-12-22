#pragma once

#include <stdint.h>
#include "types.h"

class EncoderManager {
 public:
  void begin();
  void update(float dt, const RobotConfig& cfg);
  void resetCounts();

  int32_t leftTicks() const { return leftTicks_; }
  int32_t rightTicks() const { return rightTicks_; }
  float leftRpm() const { return leftRpm_; }
  float rightRpm() const { return rightRpm_; }
  float avgRpm() const { return 0.5f * (leftRpm_ + rightRpm_); }
  float linearVelMs() const { return linearVelMs_; }

 private:
  static void IRAM_ATTR leftIsr();
  static void IRAM_ATTR rightIsr();

  static portMUX_TYPE leftMux_;
  static portMUX_TYPE rightMux_;
  static volatile int32_t leftRawDelta_;
  static volatile int32_t rightRawDelta_;
  static volatile uint8_t leftPrevState_;
  static volatile uint8_t rightPrevState_;

  int32_t leftTicks_ = 0;
  int32_t rightTicks_ = 0;
  float leftRpm_ = 0.0f;
  float rightRpm_ = 0.0f;
  float linearVelMs_ = 0.0f;
};
