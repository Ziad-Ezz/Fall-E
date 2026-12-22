#pragma once

#include <WebServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "balance_controller.h"
#include "network_ota.h"

class WebDashboard {
 public:
  void begin(BalanceController& ctrl, NetworkOTA& net);

 private:
  static void taskEntry(void* arg);
  void runLoop();
  void registerRoutes();

  void handleRoot();
  void handleTelemetry();
  void handleGetConfig();
  void handlePostConfig();
  void handleArm();
  void handleDrive();
  void handleCalibrate();
  void handleZero();
  void handleResetEncoders();
  void handleMotorTest();
  void handleSave();
  void handleLoad();
  void handleDefaults();
  void handleWifi();
  void handleReboot();
  void handleOtaComplete();
  void handleOtaUpload();

  void sendJsonConfig(const RobotConfig& cfg);
  void sendOk(const char* msg = "ok");
  void sendErr(int code, const char* msg);

  WebServer server_{80};
  BalanceController* ctrl_ = nullptr;
  NetworkOTA* net_ = nullptr;
  TaskHandle_t taskHandle_ = nullptr;

  bool otaSuccess_ = false;
  bool otaInProgress_ = false;
  char otaError_[64] = "";
  uint32_t rebootAtMs_ = 0;
};
