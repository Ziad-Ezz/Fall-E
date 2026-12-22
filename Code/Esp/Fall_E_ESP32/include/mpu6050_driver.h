#pragma once

#include <stdint.h>
#include "types.h"

class MPU6050Driver {
 public:
  bool begin(const RobotConfig& cfg);
  bool update(float dt, const RobotConfig& cfg);
  bool calibrateGyro(uint16_t samples, float& outOx, float& outOy, float& outOz);
  void resetFilter();

  float pitchDeg() const { return pitchDeg_; }
  float pitchRateDps() const { return pitchRateDps_; }
  float yawRateDps() const { return yawRateDps_; }
  bool isHealthy() const { return healthy_; }
  uint8_t address() const { return addr_; }
  uint8_t whoAmI() const { return whoAmI_; }
  uint32_t intCount() const { return intCount_; }

 private:
  struct Kalman1D {
    float angle = 0.0f;
    float bias = 0.0f;
    float P[2][2] = {{0.0f, 0.0f}, {0.0f, 0.0f}};

    void reset(float initialAngle);
    float update(float newAngle, float newRate, float dt,
                 float qAngle, float qBias, float rMeasure);
  };

  bool probeAddress(uint8_t addr, uint8_t& whoOut);
  bool configureDevice();
  bool writeReg(uint8_t reg, uint8_t val);
  bool readBytes(uint8_t startReg, uint8_t* buf, size_t len);
  bool readRaw(int16_t& ax, int16_t& ay, int16_t& az,
               int16_t& gx, int16_t& gy, int16_t& gz);
  void computeAxisSignals(float ax, float ay, float az,
                          float gx, float gy, float gz,
                          const RobotConfig& cfg,
                          float& accelAngleDeg,
                          float& pitchRate,
                          float& yawRate) const;

  static void IRAM_ATTR onDataReadyIsr();
  static volatile uint32_t intCount_;

  uint8_t addr_ = MPU_ADDR_PRIMARY;
  uint8_t whoAmI_ = 0;
  bool healthy_ = false;
  bool filterSeeded_ = false;
  uint32_t consecutiveFails_ = 0;

  Kalman1D kalman_;
  float pitchDeg_ = 0.0f;
  float pitchRateDps_ = 0.0f;
  float yawRateDps_ = 0.0f;
};
