This project, **3-esp32-video-stream**, implements a high-performance MJPEG video streaming server on the **ESP32-S3**. It captures real-time video from an OV2640 camera module and serves it over a local web server using a producer-consumer architecture.

---

## 1. System Architecture & Workflow

The application leverages the ESP32's dual-core processor to maintain high frame rates while handling network traffic.

- **Dual-Core Orchestration:** 
  - **Core 1 (Producer):** Dedicated to high-speed camera frame capture.
  - **Core 0 (Consumer):** Manages the HTTP server and streams frame buffers to clients.
- **Buffer Management:** Uses a FreeRTOS queue (`frameQueue`) to safely pass frame pointers between cores with zero-copy efficiency.
- **Networking:** Optimized for low latency with maximum TX power and disabled WiFi sleep modes.

---

## 2. Core Logic (`src/main.cpp`)

### A. Producer (Capture Task)
The capture task continuously pulls frames from the camera hardware. If the queue is full (meaning the consumer is busy), it drops the current frame to ensure the stream remains "live" and doesn't lag.

### B. Consumer (Stream Handler)
The HTTP server implements the `multipart/x-mixed-replace` content type, which is the standard for MJPEG streams. It wraps each JPEG frame in the necessary boundary headers and sends it chunk-by-chunk.

---

## 3. Hardware & Platform Configuration (`platformio.ini`)

- **Board:** `esp32s3` (with PSRAM support).
- **Camera Settings:** Configured for CIF resolution (352x288) with JPEG quality tuned for a balance between clarity and frame rate.
- **Power Management:** Brown-out detection is disabled to prevent resets during the high current draw of the camera and WiFi radio.

---

## 4. Automation Commands

| Command           | Result                                                     |
| ----------------- | ---------------------------------------------------------- |
| `make all`        | Sync code -> Remote Build -> Pull Binaries -> Local Flash. |
| `make monitor`    | Opens the serial monitor to view the device IP address.    |
| `make clean`      | Cleans the build directory.                                |