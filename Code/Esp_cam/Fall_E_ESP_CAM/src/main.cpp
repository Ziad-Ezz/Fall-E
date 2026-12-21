#include <Arduino.h>
#include <WiFi.h>
#include "esp_camera.h"
#include "esp_http_server.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "camera_pins.h"
#include "config.h"

#define PART_BOUNDARY "123456789000000000000987654321"

static const char *STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char *STREAM_BOUNDARY = "\r\n--" PART_BOUNDARY "\r\n";
static const char *STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

static httpd_handle_t camera_httpd = nullptr;
static httpd_handle_t stream_httpd = nullptr;
static bool flash_enabled = false;

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>ESP32-CAM Test</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
      background: #121212;
      color: #f0f0f0;
      display: flex;
      flex-direction: column;
      align-items: center;
      min-height: 100vh;
      padding: 1.5rem;
    }
    h1 { font-size: 1.5rem; margin-bottom: 1rem; color: #ffffff; }
    .card {
      background: #1e1e1e;
      border: 1px solid #333;
      border-radius: 12px;
      padding: 1rem;
      max-width: 720px;
      width: 100%;
      box-shadow: 0 8px 24px rgba(0, 0, 0, 0.4);
      text-align: center;
    }
    .stream-wrap {
      background: #000;
      border-radius: 8px;
      overflow: hidden;
      margin-bottom: 1rem;
      min-height: 240px;
      display: flex;
      align-items: center;
      justify-content: center;
    }
    img { width: 100%; height: auto; display: block; }
    .controls {
      display: flex;
      flex-wrap: wrap;
      gap: 0.75rem;
      justify-content: center;
    }
    button, a.btn {
      background: #2563eb;
      color: #fff;
      border: none;
      border-radius: 8px;
      padding: 0.65rem 1.25rem;
      font-size: 0.95rem;
      font-weight: 500;
      cursor: pointer;
      text-decoration: none;
      transition: background 0.15s ease;
    }
    button:hover, a.btn:hover { background: #1d4ed8; }
    button.flash-on { background: #d97706; }
    button.flash-on:hover { background: #b45309; }
    .status {
      margin-top: 0.75rem;
      font-size: 0.85rem;
      color: #9ca3af;
    }
  </style>
</head>
<body>
  <h1>ESP32-CAM Hardware Test</h1>
  <div class="card">
    <div class="stream-wrap">
      <img id="stream" alt="Camera stream loading...">
    </div>
    <div class="controls">
      <a class="btn" href="/capture" target="_blank">Take Snapshot</a>
      <button id="flashBtn" type="button">Flash LED: OFF</button>
    </div>
    <div class="status" id="status">Connecting to stream...</div>
  </div>
  <script>
    const streamImg = document.getElementById('stream');
    const flashBtn = document.getElementById('flashBtn');
    const statusEl = document.getElementById('status');
    const streamUrl = 'http://' + window.location.hostname + ':81/stream';

    streamImg.onload = function() {
      statusEl.textContent = 'Stream active (' + streamUrl + ')';
    };
    streamImg.onerror = function() {
      statusEl.textContent = 'Failed to load stream from ' + streamUrl;
    };
    streamImg.src = streamUrl;

    flashBtn.addEventListener('click', function() {
      fetch('/flash')
        .then(function(res) { return res.text(); })
        .then(function(state) {
          const isOn = state.trim() === 'ON';
          flashBtn.textContent = 'Flash LED: ' + (isOn ? 'ON' : 'OFF');
          flashBtn.classList.toggle('flash-on', isOn);
        })
        .catch(function() {
          statusEl.textContent = 'Error toggling flash LED';
        });
    });
  </script>
</body>
</html>
)rawliteral";

static void setStatusLed(bool on) {
  // Onboard red status LED is active LOW
  digitalWrite(STATUS_LED_GPIO_NUM, on ? LOW : HIGH);
}

static void haltWithErrorBlink() {
  while (true) {
    setStatusLed(true);
    delay(100);
    setStatusLed(false);
    delay(100);
  }
}

static esp_err_t index_handler(httpd_req_t *req) {
  httpd_resp_set_type(req, "text/html");
  return httpd_resp_send(req, INDEX_HTML, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t flash_handler(httpd_req_t *req) {
  flash_enabled = !flash_enabled;
  digitalWrite(FLASH_LED_GPIO_NUM, flash_enabled ? HIGH : LOW);

  const char *state = flash_enabled ? "ON" : "OFF";
  Serial.printf("Flash LED toggled: %s\n", state);

  httpd_resp_set_type(req, "text/plain");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  return httpd_resp_send(req, state, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t capture_handler(httpd_req_t *req) {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }

  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=capture.jpg");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  esp_err_t res = ESP_OK;
  if (fb->format == PIXFORMAT_JPEG) {
    res = httpd_resp_send(req, reinterpret_cast<const char *>(fb->buf), fb->len);
  } else {
    uint8_t *jpg_buf = nullptr;
    size_t jpg_buf_len = 0;
    bool converted = frame2jpg(fb, 80, &jpg_buf, &jpg_buf_len);
    if (converted && jpg_buf) {
      res = httpd_resp_send(req, reinterpret_cast<const char *>(jpg_buf), jpg_buf_len);
      free(jpg_buf);
    } else {
      httpd_resp_send_500(req);
      res = ESP_FAIL;
    }
  }

  esp_camera_fb_return(fb);
  return res;
}

static esp_err_t stream_handler(httpd_req_t *req) {
  camera_fb_t *fb = nullptr;
  esp_err_t res = ESP_OK;
  size_t jpg_buf_len = 0;
  uint8_t *jpg_buf = nullptr;
  char part_buf[64];

  res = httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  if (res != ESP_OK) {
    return res;
  }
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  while (true) {
    fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Stream frame capture failed");
      res = ESP_FAIL;
      break;
    }

    bool converted = false;
    if (fb->format != PIXFORMAT_JPEG) {
      converted = frame2jpg(fb, 80, &jpg_buf, &jpg_buf_len);
      if (!converted) {
        Serial.println("JPEG compression failed");
        esp_camera_fb_return(fb);
        res = ESP_FAIL;
        break;
      }
    } else {
      jpg_buf_len = fb->len;
      jpg_buf = fb->buf;
    }

    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, STREAM_BOUNDARY, strlen(STREAM_BOUNDARY));
    }
    if (res == ESP_OK) {
      int hlen = snprintf(part_buf, sizeof(part_buf), STREAM_PART, static_cast<unsigned int>(jpg_buf_len));
      res = httpd_resp_send_chunk(req, part_buf, static_cast<size_t>(hlen));
    }
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, reinterpret_cast<const char *>(jpg_buf), jpg_buf_len);
    }

    if (converted && jpg_buf) {
      free(jpg_buf);
      jpg_buf = nullptr;
    }

    esp_camera_fb_return(fb);
    fb = nullptr;

    if (res != ESP_OK) {
      break;
    }
  }

  return res;
}

static void startCameraServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 80;

  httpd_uri_t index_uri = {};
  index_uri.uri = "/";
  index_uri.method = HTTP_GET;
  index_uri.handler = index_handler;
  index_uri.user_ctx = nullptr;

  httpd_uri_t capture_uri = {};
  capture_uri.uri = "/capture";
  capture_uri.method = HTTP_GET;
  capture_uri.handler = capture_handler;
  capture_uri.user_ctx = nullptr;

  httpd_uri_t flash_uri = {};
  flash_uri.uri = "/flash";
  flash_uri.method = HTTP_GET;
  flash_uri.handler = flash_handler;
  flash_uri.user_ctx = nullptr;

  httpd_uri_t stream_uri = {};
  stream_uri.uri = "/stream";
  stream_uri.method = HTTP_GET;
  stream_uri.handler = stream_handler;
  stream_uri.user_ctx = nullptr;

  Serial.printf("Starting web server on port %u...\n", static_cast<unsigned int>(config.server_port));
  if (httpd_start(&camera_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(camera_httpd, &index_uri);
    httpd_register_uri_handler(camera_httpd, &capture_uri);
    httpd_register_uri_handler(camera_httpd, &flash_uri);
  } else {
    Serial.println("ERROR: Failed to start main HTTP server");
  }

  httpd_config_t stream_config = HTTPD_DEFAULT_CONFIG();
  stream_config.server_port = 81;
  stream_config.ctrl_port += 1;

  Serial.printf("Starting stream server on port %u...\n", static_cast<unsigned int>(stream_config.server_port));
  if (httpd_start(&stream_httpd, &stream_config) == ESP_OK) {
    httpd_register_uri_handler(stream_httpd, &stream_uri);
  } else {
    Serial.println("ERROR: Failed to start stream HTTP server");
  }
}

static bool initCamera() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  if (psramFound()) {
    config.frame_size = FRAMESIZE_VGA;
    config.jpeg_quality = 12;
    config.fb_count = 2;
  } else {
    config.frame_size = FRAMESIZE_CIF;
    config.jpeg_quality = 15;
    config.fb_count = 1;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("ERROR: Camera init failed with error 0x%x\n", static_cast<unsigned int>(err));
    Serial.println("Check camera ribbon cable seating and ensure a stable 5V power supply.");
    return false;
  }

  sensor_t *s = esp_camera_sensor_get();
  if (s) {
    Serial.printf("Camera sensor detected! PID: 0x%02x\n", static_cast<unsigned int>(s->id.PID));
  } else {
    Serial.println("WARNING: Camera sensor handle is null.");
  }

  // Test one frame capture over Serial to confirm sensor output works even without Wi-Fi
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("ERROR: Test frame capture failed.");
    return false;
  }
  Serial.printf("Test frame captured OK: %ux%u, %u bytes\n",
                static_cast<unsigned int>(fb->width),
                static_cast<unsigned int>(fb->height),
                static_cast<unsigned int>(fb->len));
  esp_camera_fb_return(fb);
  return true;
}

static void initWiFi() {
#if WIFI_USE_AP
  WiFi.mode(WIFI_AP);
  bool started = WiFi.softAP(AP_SSID, AP_PASSWORD);
  if (started) {
    IPAddress ip = WiFi.softAPIP();
    Serial.println("Wi-Fi SoftAP started:");
    Serial.printf("  SSID:     %s\n", AP_SSID);
    Serial.printf("  Password: %s\n", AP_PASSWORD);
    Serial.print("  Open:     http://");
    Serial.println(ip);
  } else {
    Serial.println("ERROR: Failed to start Wi-Fi SoftAP.");
  }
#else
  WiFi.mode(WIFI_STA);
  WiFi.begin(STA_SSID, STA_PASSWORD);
  Serial.printf("Connecting to Wi-Fi SSID: %s", STA_SSID);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Wi-Fi connected! Open: http://");
  Serial.println(WiFi.localIP());
#endif
}

void setup() {
  // Disable brownout detector to avoid reset loops on weak USB-TTL supplies
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);

  pinMode(FLASH_LED_GPIO_NUM, OUTPUT);
  digitalWrite(FLASH_LED_GPIO_NUM, LOW);
  pinMode(STATUS_LED_GPIO_NUM, OUTPUT);
  setStatusLed(false);

  // Brief LED self-test: blink status LED twice and pulse flash LED once
  for (int i = 0; i < 2; i++) {
    setStatusLed(true);
    delay(150);
    setStatusLed(false);
    delay(150);
  }
  digitalWrite(FLASH_LED_GPIO_NUM, HIGH);
  delay(100);
  digitalWrite(FLASH_LED_GPIO_NUM, LOW);

  Serial.begin(SERIAL_BAUD);
  Serial.setDebugOutput(false);
  delay(200);

  Serial.println();
  Serial.println("================================");
  Serial.println("  ESP32-CAM Hardware Test Boot  ");
  Serial.println("================================");
  Serial.printf("Chip Model: %s\n", ESP.getChipModel());
  Serial.printf("CPU Freq:   %u MHz\n", static_cast<unsigned int>(ESP.getCpuFreqMHz()));

  if (psramFound()) {
    Serial.printf("PSRAM:      FOUND (total: %u bytes, free: %u bytes)\n",
                  static_cast<unsigned int>(ESP.getPsramSize()),
                  static_cast<unsigned int>(ESP.getFreePsram()));
  } else {
    Serial.println("PSRAM:      NOT FOUND (falling back to CIF, 1 frame buffer)");
  }

  if (!initCamera()) {
    Serial.println("Halting with fast status LED blink.");
    haltWithErrorBlink();
  }

  initWiFi();
  startCameraServer();
  Serial.println("Ready!");
}

void loop() {
  // Non-blocking heartbeat blink on status LED: 50ms ON every 2000ms
  static unsigned long lastToggle = 0;
  static bool ledState = false;
  unsigned long now = millis();
  unsigned long interval = ledState ? 50UL : 1950UL;

  if (now - lastToggle >= interval) {
    lastToggle = now;
    ledState = !ledState;
    setStatusLed(ledState);
  }

  delay(10);
}
