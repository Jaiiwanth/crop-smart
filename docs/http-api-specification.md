# CROP SMART — ESP32 HTTP REST API Specification

This document defines the direct HTTP local-network communication protocol, JSON schemas, and data integrity contract for the **CROP SMART AI-Powered Smart Agriculture System**.

---

## 1. System Architecture

```text
  [DHT11 Sensor (GPIO 4)] ────┐
                              ├─► [ESP32 DevKit V1] ───(Standalone SoftAP: "soil")───► [Client Web Browser]
  [Capacitive Soil (GPIO 34)] ┘   - Port 80 WebServer                                  - Mobile phone / Laptop
                                  - SoftAP IP: http://192.168.4.1                      - GET / (Serves Dashboard)
                                  - On-Device Decision Tree Engine                     - GET /api/readings
                                  - 100% Offline (No Cloud / No LLM)                  - POST /api/predict
                                                                                       - GET /api/model
                                                                                       - POST /api/led
```

- **ESP32 MCU**: Operates in standalone Wi-Fi Access Point mode (`WiFi.mode(WIFI_AP)`) broadcasting SSID **`soil`** with WPA2 passphrase **`12345678`** at static IP **`192.168.4.1`**.
- **Internal Web Server**: Runs an event-driven HTTP server on standard **Port 80** using `<WebServer.h>`.
- **Embedded Decision Tree Engine**: Executes 75-node machine learning inference directly inside ESP32 flash memory in $< 1\,\mu\text{s}$ with **0 bytes of heap RAM**.
- **Zero Cloud Dependency**: Operates in complete isolation in remote agricultural fields without cellular data, routers, external servers, or internet connectivity.

---

## 2. Sensor Integrity & Input Protocol

The ESP32 hardware platform physically measures:
- **Temperature & Humidity**: Measured directly via DHT11 on `GPIO 4`.
- **Soil Moisture**: Measured via Capacitive Probe on `GPIO 34` (ADC1 Channel 6, 12-bit ADC).

### Missing Dataset Features & Input Management Rules:
1. **No Data Fabrication**: The ESP32 does not possess physical sensors for Nitrogen ($N$), Phosphorus ($P$), Potassium ($K$), Soil pH ($pH$), or Rainfall. The system **never fabricates or guesses** these values.
2. **No False Substitutions**: Capacitive soil moisture is **never substituted for rainfall** (soil moisture represents water retention in the root zone; rainfall represents precipitation volume in mm).
3. **Strict Validation Barrier**: The inference engine rejects execution with HTTP `400 Bad Request` if any of the seven required features ($N, P, K, \text{temp}, \text{hum}, \text{ph}, \text{rainfall}$) is missing or non-numeric (`NaN`).
4. **Source Attribution**: The dashboard explicitly tags input values as either `[ESP32 SENSOR]` or `[MANUAL ENTRY]`.
5. **Out-of-Bounds Warnings**: If an entered value exceeds empirical dataset boundaries, a warning is returned, alerting the agronomist that the prediction may be unreliable.

---

## 3. API Endpoints

### 3.1. Web Dashboard Delivery (`GET /`)
- **Method**: `GET`
- **Path**: `/`
- **Content-Type**: `text/html; charset=utf-8`
- **Description**: Serves the complete, self-contained single-page CROP SMART dashboard from ESP32 `PROGMEM` flash memory, containing all CSS styling, 8 navigation sections, SVG gauges, and JavaScript application logic.

---

### 3.2. Live Sensor Telemetry (`GET /api/readings`)
- **Method**: `GET`
- **Path**: `/api/readings`
- **Content-Type**: `application/json`
- **Recommended Polling Interval**: Every 2,000 ms (2 seconds).

#### Request Example
```http
GET /api/readings HTTP/1.1
Host: 192.168.4.1
```

#### Success Response Schema (200 OK)
```json
{
  "device_id": "CROP-SMART-ESP32",
  "temperature": 25.4,
  "humidity": 60.2,
  "soil_raw": 2150,
  "soil_moisture": 50.0,
  "wifi_status": "Access Point Active (192.168.4.1)",
  "wifi_connected": true,
  "ap_ssid": "soil",
  "connected_clients": 1,
  "uptime_seconds": 342,
  "sensor_availability": {
    "soil_moisture": true,
    "temperature": true,
    "humidity": true,
    "nitrogen": false,
    "phosphorus": false,
    "potassium": false,
    "ph": false,
    "rainfall": false
  },
  "last_reading_timestamp_ms": 342000
}
```

#### Field Specifications:
| Field | Type | Unit | Range / Constraints | Description |
| :--- | :--- | :--- | :--- | :--- |
| `device_id` | `string` | — | `"CROP-SMART-ESP32"` | Hardware identifier |
| `temperature` | `number \| null` | °C | `0.0` to `50.0` | DHT11 ambient temperature; returns `null` on hardware disconnect |
| `humidity` | `number \| null` | % RH | `20.0` to `90.0` | DHT11 ambient relative humidity; returns `null` on hardware disconnect |
| `soil_raw` | `integer` | ADC counts | `0` to `4095` | Raw 12-bit analog reading on GPIO 34 (ADC1_CH6) |
| `soil_moisture` | `number \| null` | % | `0.0` to `100.0` | Calibrated capacitive soil moisture percentage |
| `wifi_status` | `string` | — | Status text | AP link and IP status |
| `wifi_connected`| `boolean` | — | `true` \| `false` | True when AP radio is transmitting |
| `ap_ssid` | `string` | — | `"soil"` | Standalone Wi-Fi SSID |
| `connected_clients` | `integer` | — | $\ge 0$ | Number of client stations associated to ESP32 SoftAP |
| `uptime_seconds` | `integer` | s | $\ge 0$ | Total seconds elapsed since hardware boot |
| `sensor_availability` | `object` | — | Map of booleans | Explicit audit of physical sensors present vs missing |

---

### 3.3. On-Device Crop Recommendation Inference (`POST /api/predict`)
- **Method**: `POST` (also accepts `GET` with query parameters)
- **Path**: `/api/predict`
- **Content-Type**: `application/json` (or `application/x-www-form-urlencoded`)
- **Description**: Executes the on-device decision tree classification model directly on the ESP32 CPU using the provided seven environmental and soil features.

#### Request Schema
```json
{
  "N": 80.0,
  "P": 40.0,
  "K": 40.0,
  "temperature": 25.0,
  "humidity": 80.0,
  "ph": 6.5,
  "rainfall": 200.0
}
```

#### Success Response (200 OK)
```json
{
  "success": true,
  "status": "ok",
  "predicted_crop": "rice",
  "prediction_score": 1.0000,
  "score_type": "decision_tree_leaf_purity",
  "model_name": "CROP-SMART-CropDecisionTree-v2.0",
  "model_version": "2.0.1",
  "path_depth": 7,
  "inputs_validated": true,
  "warnings": [],
  "features": {
    "N": 80.0,
    "P": 40.0,
    "K": 40.0,
    "temperature": 25.0,
    "humidity": 80.0,
    "ph": 6.5,
    "rainfall": 200.0
  },
  "disclaimer": "Dataset-based recommendations are statistical guidelines based on 2,200 agricultural records and not an absolute agronomic yield guarantee."
}
```

#### Out-of-Bounds Warning Response (200 OK with Warnings)
Returned when all inputs are present and numeric, but one or more fall outside the empirical dataset boundaries:
```json
{
  "success": true,
  "status": "warning",
  "predicted_crop": "rice",
  "prediction_score": 1.0000,
  "score_type": "decision_tree_leaf_purity",
  "model_name": "CROP-SMART-CropDecisionTree-v2.0",
  "model_version": "2.0.1",
  "path_depth": 7,
  "inputs_validated": true,
  "warnings": [
    "rainfall (800.0 mm) is outside dataset bounds [20.21 - 298.56]"
  ],
  "features": {
    "N": 80.0,
    "P": 40.0,
    "K": 40.0,
    "temperature": 25.0,
    "humidity": 80.0,
    "ph": 6.5,
    "rainfall": 800.0
  },
  "disclaimer": "Dataset-based recommendations are statistical guidelines based on 2,200 agricultural records and not an absolute agronomic yield guarantee."
}
```

#### Missing Input / Validation Error Response (400 Bad Request)
Returned when one or more required features are absent, `null`, or non-numeric (`NaN`):
```json
{
  "success": false,
  "status": "error",
  "error": "Missing required feature inputs: P, K, ph, rainfall",
  "missing_inputs": ["P", "K", "ph", "rainfall"],
  "inputs_validated": false
}
```

---

### 3.4. ML Model Architecture & Metadata (`GET /api/model`)
- **Method**: `GET`
- **Path**: `/api/model`
- **Content-Type**: `application/json`
- **Description**: Returns model architecture parameters, evaluation metrics, supported crop classes, and feature boundary limits.

#### Success Response Schema (200 OK)
```json
{
  "model_name": "CROP-SMART-CropDecisionTree-v2.0",
  "model_version": "2.0.1",
  "model_type": "Embedded Decision Tree Classifier",
  "deployment_type": "Direct C/C++ Static PROGMEM Flash",
  "num_classes": 22,
  "num_features": 7,
  "total_nodes": 75,
  "max_depth": 13,
  "classes": [
    "apple", "banana", "blackgram", "chickpea", "coconut", "coffee",
    "cotton", "grapes", "jute", "kidneybeans", "lentil", "maize",
    "mango", "mothbeans", "mungbean", "muskmelon", "orange", "papaya",
    "pigeonpeas", "pomegranate", "rice", "watermelon"
  ],
  "features": [
    { "name": "N", "unit": "kg/ha", "min": 0.0, "max": 140.0 },
    { "name": "P", "unit": "kg/ha", "min": 5.0, "max": 145.0 },
    { "name": "K", "unit": "kg/ha", "min": 5.0, "max": 205.0 },
    { "name": "temperature", "unit": "°C", "min": 8.8, "max": 43.7 },
    { "name": "humidity", "unit": "%", "min": 14.3, "max": 100.0 },
    { "name": "ph", "unit": "pH", "min": 3.5, "max": 9.9 },
    { "name": "rainfall", "unit": "mm", "min": 20.2, "max": 298.6 }
  ],
  "metrics": {
    "test_accuracy": 0.9795,
    "cv_accuracy_mean": 0.9852,
    "cv_accuracy_std": 0.0068,
    "macro_f1": 0.9794,
    "model_size_bytes": 1200,
    "ram_usage_bytes": 0,
    "inference_latency_us": 1
  }
}
```

---

### 3.5. Onboard LED Actuator Control (`POST /api/led`)
- **Method**: `POST` (or `GET`)
- **Path**: `/api/led?state=1` (or `state=0`)
- **Content-Type**: `application/json`
- **Description**: Remotely controls the onboard Blue LED on `GPIO 2`.

#### Success Response Schema (200 OK)
```json
{
  "success": true,
  "led": true
}
```

---

## 4. CORS & Cross-Network Headers

All ESP32 HTTP responses include standard permissive CORS and Private Network Access headers:
```http
Access-Control-Allow-Origin: *
Access-Control-Allow-Methods: GET, POST, OPTIONS
Access-Control-Allow-Headers: *
Access-Control-Allow-Private-Network: true
Cache-Control: no-cache, no-store, must-revalidate
```
These headers ensure seamless interaction whether accessed directly on `http://192.168.4.1/`, via a laptop proxy on `http://localhost:3000/`, or across local LAN subnets.
