#include "network_ota.h"

#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <string.h>
#include "config.h"

void NetworkOTA::begin(const RobotConfig& cfg, BalanceController& ctrl) {
  WiFi.setSleep(false);
  WiFi.setHostname(MDNS_HOSTNAME);

  bool connectedSta = false;
  if (cfg.wifiSsid[0] != '\0') {
    Serial.printf("[WiFi] Connecting to STA '%s' ...\n", cfg.wifiSsid);
    WiFi.mode(WIFI_STA);
    WiFi.setTxPower(WIFI_POWER_11dBm);
    WiFi.begin(cfg.wifiSsid, cfg.wifiPass);

    const uint32_t startMs = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - startMs) < WIFI_STA_TIMEOUT_MS) {
      delay(200);
      Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
      connectedSta = true;
      isApMode_ = false;
      const IPAddress ip = WiFi.localIP();
      snprintf(ipBuf_, sizeof(ipBuf_), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
      Serial.printf("[WiFi] STA connected! IP: http://%s (or http://%s.local)\n",
                    ipBuf_, MDNS_HOSTNAME);
    } else {
      Serial.println("[WiFi] STA failed, falling back to AP mode.");
      WiFi.disconnect(true);
      delay(100);
    }
  }

  if (!connectedSta) {
    startApMode();
  }

  startMdnsAndOta(ctrl);
}

void NetworkOTA::startApMode() {
  WiFi.mode(WIFI_AP);
  WiFi.setTxPower(WIFI_POWER_11dBm);
  WiFi.softAP(DEFAULT_AP_SSID, DEFAULT_AP_PASS);
  isApMode_ = true;
  const IPAddress ip = WiFi.softAPIP();
  snprintf(ipBuf_, sizeof(ipBuf_), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
  Serial.printf("[WiFi] AP started: SSID='%s' PASS='%s' URL=http://%s\n",
                DEFAULT_AP_SSID, DEFAULT_AP_PASS, ipBuf_);
}

void NetworkOTA::startMdnsAndOta(BalanceController& ctrl) {
  if (MDNS.begin(MDNS_HOSTNAME)) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("[mDNS] http://%s.local ready\n", MDNS_HOSTNAME);
  } else {
    Serial.println("[mDNS] Failed to start mDNS responder");
  }

  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.onStart([&ctrl]() {
    ctrl.forceDisarmForOta();
    Serial.println("[OTA] ArduinoOTA update starting — motors locked & stopped");
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\n[OTA] Update complete. Rebooting...");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    if (total > 0) {
      static uint8_t lastPct = 255;
      const uint8_t pct = static_cast<uint8_t>((progress * 100U) / total);
      if (pct != lastPct && (pct % 10 == 0)) {
        lastPct = pct;
        Serial.printf("[OTA] Progress: %u%%\n", pct);
      }
    }
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("[OTA] Error[%u]\n", static_cast<unsigned int>(error));
  });
  ArduinoOTA.begin();
  Serial.printf("[OTA] ArduinoOTA ready (host: %s.local)\n", OTA_HOSTNAME);
}

void NetworkOTA::handle() {
  ArduinoOTA.handle();
}
