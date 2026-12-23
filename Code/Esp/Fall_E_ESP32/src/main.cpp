#include <Arduino.h>
#include "balance_controller.h"
#include "config.h"
#include "network_ota.h"
#include "storage_manager.h"
#include "types.h"
#include "web_dashboard.h"

namespace {
BalanceController gBalance;
NetworkOTA gNetwork;
WebDashboard gDashboard;

void printBanner() {
  Serial.println();
  Serial.println("===================================================");
  Serial.println("  Fall-E Self-Balancing Robot Firmware (ESP32)");
  Serial.println("===================================================");
  Serial.printf("  MPU6050 I2C : SDA=%d  SCL=%d  INT=%d\n",
                PIN_MPU_SDA, PIN_MPU_SCL, PIN_MPU_INT);
  Serial.printf("  Left Motor  : ENA=%d  IN1=%d  IN2=%d\n",
                PIN_MOTOR_L_ENA, PIN_MOTOR_L_IN1, PIN_MOTOR_L_IN2);
  Serial.printf("  Right Motor : ENB=%d  IN3=%d  IN4=%d\n",
                PIN_MOTOR_R_ENB, PIN_MOTOR_R_IN3, PIN_MOTOR_R_IN4);
  Serial.printf("  Left Enc    : A=%d    B=%d\n", PIN_ENC_L_A, PIN_ENC_L_B);
  Serial.printf("  Right Enc   : A=%d    B=%d\n", PIN_ENC_R_A, PIN_ENC_R_B);
  Serial.printf("  Control Loop: %lu Hz (Core %d) | Web/OTA (Core %d)\n",
                static_cast<unsigned long>(CONTROL_LOOP_HZ),
                static_cast<int>(BALANCE_TASK_CORE),
                static_cast<int>(WEB_TASK_CORE));
  Serial.println("===================================================");
}
}  // namespace

void setup() {
  btStop();
  Serial.begin(115200);
  delay(200);
  printBanner();

  RobotConfig cfg = RobotConfig::defaults();
  StorageManager::load(cfg);

  gBalance.begin(cfg);
  gNetwork.begin(cfg, gBalance);
  gDashboard.begin(gBalance, gNetwork);

  Serial.printf("[System] Ready! Open http://%s or http://%s.local\n",
                gNetwork.ipString(), MDNS_HOSTNAME);
}

void loop() {
  // Real-time balance loop runs on Core 1; Web/OTA runs on Core 0.
  vTaskDelay(pdMS_TO_TICKS(1000));
}
