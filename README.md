<div align="center">

<img src="https://raw.githubusercontent.com/Jaiiwanth/jaiiwanth/main/assets/crop-smart.png" alt="ＣＲＯＰ ＳＭＡＲＴ // FIELD INTELLIGENCE SYSTEM — cyberpunk project banner" width="100%" />

<h1>ＣＲＯＰ ＳＭＡＲＴ // FIELD INTELLIGENCE SYSTEM</h1>
<sub>ＥＮＧＩＮＥＥＲＩＮＧ // ＢＵＩＬＤ // ＥＸＰＥＲＩＭＥＮＴ</sub>

</div>

---

**CROP SMART** is an enterprise-grade, offline-capable smart agriculture monitoring and on-device crop recommendation system powered by an **ESP32 microcontroller** and a trained **Decision Tree Machine Learning classifier** running locally in microcontroller flash memory.

The system requires **no internet connection, no external servers, no cloud APIs, and no remote LLMs** during field operation. Farmers and agronomists can connect their smartphones directly to the ESP32's standalone Wi-Fi Access Point to monitor real-time soil/environmental conditions and receive instant agronomic crop recommendations.

---

## ◈ ＳＹＳＴＥＭ ＡＲＣＨＩＴＥＣＴＵＲＥ

```text
 ┌────────────────────────────────────────────────────────────────────────────────┐
 │                              ESP32 HARDWARE NODE                               │
 │                                                                                │
 │  [DHT11 Sensor (GPIO 4)] ────► Ambient Temp & Humidity                         │
 │  [Capacitive Probe (GPIO 34)] ─► Soil Moisture (ADC1_CH6)                      │
 │  [Status LED (GPIO 2)] ──────► Heartbeat & Actuation                           │
 │                                                                                │
 │  ┌──────────────────────────────────────────────────────────────────────────┐  │
 │  │                 On-Device ML Engine (C/C++ PROGMEM)                     │  │
 │  │  - Model: Decision Tree Classifier (Full Depth)                          │  │
 │  │  - 75 Nodes, Max Depth 13, 22 Crop Classes, 7 Input Features            │  │
 │  │  - Inference Time: < 1 µs | RAM Footprint: 0 Bytes | Flash: ~1.2 KB     │  │
 │  └──────────────────────────────────────────────────────────────────────────┘  │
 │                                                                                │
 │  ┌──────────────────────────────────────────────────────────────────────────┐  │
 │  │                    Embedded HTTP Server (Port 80)                        │  │
 │  │  - GET  /              ──► Serves CROP SMART Enterprise Dashboard        │  │
 │  │  - GET  /api/readings  ──► Real-time Sensor Telemetry (JSON)             │  │
 │  │  - POST /api/predict   ──► Executes On-Device Crop Prediction            │  │
 │  │  - GET  /api/model     ──► Model Metrics, Limits & Confusion Matrix      │  │
 │  │  - POST /api/led       ──► Hardware Actuator Control                     │  │
 │  └──────────────────────────────────────────────────────────────────────────┘  │
 │                                      ▲                                         │
 └──────────────────────────────────────┼─────────────────────────────────────────┘
                                        │
                         Wi-Fi SoftAP: "soil" (192.168.4.1)
                                        │
 ┌──────────────────────────────────────┴─────────────────────────────────────────┐
 │                                CLIENT DEVICES                                  │
 │                                                                                │
 │  [Mobile Phone / Field Tablet] ─────────► http://192.168.4.1/                  │
 │  - Direct Wi-Fi connection to SSID "soil" (Password: 12345678)                 │
 │  - Zero installation required (works directly in Chrome, Firefox, Safari)      │
 │                                                                                │
 │  [Ubuntu Laptop Dev Environment] ───────► http://localhost:3000/               │
 │  - Node.js dashboard server with CORS / Private Network proxy                  │
 │  - Local simulated ESP32 mock node (Port 8080) for testing                     │
 └────────────────────────────────────────────────────────────────────────────────┘
```

---

## ◈ ＨＡＲＤＷＡＲＥ ＷＩＲＩＮＧ & ＰＩＮ ＡＳＳＩＧＮＭＥＮＴＳ

> [!IMPORTANT]
> **ADC1 Requirement**: Capacitive soil moisture sensors **MUST** be connected to an **ADC1** pin (GPIO 32–39). **ADC2** pins cannot perform analog reads (`analogRead()`) when the ESP32 Wi-Fi radio is active. This firmware uses **GPIO 34 (ADC1 Channel 6)**.

| Component | Pin on Sensor | ESP32 Pin | Function | Electrical Specifications |
| :--- | :--- | :--- | :--- | :--- |
| **Capacitive Soil Sensor** | `VCC` | `3V3` | Power supply | 3.3V DC (keeps max output $\le 3.3\text{V}$) |
| | `GND` | `GND` | Ground | Common system ground |
| | `AOUT` | `GPIO 34` | Analog Input | 12-bit ADC (ADC1_CH6, 0–4095 counts) |
| **DHT11 Sensor** | `VCC` | `3V3` / `VIN` | Power supply | 3.3V or 5V DC |
| | `GND` | `GND` | Ground | Common system ground |
| | `DATA` | `GPIO 4` | Digital I/O | Ambient temperature & relative humidity |
| **Onboard Blue LED** | Integrated | `GPIO 2` | Digital Output | Loop heartbeat & remote HTTP actuation |

---

## ◈ ＳＥＮＳＯＲ ＩＮＴＥＧＲＩＴＹ & ＩＮＰＵＴ ＶＡＬＩＤＡＴＩＯＮ ＰＲＯＴＯＣＯＬ

The physical sensors installed on the hardware node measure **Temperature**, **Humidity**, and **Capacitive Soil Moisture**.

The Crop Recommendation Machine Learning model requires **7 input features**:
1. **Nitrogen (N)** *(kg/ha)*
2. **Phosphorus (P)** *(kg/ha)*
3. **Potassium (K)** *(kg/ha)*
4. **Temperature** *(°C)* — *Measured by DHT11*
5. **Humidity** *(% RH)* — *Measured by DHT11*
6. **Soil pH** *(pH units)*
7. **Rainfall** *(mm)*

### ◈ ＳＴＲＩＣＴ ＤＡＴＡ ＩＮＴＥＧＲＩＴＹ ＲＵＬＥＳ:
- **Never Substitute Soil Moisture for Rainfall**: Soil moisture is root-zone water retention; rainfall is meteorological precipitation in millimeters.
- **Never Fabricate NPK or pH**: The ESP32 does not possess physical NPK or pH probes. The system **never invents** values or silently defaults to zeros.
- **Automated Sensor Population**: Temperature and humidity are automatically populated into the recommendation workspace from live ESP32 readings.
- **Explicit Source Tagging**: Every feature is visually tagged as either `[ESP32 SENSOR]` or `[MANUAL ENTRY]`.
- **Pre-Flight Validation**: If any feature is missing or non-numeric (`NaN`), the ESP32 inference engine rejects execution with HTTP `400 Bad Request`.
- **Dataset Boundary Warnings**: If an entered value falls outside the empirical dataset range (e.g., rainfall > 298.6 mm), a warning is returned stating the prediction may be unreliable.

---

## ◈ ＭＡＣＨＩＮＥ ＬＥＡＲＮＩＮＧ ＭＯＤＥＬ ＤＥＶＥＬＯＰＭＥＮＴ & ＢＥＮＣＨＭＡＲＫ

The model was trained on the standard `Crop_recommendation.csv` dataset containing **2,200 agricultural records** across **22 crop categories**:
> *apple, banana, blackgram, chickpea, coconut, coffee, cotton, grapes, jute, kidneybeans, lentil, maize, mango, mothbeans, mungbean, muskmelon, orange, papaya, pigeonpeas, pomegranate, rice, watermelon.*

### ◈ ＭＯＤＥＬ ＣＯＭＰＡＲＩＳＯＮ & ＥＶＡＬＵＡＴＩＯＮ (５-ＦＯＬＤ ＳＴＲＡＴＩＦＩＥＤ ＣＲＯＳＳ-ＶＡＬＩＤＡＴＩＯＮ):

| Classifier Candidate | Nodes / Trees | Test Accuracy | 5-Fold CV Accuracy | Macro F1 | Flash Size | Heap RAM | Inference Latency |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **Decision Tree (Full)** | **75 nodes** | **97.95%** | **98.52% $\pm$ 0.68%** | **0.9794** | **~1.2 KB** | **0 Bytes** | **< 1 µs** |
| Decision Tree (Depth 12) | 67 nodes | 97.95% | 98.41% $\pm$ 0.74% | 0.9793 | ~1.1 KB | 0 Bytes | < 1 µs |
| Decision Tree (Depth 10) | 59 nodes | 97.50% | 97.95% $\pm$ 0.81% | 0.9749 | ~0.9 KB | 0 Bytes | < 1 µs |
| Decision Tree (Depth 8) | 45 nodes | 96.14% | 95.80% $\pm$ 1.10% | 0.9610 | ~0.7 KB | 0 Bytes | < 1 µs |
| Random Forest (20 Trees) | 20 trees | 99.55% | 99.41% $\pm$ 0.35% | 0.9954 | ~28 KB | ~4 KB | ~120 µs |
| Random Forest (10 Trees) | 10 trees | 99.32% | 99.23% $\pm$ 0.42% | 0.9931 | ~14 KB | ~2 KB | ~60 µs |
| Extra Trees (15 Trees) | 15 trees | 99.09% | 99.18% $\pm$ 0.38% | 0.9908 | ~22 KB | ~3 KB | ~90 µs |
| Gaussian Naive Bayes | Baseline | 99.32% | 99.27% $\pm$ 0.40% | 0.9931 | ~2.5 KB | Float matrix | ~85 µs |

### ◈ ＳＥＬＥＣＴＩＯＮ ＲＡＴＩＯＮＡＬＥ:
The **Decision Tree Classifier (Full)** was selected as the optimal production model for on-device ESP32 deployment:
1. **Exceptional Accuracy**: Achieved **97.95% test accuracy** (431 / 440 test samples) and **98.52% cross-validation accuracy**.
2. **Deterministic & Static**: Compiles directly into nested `if-else` branch logic in C++ flash memory.
3. **Zero Dynamic Allocation**: Consumes **0 bytes of heap RAM**, preventing memory leaks or heap fragmentation on the ESP32.
4. **Sub-Microsecond Latency**: Average branch traversal depth is only **7.09 comparisons**, executing in $< 1\,\mu\text{s}$ at 240 MHz.
5. **Full Dataset Verification**: Desktop C++ verification (`verify_c_model.cpp`) correctly classified **2,191 of 2,200 records (99.59%)**.

---

## ◈ ＤＡＳＨＢＯＡＲＤ ＵＳＥＲ ＩＮＴＥＲＦＡＣＥ (８ ＮＡＶＩＧＡＴＩＯＮ ＳＥＣＴＩＯＮＳ)

Inspired by professional enterprise analytics design languages, the dashboard features a clean slate-grey canvas, high-contrast white metric cards, vibrant blue accents, circular SVG gauges, and 8 dedicated workspaces:

1. **Overview**: Executive summary with connection pill, 4 large KPI cards (Soil Moisture, Temperature, Humidity, Soil Condition), on-device prediction summary card, and real-time sensor health audit table.
2. **Live Monitoring**: High-frequency telemetry dashboard with circular SVG gauges, live ADC raw counts, probe link indicators, and real-time sparkline trend charts.
3. **Crop Recommendation**: The core agronomic workspace. Provides input fields for all 7 features, auto-populates live ESP32 temperature/humidity with manual overrides, 6 quick-fill benchmark presets (*Rice, Apple, Coffee, Cotton, Chickpea, Maize*), pre-flight range validation, and prominent crop recommendation card with model purity score.
4. **Soil Analytics**: Deep dive into capacitive moisture trends, root-zone saturation index, soil health metrics, and probe calibration offsets.
5. **Environmental Analytics**: Ambient temperature and humidity tracking, vapor-pressure deficit (VPD) calculations, and heat index monitoring.
6. **ML Model Information**: Technical ML transparency panel displaying model architecture, confusion matrix heatmap, classification report, feature importance ranking, and empirical boundary limits.
7. **Device Management**: ESP32 hardware diagnostics, Wi-Fi SoftAP client count, system uptime, free heap memory, and remote onboard LED actuator toggle.
8. **Settings**: Configurable polling intervals (1s, 2s, 5s), custom soil calibration thresholds (`SOIL_DRY_VALUE`, `SOIL_WET_VALUE`), and target network IP management.

---

## ◈ ＳＴＡＮＤＡＬＯＮＥ ＯＦＦＬＩＮＥ ＯＰＥＲＡＴＩＯＮ (ＭＯＢＩＬＥ ＦＩＥＬＤ ＷＯＲＫＦＬＯＷ)

Follow these steps to operate the system in an agricultural field without internet:

1. **Power the ESP32**: Plug the ESP32 into a USB power bank or 5V DC battery pack.
2. **Connect Smartphone to Wi-Fi**:
   - Open Wi-Fi settings on your phone (Android or iOS).
   - Select the network **`soil`**.
   - Enter password: **`12345678`**.
   - If your phone prompts *"This network has no internet access. Stay connected?"*, tap **Yes / Keep Connected**.
3. **Open the Dashboard**:
   - Open Chrome, Safari, or Firefox.
   - Navigate to: **`http://192.168.4.1/`**
4. **Perform Crop Recommendation**:
   - Tap **Crop Recommendation** in the menu.
   - Temperature and humidity are pre-filled automatically from the live sensors.
   - Enter your soil's Nitrogen, Phosphorus, Potassium, pH, and expected Rainfall.
   - Tap **Predict Recommended Crop**.
   - The ESP32 executes inference on-chip in $<1\,\mu\text{s}$ and displays the recommended crop instantly.

---

## ◈ ＡＲＤＵＩＮＯ ＩＤＥ ＦＩＲＭＷＡＲＥ ＵＰＬＯＡＤ ＩＮＳＴＲＵＣＴＩＯＮＳ

### ◈ ＰＲＥＲＥＱＵＩＳＩＴＥＳ
1. Install [Arduino IDE 2.x](https://www.arduino.cc/en/software).
2. Install the **ESP32 Board Package**:
   - Go to **File -> Preferences**.
   - Add to *Additional Boards Manager URLs*:
     `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
   - Go to **Tools -> Board -> Boards Manager**, search for `esp32` by Espressif Systems, and click **Install**.
3. Install the **DHT Sensor Library**:
   - Go to **Tools -> Manage Libraries...**
   - Search for `DHT sensor library` by Adafruit and install it (along with `Adafruit Unified Sensor`).

### ◈ ＦＬＡＳＨＩＮＧ ＳＴＥＰＳ
1. Connect your ESP32 board to your computer via micro-USB.
2. Open either:
   - **Modular Firmware**: [`firmware/esp32_soil_iot/esp32_soil_iot.ino`](firmware/esp32_soil_iot/esp32_soil_iot.ino)
   - **All-in-One Firmware**: [`soil/soil.ino`](soil/soil.ino)
3. Configure the board settings in **Tools**:
   - **Board**: `ESP32 Dev Module` (or `DOIT ESP32 DEVKIT V1`)
   - **Upload Speed**: `921600` (or `115200` if flashing fails)
   - **CPU Frequency**: `240MHz (WiFi/BT)`
   - **Flash Frequency**: `80MHz`
   - **Partition Scheme**: `Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)` or `Huge APP (3MB No OTA/1MB SPIFFS)`
   - **Port**: Select the detected serial port (e.g., `/dev/ttyUSB0` on Linux, `COM3` on Windows).
4. Click **Upload** (Ctrl + U). If your board requires it, hold down the `BOOT` button when `Connecting......` appears until the write percentage begins.
5. Open **Serial Monitor** at **115200 baud** to verify startup:
   ```text
   ================================================================
    CROP SMART - Embedded Smart Agriculture & ML System
   ================================================================
   Configuring Standalone SoftAP...
   SoftAP Started Successfully!
   SSID       : soil
   Password   : 12345678
   IP Address : 192.168.4.1
   Web Server listening on Port 80
   ================================================================
   ```

---

## ◈ ＬＯＣＡＬ ＤＥＶＥＬＯＰＭＥＮＴ & ＡＵＴＯＭＡＴＥＤ ＴＥＳＴＩＮＧ

### ◈ １. ＳＴＡＲＴ ＴＨＥ ＵＢＵＮＴＵ ＤＥＶ ＳＥＲＶＥＲ
```bash
npm start
```
Starts the local dashboard server on `http://localhost:3000/`.

### ◈ ２. ＳＴＡＲＴ ＴＨＥ ＳＩＭＵＬＡＴＥＤ ＭＯＣＫ ＮＯＤＥ
```bash
npm run mock
```
Simulates an ESP32 on `http://localhost:8080/` with fluctuating sensor readings and full JavaScript crop recommendation engine.

### ◈ ３. ＲＵＮ ＴＨＥ ＡＵＴＯＭＡＴＥＤ ＩＮＴＥＧＲＡＴＩＯＮ ＴＥＳＴ ＳＵＩＴＥ
```bash
npm test
```
Executes all 13 automated tests covering:
- Server health and static asset serving
- 8-Tab DOM structure verification
- Proxy security guards against open proxy abuse
- Dynamic ESP32 host configuration
- Real-time telemetry JSON schema validation
- On-device crop prediction inference (Rice, Apple, Coffee benchmarks)
- Missing feature rejection (HTTP 400 Bad Request)
- Empirical boundary warning handling
- Model metadata and confusion matrix API
- Actuator control (`/api/led`)
- Offline resilience and gateway timeout handling

### ◈ ４. ＶＥＲＩＦＹ ＤＥＳＫＴＯＰ Ｃ++ ＩＮＦＥＲＥＮＣＥ
```bash
g++ -O2 ml/verify_c_model.cpp -o ml/verify_c_model
./ml/verify_c_model
```
Evaluates the C/C++ header `crop_model.h` across all 2,200 records in `Crop_recommendation.csv`.

---

## ◈ ＰＲＯＪＥＣＴ ＤＩＲＥＣＴＯＲＹ ＬＡＹＯＵＴ

```
.
├── data/
│   └── Crop_recommendation.csv      # Agricultural dataset (2,200 rows, 22 classes)
├── ml/
│   ├── train_and_evaluate.py        # Model training, cross-validation & code generator
│   ├── verify_c_model.cpp           # Desktop C++ inference verification harness
│   └── output/
│       ├── crop_model.h             # Generated embedded C/C++ decision tree header
│       └── model_metrics.json       # Confusion matrix, class reports & metadata
├── firmware/
│   └── esp32_soil_iot/
│       ├── esp32_soil_iot.ino       # Modular Arduino firmware with SoftAP & REST endpoints
│       ├── crop_model.h             # On-device decision tree inference header
│       ├── index_html.h             # PROGMEM compressed single-page dashboard
│       └── config.h                 # Pin definitions & calibration parameters
├── soil/
│   ├── soil.ino                     # Standalone all-in-one Arduino sketch
│   └── crop_model.h                 # Embedded model header
├── public/
│   ├── index.html                   # Enterprise agricultural analytics dashboard (8 sections)
│   ├── css/
│   │   └── dashboard.css            # Responsive styles, KPI cards & layout tokens
│   └── js/
│       └── dashboard.js             # Telemetry polling, form validation & API logic
├── server/
│   ├── dashboard_server.js          # Local Node.js web server & CORS proxy (Port 3000)
│   ├── mock_esp32_http_server.js    # Simulated ESP32 hardware node (Port 8080)
│   ├── crop_model.js                # JavaScript inference engine for mock node
│   └── sync_embedded_html.js        # Bundles public/ assets into Arduino PROGMEM
├── test/
│   └── integration_test.js          # Automated end-to-end test suite
├── docs/
│   └── http-api-specification.md    # Complete REST API & JSON schema documentation
├── package.json                     # NPM project scripts
└── README.md                        # Master project documentation
```

---

## ◈ ＫＮＯＷＮ ＬＩＭＩＴＡＴＩＯＮＳ & ＦＵＴＵＲＥ ＨＡＲＤＷＡＲＥ ＵＰＧＲＡＤＥＳ

1. **Hardware Sensor Coverage**: The current physical hardware only directly measures ambient temperature, humidity, and capacitive soil moisture. Soil Nitrogen, Phosphorus, Potassium, and Soil pH require optical or electrochemical sensor probes (e.g., RS485 Modbus NPK soil sensors).
2. **Rainfall Measurement**: Rainfall is entered manually based on local meteorological forecasts or tipping-bucket rain gauges. Capacitive soil moisture cannot substitute for rainfall.
3. **Statistical Nature of Model**: Crop recommendations are derived from empirical pattern recognition over 2,200 agricultural trial records. Local soil agronomy, micro-climates, seed varieties, irrigation infrastructure, and market economics must also be considered before planting.
