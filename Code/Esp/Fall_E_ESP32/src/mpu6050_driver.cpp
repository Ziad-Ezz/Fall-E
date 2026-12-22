#include "mpu6050_driver.h"

#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include "config.h"

namespace {
constexpr uint8_t REG_SMPLRT_DIV = 0x19;
constexpr uint8_t REG_CONFIG = 0x1A;
constexpr uint8_t REG_GYRO_CONFIG = 0x1B;
constexpr uint8_t REG_ACCEL_CONFIG = 0x1C;
constexpr uint8_t REG_INT_PIN_CFG = 0x37;
constexpr uint8_t REG_INT_ENABLE = 0x38;
constexpr uint8_t REG_ACCEL_XOUT_H = 0x3B;
constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;
constexpr uint8_t REG_WHO_AM_I = 0x75;

// +/-2g -> 16384 LSB/g, +/-500 dps -> 65.5 LSB/(deg/s)
constexpr float ACCEL_LSB_PER_G = 16384.0f;
constexpr float GYRO_LSB_PER_DPS = 65.5f;
constexpr float RAD_TO_DEG_F = 57.2957795f;
}  // namespace

volatile uint32_t MPU6050Driver::intCount_ = 0;

void IRAM_ATTR MPU6050Driver::onDataReadyIsr() {
  intCount_ = intCount_ + 1;
}

void MPU6050Driver::Kalman1D::reset(float initialAngle) {
  angle = initialAngle;
  bias = 0.0f;
  P[0][0] = 0.0f;
  P[0][1] = 0.0f;
  P[1][0] = 0.0f;
  P[1][1] = 0.0f;
}

float MPU6050Driver::Kalman1D::update(float newAngle, float newRate, float dt,
                                      float qAngle, float qBias, float rMeasure) {
  // Predict
  const float rate = newRate - bias;
  angle += dt * rate;

  P[0][0] += dt * (dt * P[1][1] - P[0][1] - P[1][0] + qAngle);
  P[0][1] -= dt * P[1][1];
  P[1][0] -= dt * P[1][1];
  P[1][1] += qBias * dt;

  // Update
  const float S = P[0][0] + rMeasure;
  if (S <= 1e-9f) {
    return angle;
  }
  const float K0 = P[0][0] / S;
  const float K1 = P[1][0] / S;

  const float y = newAngle - angle;
  angle += K0 * y;
  bias += K1 * y;

  const float P00Temp = P[0][0];
  const float P01Temp = P[0][1];

  P[0][0] -= K0 * P00Temp;
  P[0][1] -= K0 * P01Temp;
  P[1][0] -= K1 * P00Temp;
  P[1][1] -= K1 * P01Temp;

  return angle;
}

bool MPU6050Driver::begin(const RobotConfig& cfg) {
  Wire.begin(PIN_MPU_SDA, PIN_MPU_SCL, I2C_CLOCK_HZ);
  Wire.setTimeOut(I2C_TIMEOUT_MS);
  delay(20);

  uint8_t who = 0;
  if (probeAddress(MPU_ADDR_PRIMARY, who)) {
    addr_ = MPU_ADDR_PRIMARY;
    whoAmI_ = who;
  } else if (probeAddress(MPU_ADDR_SECONDARY, who)) {
    addr_ = MPU_ADDR_SECONDARY;
    whoAmI_ = who;
  } else {
    healthy_ = false;
    Serial.printf("[MPU6050] Not found on SDA=%d SCL=%d (tried 0x%02X, 0x%02X)\n",
                  PIN_MPU_SDA, PIN_MPU_SCL, MPU_ADDR_PRIMARY, MPU_ADDR_SECONDARY);
    return false;
  }

  if (!configureDevice()) {
    healthy_ = false;
    Serial.printf("[MPU6050] Register config failed at 0x%02X\n", addr_);
    return false;
  }

  pinMode(PIN_MPU_INT, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_MPU_INT), onDataReadyIsr, RISING);

  filterSeeded_ = false;
  consecutiveFails_ = 0;
  healthy_ = true;

  // Seed filter with initial reading
  update(CONTROL_DT_SEC, cfg);

  Serial.printf("[MPU6050] Ready at 0x%02X (WHO_AM_I=0x%02X) SDA=%d SCL=%d INT=%d\n",
                addr_, whoAmI_, PIN_MPU_SDA, PIN_MPU_SCL, PIN_MPU_INT);
  return true;
}

bool MPU6050Driver::probeAddress(uint8_t addr, uint8_t& whoOut) {
  addr_ = addr;
  Wire.beginTransmission(addr);
  if (Wire.endTransmission(true) != 0) {
    return false;
  }
  uint8_t val = 0;
  if (!readBytes(REG_WHO_AM_I, &val, 1)) {
    return false;
  }
  // Accept genuine 0x68/0x69 and common clone IDs (0x70, 0x71, 0x72, 0x98, etc.)
  if (val == 0x00 || val == 0xFF) {
    return false;
  }
  whoOut = val;
  return true;
}

bool MPU6050Driver::configureDevice() {
  if (!writeReg(REG_PWR_MGMT_1, 0x01)) return false;  // Wake up, PLL with X gyro
  delay(10);
  if (!writeReg(REG_SMPLRT_DIV, 0x04)) return false;   // 1 kHz / (1+4) = 200 Hz
  if (!writeReg(REG_CONFIG, 0x03)) return false;       // DLPF ~42 Hz
  if (!writeReg(REG_GYRO_CONFIG, 0x08)) return false;  // +/-500 dps
  if (!writeReg(REG_ACCEL_CONFIG, 0x00)) return false; // +/-2g
  if (!writeReg(REG_INT_PIN_CFG, 0x10)) return false;  // Clear INT on any read
  if (!writeReg(REG_INT_ENABLE, 0x01)) return false;   // DATA_RDY_EN
  return true;
}

bool MPU6050Driver::writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr_);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission(true) == 0;
}

bool MPU6050Driver::readBytes(uint8_t startReg, uint8_t* buf, size_t len) {
  Wire.beginTransmission(addr_);
  Wire.write(startReg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  const size_t got = Wire.requestFrom(static_cast<int>(addr_), static_cast<int>(len), 1);
  if (got != len) {
    while (Wire.available()) {
      Wire.read();
    }
    return false;
  }
  for (size_t i = 0; i < len; ++i) {
    buf[i] = static_cast<uint8_t>(Wire.read());
  }
  return true;
}

bool MPU6050Driver::readRaw(int16_t& ax, int16_t& ay, int16_t& az,
                            int16_t& gx, int16_t& gy, int16_t& gz) {
  uint8_t raw[14];
  if (!readBytes(REG_ACCEL_XOUT_H, raw, sizeof(raw))) {
    return false;
  }
  ax = static_cast<int16_t>((raw[0] << 8) | raw[1]);
  ay = static_cast<int16_t>((raw[2] << 8) | raw[3]);
  az = static_cast<int16_t>((raw[4] << 8) | raw[5]);
  // raw[6..7] = temperature (unused)
  gx = static_cast<int16_t>((raw[8] << 8) | raw[9]);
  gy = static_cast<int16_t>((raw[10] << 8) | raw[11]);
  gz = static_cast<int16_t>((raw[12] << 8) | raw[13]);
  return true;
}

void MPU6050Driver::computeAxisSignals(float ax, float ay, float az,
                                       float gx, float gy, float gz,
                                       const RobotConfig& cfg,
                                       float& accelAngleDeg,
                                       float& pitchRate,
                                       float& yawRate) const {
  const PitchAxis axis = static_cast<PitchAxis>(cfg.pitchAxis & 0x03);
  switch (axis) {
    case PitchAxis::FLAT_X:
      // Board flat, wheel axle along X -> pitch is rotation around X (ay vs az)
      accelAngleDeg = atan2f(ay, az) * RAD_TO_DEG_F;
      pitchRate = gx;
      yawRate = gz;
      break;
    case PitchAxis::FLAT_Y:
      // Board flat, wheel axle along Y -> pitch is rotation around Y (ax vs az)
      accelAngleDeg = atan2f(-ax, az) * RAD_TO_DEG_F;
      pitchRate = gy;
      yawRate = gz;
      break;
    case PitchAxis::VERT_X:
      // Board upright, wheel axle along X -> pitch uses az vs ay
      accelAngleDeg = atan2f(az, ay) * RAD_TO_DEG_F;
      pitchRate = gx;
      yawRate = gy;
      break;
    case PitchAxis::VERT_Y:
      // Board upright, wheel axle along Y -> pitch uses az vs ax
      accelAngleDeg = atan2f(az, ax) * RAD_TO_DEG_F;
      pitchRate = gy;
      yawRate = gx;
      break;
  }

  if (cfg.invertPitch) {
    accelAngleDeg = -accelAngleDeg;
    pitchRate = -pitchRate;
  }
}

bool MPU6050Driver::update(float dt, const RobotConfig& cfg) {
  int16_t rax = 0, ray = 0, raz = 0;
  int16_t rgx = 0, rgy = 0, rgz = 0;
  if (!readRaw(rax, ray, raz, rgx, rgy, rgz)) {
    consecutiveFails_++;
    if (consecutiveFails_ >= IMU_FAIL_THRESHOLD) {
      healthy_ = false;
    }
    return false;
  }

  consecutiveFails_ = 0;
  healthy_ = true;

  const float ax = static_cast<float>(rax) / ACCEL_LSB_PER_G;
  const float ay = static_cast<float>(ray) / ACCEL_LSB_PER_G;
  const float az = static_cast<float>(raz) / ACCEL_LSB_PER_G;

  const float gx = (static_cast<float>(rgx) / GYRO_LSB_PER_DPS) - cfg.gyroOffsetX;
  const float gy = (static_cast<float>(rgy) / GYRO_LSB_PER_DPS) - cfg.gyroOffsetY;
  const float gz = (static_cast<float>(rgz) / GYRO_LSB_PER_DPS) - cfg.gyroOffsetZ;

  float accelAngle = 0.0f;
  float pitchRate = 0.0f;
  float yawRate = 0.0f;
  computeAxisSignals(ax, ay, az, gx, gy, gz, cfg, accelAngle, pitchRate, yawRate);

  if (!filterSeeded_) {
    kalman_.reset(accelAngle);
    filterSeeded_ = true;
  }

  pitchDeg_ = kalman_.update(accelAngle, pitchRate, dt,
                             cfg.kalmanQAngle, cfg.kalmanQBias, cfg.kalmanRMeasure);
  pitchRateDps_ = pitchRate;
  yawRateDps_ = yawRate;
  return true;
}

bool MPU6050Driver::calibrateGyro(uint16_t samples, float& outOx, float& outOy, float& outOz) {
  if (samples == 0) return false;
  double sumX = 0.0;
  double sumY = 0.0;
  double sumZ = 0.0;
  uint16_t valid = 0;

  for (uint16_t i = 0; i < samples; ++i) {
    int16_t ax, ay, az, gx, gy, gz;
    if (readRaw(ax, ay, az, gx, gy, gz)) {
      sumX += static_cast<double>(gx) / GYRO_LSB_PER_DPS;
      sumY += static_cast<double>(gy) / GYRO_LSB_PER_DPS;
      sumZ += static_cast<double>(gz) / GYRO_LSB_PER_DPS;
      valid++;
    }
    vTaskDelay(pdMS_TO_TICKS(3));
  }

  if (valid < samples / 2) {
    return false;
  }

  outOx = static_cast<float>(sumX / valid);
  outOy = static_cast<float>(sumY / valid);
  outOz = static_cast<float>(sumZ / valid);
  filterSeeded_ = false;
  return true;
}

void MPU6050Driver::resetFilter() {
  filterSeeded_ = false;
}
