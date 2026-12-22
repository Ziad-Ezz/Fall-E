#include "web_dashboard.h"

#include <Arduino.h>
#include <Update.h>
#include <string.h>
#include "config.h"
#include "storage_manager.h"
#include "web_ui.h"

namespace {
void jsonEscapeCopy(char* dst, size_t dstSize, const char* src) {
  size_t j = 0;
  for (size_t i = 0; src[i] != '\0' && j + 2 < dstSize; ++i) {
    const char c = src[i];
    if (c == '"' || c == '\\') {
      dst[j++] = '\\';
      dst[j++] = c;
    } else if (static_cast<unsigned char>(c) >= 0x20) {
      dst[j++] = c;
    }
  }
  dst[j] = '\0';
}

bool parseBoolArg(const String& s) {
  return s == "1" || s == "true" || s == "on" || s == "yes";
}
}  // namespace

void WebDashboard::begin(BalanceController& ctrl, NetworkOTA& net) {
  ctrl_ = &ctrl;
  net_ = &net;

  registerRoutes();
  server_.begin();
  Serial.println("[Web] Dashboard HTTP server started on port 80");

  xTaskCreatePinnedToCore(
      taskEntry,
      "web_task",
      WEB_TASK_STACK,
      this,
      WEB_TASK_PRIORITY,
      &taskHandle_,
      WEB_TASK_CORE);
}

void WebDashboard::taskEntry(void* arg) {
  static_cast<WebDashboard*>(arg)->runLoop();
}

void WebDashboard::runLoop() {
  for (;;) {
    net_->handle();
    server_.handleClient();

    if (rebootAtMs_ != 0 && static_cast<int32_t>(millis() - rebootAtMs_) >= 0) {
      Serial.println("[Web] Executing scheduled reboot...");
      delay(50);
      ESP.restart();
    }

    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void WebDashboard::registerRoutes() {
  server_.on("/", HTTP_GET, [this]() { handleRoot(); });
  server_.on("/api/telemetry", HTTP_GET, [this]() { handleTelemetry(); });
  server_.on("/api/config", HTTP_GET, [this]() { handleGetConfig(); });
  server_.on("/api/config", HTTP_POST, [this]() { handlePostConfig(); });
  server_.on("/api/arm", HTTP_POST, [this]() { handleArm(); });
  server_.on("/api/drive", HTTP_POST, [this]() { handleDrive(); });
  server_.on("/api/calibrate", HTTP_POST, [this]() { handleCalibrate(); });
  server_.on("/api/zero", HTTP_POST, [this]() { handleZero(); });
  server_.on("/api/reset-encoders", HTTP_POST, [this]() { handleResetEncoders(); });
  server_.on("/api/motor-test", HTTP_POST, [this]() { handleMotorTest(); });
  server_.on("/api/save", HTTP_POST, [this]() { handleSave(); });
  server_.on("/api/load", HTTP_POST, [this]() { handleLoad(); });
  server_.on("/api/defaults", HTTP_POST, [this]() { handleDefaults(); });
  server_.on("/api/wifi", HTTP_POST, [this]() { handleWifi(); });
  server_.on("/api/reboot", HTTP_POST, [this]() { handleReboot(); });
  server_.on(
      "/api/ota", HTTP_POST,
      [this]() { handleOtaComplete(); },
      [this]() { handleOtaUpload(); });

  server_.onNotFound([this]() {
    server_.send(404, "application/json", "{\"ok\":false,\"msg\":\"not_found\"}");
  });
}

void WebDashboard::sendOk(const char* msg) {
  char buf[128];
  snprintf(buf, sizeof(buf), "{\"ok\":true,\"msg\":\"%s\"}", msg);
  server_.send(200, "application/json", buf);
}

void WebDashboard::sendErr(int code, const char* msg) {
  char buf[160];
  char esc[96];
  jsonEscapeCopy(esc, sizeof(esc), msg);
  snprintf(buf, sizeof(buf), "{\"ok\":false,\"msg\":\"%s\"}", esc);
  server_.send(code, "application/json", buf);
}

void WebDashboard::sendJsonConfig(const RobotConfig& c) {
  char escSsid[80];
  jsonEscapeCopy(escSsid, sizeof(escSsid), c.wifiSsid);

  char buf[768];
  snprintf(
      buf, sizeof(buf),
      "{\"angleKp\":%.4f,\"angleKi\":%.4f,\"angleKd\":%.4f,\"angleIMax\":%.2f,\"angleOffset\":%.3f,"
      "\"velEnabled\":%s,\"velKp\":%.4f,\"velKi\":%.4f,\"velKd\":%.4f,\"velIMax\":%.2f,\"maxTiltCmd\":%.2f,"
      "\"yawKd\":%.4f,\"maxDriveRpm\":%.1f,\"maxTurnPwm\":%.1f,"
      "\"leftDeadzone\":%d,\"rightDeadzone\":%d,\"maxPwm\":%d,"
      "\"invertLeftMotor\":%s,\"invertRightMotor\":%s,"
      "\"pitchAxis\":%u,\"invertPitch\":%s,\"invertLeftEncoder\":%s,\"invertRightEncoder\":%s,"
      "\"encoderCpr\":%.2f,\"maxFallAngle\":%.1f,\"autoRearm\":%s,"
      "\"gyroOffsetX\":%.3f,\"gyroOffsetY\":%.3f,\"gyroOffsetZ\":%.3f,"
      "\"wifiSsid\":\"%s\",\"ip\":\"%s\",\"mode\":\"%s\"}",
      c.angleKp, c.angleKi, c.angleKd, c.angleIMax, c.angleOffset,
      c.velEnabled ? "true" : "false",
      c.velKp, c.velKi, c.velKd, c.velIMax, c.maxTiltCmd,
      c.yawKd, c.maxDriveRpm, c.maxTurnPwm,
      static_cast<int>(c.leftDeadzone), static_cast<int>(c.rightDeadzone), static_cast<int>(c.maxPwm),
      c.invertLeftMotor ? "true" : "false", c.invertRightMotor ? "true" : "false",
      static_cast<unsigned int>(c.pitchAxis),
      c.invertPitch ? "true" : "false",
      c.invertLeftEncoder ? "true" : "false",
      c.invertRightEncoder ? "true" : "false",
      c.encoderCpr, c.maxFallAngle, c.autoRearm ? "true" : "false",
      c.gyroOffsetX, c.gyroOffsetY, c.gyroOffsetZ,
      escSsid, net_->ipString(), net_->modeString());
  server_.send(200, "application/json", buf);
}

void WebDashboard::handleRoot() {
  server_.send_P(200, "text/html", WEB_UI_HTML);
}

void WebDashboard::handleTelemetry() {
  const RobotTelemetry t = ctrl_->getTelemetry();
  char buf[384];
  snprintf(
      buf, sizeof(buf),
      "{\"pitch\":%.2f,\"target\":%.2f,\"rate\":%.2f,\"yawRate\":%.2f,"
      "\"lPwm\":%d,\"rPwm\":%d,\"lRpm\":%.1f,\"rRpm\":%.1f,\"vel\":%.3f,"
      "\"lTicks\":%ld,\"rTicks\":%ld,\"hz\":%.1f,\"state\":\"%s\","
      "\"imuOk\":%s,\"imuInt\":%lu,\"heap\":%lu,\"up\":%lu,\"ip\":\"%s\",\"mode\":\"%s\"}",
      t.pitchDeg, t.targetAngleDeg, t.pitchRateDps, t.yawRateDps,
      static_cast<int>(t.leftPwm), static_cast<int>(t.rightPwm),
      t.leftRpm, t.rightRpm, t.linearVelMs,
      static_cast<long>(t.leftTicks), static_cast<long>(t.rightTicks),
      t.loopHz, robotStateToString(t.state),
      t.imuOk ? "true" : "false",
      static_cast<unsigned long>(t.imuIntCount),
      static_cast<unsigned long>(t.freeHeap),
      static_cast<unsigned long>(t.uptimeMs),
      net_->ipString(), net_->modeString());
  server_.sendHeader("Cache-Control", "no-store");
  server_.send(200, "application/json", buf);
}

void WebDashboard::handleGetConfig() {
  sendJsonConfig(ctrl_->getConfig());
}

void WebDashboard::handlePostConfig() {
  RobotConfig c = ctrl_->getConfig();

  if (server_.hasArg("angleKp")) c.angleKp = constrain(server_.arg("angleKp").toFloat(), 0.0f, 120.0f);
  if (server_.hasArg("angleKi")) c.angleKi = constrain(server_.arg("angleKi").toFloat(), 0.0f, 200.0f);
  if (server_.hasArg("angleKd")) c.angleKd = constrain(server_.arg("angleKd").toFloat(), 0.0f, 15.0f);
  if (server_.hasArg("angleIMax")) c.angleIMax = constrain(server_.arg("angleIMax").toFloat(), 0.0f, 255.0f);
  if (server_.hasArg("angleOffset")) c.angleOffset = constrain(server_.arg("angleOffset").toFloat(), -20.0f, 20.0f);

  if (server_.hasArg("velEnabled")) c.velEnabled = parseBoolArg(server_.arg("velEnabled"));
  if (server_.hasArg("velKp")) c.velKp = constrain(server_.arg("velKp").toFloat(), 0.0f, 5.0f);
  if (server_.hasArg("velKi")) c.velKi = constrain(server_.arg("velKi").toFloat(), 0.0f, 5.0f);
  if (server_.hasArg("velKd")) c.velKd = constrain(server_.arg("velKd").toFloat(), 0.0f, 5.0f);
  if (server_.hasArg("velIMax")) c.velIMax = constrain(server_.arg("velIMax").toFloat(), 0.0f, 20.0f);
  if (server_.hasArg("maxTiltCmd")) c.maxTiltCmd = constrain(server_.arg("maxTiltCmd").toFloat(), 1.0f, 20.0f);

  if (server_.hasArg("yawKd")) c.yawKd = constrain(server_.arg("yawKd").toFloat(), 0.0f, 10.0f);
  if (server_.hasArg("maxDriveRpm")) c.maxDriveRpm = constrain(server_.arg("maxDriveRpm").toFloat(), 10.0f, 250.0f);
  if (server_.hasArg("maxTurnPwm")) c.maxTurnPwm = constrain(server_.arg("maxTurnPwm").toFloat(), 10.0f, 200.0f);

  if (server_.hasArg("leftDeadzone")) c.leftDeadzone = static_cast<int16_t>(constrain(server_.arg("leftDeadzone").toInt(), 0, 150));
  if (server_.hasArg("rightDeadzone")) c.rightDeadzone = static_cast<int16_t>(constrain(server_.arg("rightDeadzone").toInt(), 0, 150));
  if (server_.hasArg("maxPwm")) c.maxPwm = static_cast<int16_t>(constrain(server_.arg("maxPwm").toInt(), 50, 255));
  if (server_.hasArg("invertLeftMotor")) c.invertLeftMotor = parseBoolArg(server_.arg("invertLeftMotor"));
  if (server_.hasArg("invertRightMotor")) c.invertRightMotor = parseBoolArg(server_.arg("invertRightMotor"));

  if (server_.hasArg("pitchAxis")) c.pitchAxis = static_cast<uint8_t>(constrain(server_.arg("pitchAxis").toInt(), 0, 3));
  if (server_.hasArg("invertPitch")) c.invertPitch = parseBoolArg(server_.arg("invertPitch"));
  if (server_.hasArg("invertLeftEncoder")) c.invertLeftEncoder = parseBoolArg(server_.arg("invertLeftEncoder"));
  if (server_.hasArg("invertRightEncoder")) c.invertRightEncoder = parseBoolArg(server_.arg("invertRightEncoder"));
  if (server_.hasArg("encoderCpr")) c.encoderCpr = constrain(server_.arg("encoderCpr").toFloat(), 10.0f, 10000.0f);

  if (server_.hasArg("maxFallAngle")) c.maxFallAngle = constrain(server_.arg("maxFallAngle").toFloat(), 15.0f, 75.0f);
  if (server_.hasArg("autoRearm")) c.autoRearm = parseBoolArg(server_.arg("autoRearm"));

  ctrl_->setConfig(c);
  sendJsonConfig(c);
}

void WebDashboard::handleArm() {
  if (!server_.hasArg("armed")) {
    sendErr(400, "missing armed param");
    return;
  }
  const bool armed = parseBoolArg(server_.arg("armed"));
  ctrl_->setArmed(armed);
  sendOk(armed ? "armed" : "disarmed");
}

void WebDashboard::handleDrive() {
  const float speed = server_.hasArg("speed") ? server_.arg("speed").toFloat() : 0.0f;
  const float turn = server_.hasArg("turn") ? server_.arg("turn").toFloat() : 0.0f;
  ctrl_->setDriveCommand(speed, turn);
  sendOk("drive");
}

void WebDashboard::handleCalibrate() {
  ctrl_->requestCalibration();
  sendOk("calibrating");
}

void WebDashboard::handleZero() {
  ctrl_->setZeroBalancePoint();
  sendOk("zero_requested");
}

void WebDashboard::handleResetEncoders() {
  ctrl_->requestEncoderReset();
  sendOk("encoders_reset");
}

void WebDashboard::handleMotorTest() {
  const RobotTelemetry t = ctrl_->getTelemetry();
  if (t.state != RobotState::DISARMED) {
    sendErr(409, "Disarm robot before running motor test");
    return;
  }
  const int side = server_.hasArg("side") ? server_.arg("side").toInt() : 0;
  const int pwm = server_.hasArg("pwm") ? server_.arg("pwm").toInt() : 0;
  ctrl_->requestMotorTest(side, pwm);
  sendOk("motor_test");
}

void WebDashboard::handleSave() {
  const RobotConfig c = ctrl_->getConfig();
  if (StorageManager::save(c)) {
    sendOk("saved");
  } else {
    sendErr(500, "Failed to save config to NVS");
  }
}

void WebDashboard::handleLoad() {
  RobotConfig c = ctrl_->getConfig();
  if (StorageManager::load(c)) {
    ctrl_->setConfig(c);
    sendJsonConfig(c);
  } else {
    sendErr(404, "No saved config in NVS");
  }
}

void WebDashboard::handleDefaults() {
  RobotConfig c = ctrl_->getConfig();
  const bool keepCal = server_.hasArg("keepCal") ? parseBoolArg(server_.arg("keepCal")) : true;
  StorageManager::resetDefaults(c, keepCal);
  ctrl_->setConfig(c);
  sendJsonConfig(c);
}

void WebDashboard::handleWifi() {
  RobotConfig c = ctrl_->getConfig();
  if (server_.hasArg("ssid")) {
    const String s = server_.arg("ssid");
    strncpy(c.wifiSsid, s.c_str(), sizeof(c.wifiSsid) - 1);
    c.wifiSsid[sizeof(c.wifiSsid) - 1] = '\0';
  }
  if (server_.hasArg("pass")) {
    const String p = server_.arg("pass");
    strncpy(c.wifiPass, p.c_str(), sizeof(c.wifiPass) - 1);
    c.wifiPass[sizeof(c.wifiPass) - 1] = '\0';
  }
  ctrl_->setConfig(c);
  StorageManager::save(c);
  sendOk("wifi_saved_reboot_to_apply");
}

void WebDashboard::handleReboot() {
  ctrl_->forceDisarmForOta();
  rebootAtMs_ = millis() + 400;
  sendOk("rebooting");
}

void WebDashboard::handleOtaComplete() {
  if (otaSuccess_) {
    sendOk("ota_success_rebooting");
    rebootAtMs_ = millis() + 500;
  } else {
    sendErr(500, otaError_[0] ? otaError_ : "OTA failed");
  }
  otaInProgress_ = false;
}

void WebDashboard::handleOtaUpload() {
  HTTPUpload& upload = server_.upload();
  if (upload.status == UPLOAD_FILE_START) {
    ctrl_->forceDisarmForOta();
    otaSuccess_ = false;
    otaInProgress_ = true;
    otaError_[0] = '\0';
    Serial.printf("[WebOTA] Start upload: %s\n", upload.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      snprintf(otaError_, sizeof(otaError_), "Update.begin failed: %s", Update.errorString());
      Serial.println(otaError_);
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (otaError_[0] == '\0') {
      if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
        snprintf(otaError_, sizeof(otaError_), "Update.write failed: %s", Update.errorString());
        Serial.println(otaError_);
      }
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (otaError_[0] == '\0') {
      if (Update.end(true)) {
        otaSuccess_ = true;
        Serial.printf("[WebOTA] Success: %u bytes written\n", static_cast<unsigned int>(upload.totalSize));
      } else {
        snprintf(otaError_, sizeof(otaError_), "Update.end failed: %s", Update.errorString());
        Serial.println(otaError_);
      }
    } else {
      Update.abort();
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    snprintf(otaError_, sizeof(otaError_), "Upload aborted");
    otaInProgress_ = false;
  }
}
