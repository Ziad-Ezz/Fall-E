#pragma once

#include <Arduino.h>
#include "balance_controller.h"
#include "types.h"

class NetworkOTA {
 public:
  void begin(const RobotConfig& cfg, BalanceController& ctrl);
  void handle();

  const char* ipString() const { return ipBuf_; }
  const char* modeString() const { return isApMode_ ? "AP" : "STA"; }
  bool isApMode() const { return isApMode_; }

 private:
  void startApMode();
  void startMdnsAndOta(BalanceController& ctrl);

  bool isApMode_ = true;
  char ipBuf_[24] = "0.0.0.0";
};
