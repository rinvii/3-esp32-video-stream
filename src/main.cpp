#include <Arduino.h>
#include <WiFi.h>
#include <esp_camera.h>
#include <esp_http_server.h>
#include <soc/rtc_cntl_reg.h>
#include <soc/soc.h>

// WiFi
const char *ssid = "Hill";
const char *password = "***";

// Pins
#define PWDN_GPIO_NUM -1
...
#define PCLK_GPIO_NUM 22

#define PART_BOUNDARY "123456789000000000000987654321"
static const char *_STREAM_CONTENT_TYPE =
    "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char *_STREAM_BOUNDARY = "\r\n--" PART_BOUNDARY "\r\n";
static const char *_STREAM_PART =
    "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

// Globals
httpd_handle_t stream_httpd = NULL;
QueueHandle_t frameQueue = NULL;

// Producer (Core 1)
void captureTask(void *parameter) {
  while (true) {
    // Capture
    camera_fb_t *fb = esp_camera_fb_get();

    if (!fb) {
      vTaskDelay(100 / portTICK_PERIOD_MS);
      continue;
    }

    // Queue frame
    if (xQueueSend(frameQueue, &fb, 0) != pdTRUE) {
      esp_camera_fb_return(fb);
    }

    vTaskDelay(1);
  }
}

// Consumer (Core 0)
static esp_err_t stream_handler(httpd_req_t *req) {
  camera_fb_t *fb = NULL;
  esp_err_t res = ESP_OK;
  char part_buf[64];

  res = httpd_resp_set_type(req, _STREAM_CONTENT_TYPE);
  if (res != ESP_OK)
    return res;

  Serial.println("Stream starting...");

  while (true) {
    // Get frame
    if (xQueueReceive(frameQueue, &fb, 10000 / portTICK_PERIOD_MS) == pdTRUE) {

      // Send frame
      size_t hlen = snprintf(part_buf, 64, _STREAM_PART, fb->len);
      res = httpd_resp_send_chunk(req, _STREAM_BOUNDARY,
                                  strlen(_STREAM_BOUNDARY));
      if (res == ESP_OK)
        res = httpd_resp_send_chunk(req, part_buf, hlen);
      if (res == ESP_OK)
        res = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);

      // Return buffer
      esp_camera_fb_return(fb);
      fb = NULL;

    } else {
      Serial.println("Timeout");
    }

    if (res != ESP_OK) {
      Serial.println("Disconnected");
      break;
    }
  }
  return res;
}

void startCameraServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 80;

  // Optimizations
  config.stack_size = 8192;
  config.core_id = 0; 
  config.task_priority = 5;
  config.max_open_sockets = 1;

  httpd_uri_t index_uri = {.uri = "/",
                           .method = HTTP_GET,
                           .handler = stream_handler,
                           .user_ctx = NULL};

  if (httpd_start(&stream_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(stream_httpd, &index_uri);
  }
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
  Serial.begin(115200);

  // Queue
  frameQueue = xQueueCreate(1, sizeof(camera_fb_t *));

  // Init Camera
  camera_config_t config;
...
  config.pin_reset = RESET_GPIO_NUM;

  // Settings
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_CIF;
  config.jpeg_quality = 12;
  config.fb_count = 2;

  if (esp_camera_init(&config) != ESP_OK) {
    Serial.println("Camera Init Failed");
    return;
  }

  // Image Tweaks
  sensor_t *s = esp_camera_sensor_get();
  s->set_brightness(s, 1);
  s->set_saturation(s, 1);

  // WiFi
  WiFi.begin(ssid, password);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  WiFi.setSleep(false);

  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected");

  // Start server
  startCameraServer();

  // Start capture
  xTaskCreatePinnedToCore(captureTask,
                          "CaptureTask",
                          4096,
                          NULL,
                          10,
                          NULL,
                          1
  );

  Serial.print("Stream: http://");
  Serial.println(WiFi.localIP());
}

void loop() {
  vTaskDelete(NULL);
}