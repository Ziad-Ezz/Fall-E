#pragma once

#include "types.h"

class StorageManager {
 public:
  static bool load(RobotConfig& cfg);
  static bool save(const RobotConfig& cfg);
  static void resetDefaults(RobotConfig& cfg, bool keepCalibration);
};
