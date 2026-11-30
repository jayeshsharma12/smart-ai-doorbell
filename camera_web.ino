#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include "esp_http_server.h"

// Wi-Fi details
const char* ssid = "Mercury";
const char* password = "Cmr1t#2026";

// AI Thinker ESP32-CAM pin configuration
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5

#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

WebServer server(80);
httpd_handle_t streamServer = NULL;

volatile bool visitorDetected = false;
unsigned long alertTime = 0;

// Website displayed on the camera IP
const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<title>Smart AI Doorbell</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
body {
  font-family: Arial;
  text-align: center;
  background: #edf2f7;
}
h1 { color: #183b56; }
img {
  width: 95%;
  max-width: 650px;
  border-radius: 12px;
}
#alert {
  padding: 15px;
  margin: 15px;
  border-radius: 10px;
  background: #dbeafe;
}
</style>
</head>
<body>

<h1>Smart AI Doorbell</h1>

<div id="alert">Waiting for visitor...</div>

<h3>Live Camera</h3>
<img id="camera">

<script>
const host = location.hostname;
document.getElementById("camera").src =
  "http://" + host + ":81/stream";

async function checkVisitor() {
  try {
    const response = await fetch("/status");
    const data = await response.json();

    document.getElementById("alert").innerText =
      data.visitor
      ? "Visitor detected! Someone pressed your doorbell."
      : "Waiting for visitor...";
  } catch(e) {
    document.getElementById("alert").innerText =
      "Camera connection unavailable";
  }
}

setInterval(checkVisitor, 1000);
checkVisitor();
</script>
</body>
</html>
)rawliteral";

// MJPEG streaming handler
static esp_err_t streamHandler(httpd_req_t *req) {

  camera_fb_t *fb = NULL;
  char part[64];

  static const char* boundary = "\r\n--frame\r\n";
  static const char* contentType =
    "multipart/x-mixed-replace;boundary=frame";

  esp_err_t res = httpd_resp_set_type(req, contentType);

  if (res != ESP_OK) return res;

  while (true) {

    fb = esp_camera_fb_get();

    if (!fb) {
      return ESP_FAIL;
    }

    res = httpd_resp_send_chunk(
      req, boundary, strlen(boundary)
    );

    if (res == ESP_OK) {
      size_t len = snprintf(
        part, sizeof(part),
        "Content-Type: image/jpeg\r\n"
        "Content-Length: %u\r\n\r\n",
        (unsigned int)fb->len
      );

      res = httpd_resp_send_chunk(req, part, len);
    }

    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(
        req, (const char*)fb->buf, fb->len
      );
    }

    esp_camera_fb_return(fb);
    fb = NULL;

    if (res != ESP_OK) break;
  }

  return res;
}

// Start streaming server
void startCameraStream() {

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();

  config.server_port = 81;
  config.ctrl_port = 32769;

  httpd_uri_t streamUri = {
    .uri = "/stream",
    .method = HTTP_GET,
    .handler = streamHandler,
    .user_ctx = NULL
  };

  if (httpd_start(&streamServer, &config) == ESP_OK) {
    httpd_register_uri_handler(streamServer, &streamUri);
  }
}

void setup() {

  Serial.begin(115200);

  // Camera configuration
  camera_config_t config;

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
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.grab_mode = CAMERA_GRAB_LATEST;
  } else {
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 15;
    config.fb_count = 1;
  }

  // Initialize camera
  esp_err_t err = esp_camera_init(&config);

  if (err != ESP_OK) {
    Serial.printf("Camera error: 0x%x\n", err);
    return;
  }

  sensor_t *sensor = esp_camera_sensor_get();

  if (sensor && sensor->id.PID == OV3660_PID) {
    sensor->set_vflip(sensor, 1);
    sensor->set_brightness(sensor, 1);
    sensor->set_saturation(sensor, -2);
  }

  // Connect Wi-Fi
  WiFi.begin(ssid, password);
  WiFi.setSleep(false);

  Serial.print("Connecting Wi-Fi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWi-Fi connected!");

  Serial.print("Camera IP: ");
  Serial.println(WiFi.localIP());

  // Website routes
  server.on("/", []() {
    server.send_P(200, "text/html", webpage);
  });

  server.on("/doorbell", HTTP_GET, []() {
    visitorDetected = true;
    alertTime = millis();

    server.send(200, "text/plain", "Visitor detected");
  });

  server.on("/status", HTTP_GET, []() {
    if (millis() - alertTime > 30000) {
      visitorDetected = false;
    }

    String json = "{\"visitor\":";
    json += visitorDetected ? "true" : "false";
    json += "}";

    server.send(200, "application/json", json);
  });

  server.begin();

  startCameraStream();

  Serial.println("Smart Doorbell Ready!");
}

void loop() {
  server.handleClient();
  delay(2);
}