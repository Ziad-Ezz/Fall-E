#include "storage_manager.h"

#include <Arduino.h>
#include <Preferences.h>
#include <string.h>
#include "config.h"

bool StorageManager::load(RobotConfig& cfg) {
  Preferences prefs;
  if (!prefs.begin(NVS_NAMESPACE, true)) {
    cfg = RobotConfig::defaults();
    Serial.println("[Storage] NVS open failed; using defaults");
    return false;
  }

  const uint32_t magic = prefs.getUInt("magic", 0);
  if (magic != CONFIG_MAGIC) {
    prefs.end();
    cfg = RobotConfig::defaults();
    Serial.println("[Storage] No saved config found; using defaults");
    return false;
  }

  RobotConfig tmp = RobotConfig::defaults();
  const size_t readLen = prefs.getBytes("cfg", &tmp, sizeof(RobotConfig));
  prefs.end();

  if (readLen != sizeof(RobotConfig)) {
    cfg = RobotConfig::defaults();
    Serial.println("[Storage] Config size mismatch; using defaults");
    return false;
  }

  // Ensure null termination for strings
  tmp.wifiSsid[sizeof(tmp.wifiSsid) - 1] = '\0';
  tmp.wifiPass[sizeof(tmp.wifiPass) - 1] = '\0';

  cfg = tmp;
  Serial.println("[Storage] Loaded config from NVS flash");
  return true;
}

bool StorageManager::save(const RobotConfig& cfg) {
  Preferences prefs;
  if (!prefs.begin(NVS_NAMESPACE, false)) {
    Serial.println("[Storage] Failed to open NVS for writing");
    return false;
  }

  const size_t written = prefs.putBytes("cfg", &cfg, sizeof(RobotConfig));
  const size_t magicWritten = prefs.putUInt("magic", CONFIG_MAGIC);
  prefs.end();

  const bool ok = (written == sizeof(RobotConfig)) && (magicWritten > 0);
  Serial.println(ok ? "[Storage] Saved config to NVS flash"
                    : "[Storage] Failed to save config to NVS flash");
  return ok;
}

void StorageManager::resetDefaults(RobotConfig& cfg, bool keepCalibration) {
  const float oldOffset = cfg.angleOffset;
  const float oldGx = cfg.gyroOffsetX;
  const float oldGy = cfg.gyroOffsetY;
  const float oldGz = cfg.gyroOffsetZ;
  char oldSsid[sizeof(cfg.wifiSsid)];
  char oldPass[sizeof(cfg.wifiPass)];
  strncpy(oldSsid, cfg.wifiSsid, sizeof(oldSsid));
  strncpy(oldPass, cfg.wifiPass, sizeof(oldPass));

  cfg = RobotConfig::defaults();

  if (keepCalibration) {
    cfg.angleOffset = oldOffset;
    cfg.gyroOffsetX = oldGx;
    cfg.gyroOffsetY = oldGy;
    cfg.gyroOffsetZ = oldGz;
    strncpy(cfg.wifiSsid, oldSsid, sizeof(cfg.wifiSsid) - 1);
    strncpy(cfg.wifiPass, oldPass, sizeof(cfg.wifiPass) - 1);
  }
}
