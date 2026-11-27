/*
 * ==============================================================================
 * CROP SMART — AI-Powered Smart Agriculture & On-Device Crop Recommendation
 * 
 * Hardware Architecture (ESP32 DevKit V1):
 *  - Ambient Temperature & Humidity : DHT11 on GPIO 4 (Digital I/O)
 *  - Capacitive Soil Moisture Sensor : GPIO 34 (ADC1 Channel 6)
 *  - Onboard Status & Control LED   : GPIO 2 (Digital Output)
 * 
 * Standalone Offline Network:
 *  - Standalone SoftAP Wi-Fi : SSID "soil", Password "12345678"
 *  - Static Gateway IP       : 192.168.4.1
 *  - HTTP Web Server         : Port 80
 * 
 * On-Device Machine Learning:
 *  - 22-class Decision Tree Classifier running locally in Flash (PROGMEM)
 *  - 97.95% Test Accuracy / 98.52% Cross-Validation Accuracy
 *  - Local inference via POST /api/predict (Zero cloud / zero internet needed)
 * ==============================================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>
#include "config.h"
#include "crop_model.h"
#include "index_html.h"

// ==============================================================================
// 1. WI-FI SOFT ACCESS POINT CONFIGURATION
#ifndef WIFI_SSID
#define WIFI_SSID "soil"
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD "12345678"
#endif
#ifndef DEVICE_ID
#define DEVICE_ID "CROP-SMART-ESP32"
#endif

const char* AP_SSID     = WIFI_SSID;
const char* AP_PASSWORD = WIFI_PASSWORD;

IPAddress apIP(192, 168, 4, 1);
IPAddress apGateway(192, 168, 4, 1);
IPAddress apSubnet(255, 255, 255, 0);

// ==============================================================================
// 2. HARDWARE PIN DEFINITIONS & CALIBRATION (Preserved)
// ==============================================================================
#ifndef DHT_PIN
#define DHT_PIN 4
#endif
#ifndef DHT_TYPE
#define DHT_TYPE DHT11
#endif
#ifndef SOIL_ADC_PIN
#define SOIL_ADC_PIN 34
#endif
#ifndef ONBOARD_LED_PIN
#define ONBOARD_LED_PIN 2
#endif

#ifndef SOIL_AIR_VALUE
#define SOIL_AIR_VALUE 3000
#endif
#ifndef SOIL_WATER_VALUE
#define SOIL_WATER_VALUE 1300
#endif

DHT dht(DHT_PIN, DHT_TYPE);
WebServer server(80);

// Telemetry State
float temperatureC = NAN;
float humidity = NAN;
int soilRaw = 0;
int soilPercent = 0;
bool soilValid = false;
bool ledState = false;
unsigned long lastSensorRead = 0;
unsigned long bootTimestamp = 0;

// ==============================================================================
// 3. SENSOR READING ENGINE
// ==============================================================================
void readSensors() {
  // Read Capacitive Soil Moisture (GPIO 34 - ADC1_CH6)
  soilRaw = analogRead(SOIL_ADC_PIN);
  
  if (soilRaw <= 100 || soilRaw >= 4095) {
    soilValid = false;
    soilPercent = 0;
  } else {
    soilValid = true;
    long mapped = map(soilRaw, SOIL_AIR_VALUE, SOIL_WATER_VALUE, 0, 100);
    soilPercent = constrain((int)mapped, 0, 100);
  }

  // Read DHT11 Temperature & Humidity
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (!isnan(t) && t >= -10.0f && t <= 70.0f) {
    temperatureC = t;
  } else {
    temperatureC = NAN;
  }

  if (!isnan(h) && h >= 0.0f && h <= 100.0f) {
    humidity = h;
  } else {
    humidity = NAN;
  }
}

// Lightweight JSON Float Extractor (Zero third-party library dependencies)
bool extractJsonFloat(const String& json, const char* key, float& outVal) {
  String pattern = "\"" + String(key) + "\"";
  int idx = json.indexOf(pattern);
  if (idx < 0) return false;
  int colonIdx = json.indexOf(':', idx + pattern.length());
  if (colonIdx < 0) return false;
  int start = colonIdx + 1;
  while (start < json.length() && (json[start] == ' ' || json[start] == '\"')) start++;
  int end = start;
  while (end < json.length() && json[end] != ',' && json[end] != '}' && json[end] != '\"' && json[end] != ' ' && json[end] != '\r' && json[end] != '\n') {
    end++;
  }
  if (end > start) {
    outVal = json.substring(start, end).toFloat();
    return true;
  }
  return false;
}

// ==============================================================================
// 4. HTTP API ROUTE HANDLERS
// ==============================================================================

// Serves the standalone responsive single-page dashboard directly from Flash
void handleRoot() {
  server.sendHeader("Cache-Control", "public, max-age=3600");
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

// Returns live sensor telemetry JSON
void handleApiReadings() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");

  String json = "{";
  json += "\"device_id\":\"" + String(DEVICE_ID) + "\",";
  json += "\"soil_raw\":" + String(soilRaw) + ",";
  json += "\"soil_moisture\":" + (soilValid ? String(soilPercent) : "null") + ",";
  json += "\"temperature\":" + (isnan(temperatureC) ? "null" : String(temperatureC, 1)) + ",";
  json += "\"humidity\":" + (isnan(humidity) ? "null" : String(humidity, 1)) + ",";
  json += "\"wifi_status\":\"Access Point Active (192.168.4.1)\",";
  json += "\"wifi_connected\":true,";
  json += "\"ap_ssid\":\"" + String(AP_SSID) + "\",";
  json += "\"connected_clients\":" + String(WiFi.softAPgetStationNum()) + ",";
  json += "\"uptime_seconds\":" + String(millis() / 1000) + ",";
  json += "\"sensor_availability\":{";
  json += "\"soil_moisture\":" + String(soilValid ? "true" : "false") + ",";
  json += "\"temperature\":" + String(!isnan(temperatureC) ? "true" : "false") + ",";
  json += "\"humidity\":" + String(!isnan(humidity) ? "true" : "false") + ",";
  json += "\"nitrogen\":false,";
  json += "\"phosphorus\":false,";
  json += "\"potassium\":false,";
  json += "\"ph\":false,";
  json += "\"rainfall\":false";
  json += "},";
  json += "\"last_reading_timestamp_ms\":" + String(lastSensorRead);
  json += "}";

  server.send(200, "application/json", json);
}

// Executes on-device Decision Tree inference
void handleApiPredict() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "POST, GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");

  float n = NAN, p = NAN, k = NAN;
  float temp = NAN, hum = NAN, ph = NAN, rain = NAN;

  // 1. Check form / URL query parameters
  if (server.hasArg("N")) n = server.arg("N").toFloat();
  if (server.hasArg("P")) p = server.arg("P").toFloat();
  if (server.hasArg("K")) k = server.arg("K").toFloat();
  if (server.hasArg("temperature")) temp = server.arg("temperature").toFloat();
  if (server.hasArg("humidity")) hum = server.arg("humidity").toFloat();
  if (server.hasArg("ph")) ph = server.arg("ph").toFloat();
  if (server.hasArg("rainfall")) rain = server.arg("rainfall").toFloat();

  // 2. Check JSON payload in POST body
  if (server.hasArg("plain")) {
    String body = server.arg("plain");
    if (isnan(n)) extractJsonFloat(body, "N", n);
    if (isnan(p)) extractJsonFloat(body, "P", p);
    if (isnan(k)) extractJsonFloat(body, "K", k);
    if (isnan(temp)) extractJsonFloat(body, "temperature", temp);
    if (isnan(hum)) extractJsonFloat(body, "humidity", hum);
    if (isnan(ph)) extractJsonFloat(body, "ph", ph);
    if (isnan(rain)) extractJsonFloat(body, "rainfall", rain);
  }

  // 3. Validate presence of all 7 input features
  String missing = "";
  if (isnan(n)) missing += (missing.length() ? ", " : "") + String("N");
  if (isnan(p)) missing += (missing.length() ? ", " : "") + String("P");
  if (isnan(k)) missing += (missing.length() ? ", " : "") + String("K");
  if (isnan(temp)) missing += (missing.length() ? ", " : "") + String("temperature");
  if (isnan(hum)) missing += (missing.length() ? ", " : "") + String("humidity");
  if (isnan(ph)) missing += (missing.length() ? ", " : "") + String("ph");
  if (isnan(rain)) missing += (missing.length() ? ", " : "") + String("rainfall");

  if (missing.length() > 0) {
    String err = "{\"success\":false,\"status\":\"error\",\"error\":\"Missing or invalid required feature inputs: " + missing + "\",\"inputs_validated\":false}";
    server.send(400, "application/json", err);
    return;
  }

  // 4. Run embedded decision tree prediction
  String warnings = "";
  CropPredictionResult pred = predictCrop(n, p, k, temp, hum, ph, rain, warnings);

  if (!pred.valid) {
    String err = "{\"success\":false,\"status\":\"error\",\"error\":\"" + String(pred.error_message ? pred.error_message : "Inference failure") + "\",\"inputs_validated\":false}";
    server.send(400, "application/json", err);
    return;
  }

  // 5. Build prediction result JSON
  String json = "{";
  json += "\"success\":true,";
  json += "\"status\":\"" + String(warnings.length() > 0 ? "warning" : "ok") + "\",";
  json += "\"predicted_crop\":\"" + String(pred.crop) + "\",";
  json += "\"prediction_score\":" + String(pred.confidence, 4) + ",";
  json += "\"score_type\":\"decision_tree_leaf_purity\",";
  json += "\"model_name\":\"" + String(MODEL_NAME) + "\",";
  json += "\"model_version\":\"" + String(MODEL_VERSION) + "\",";
  json += "\"path_depth\":" + String(pred.path_depth) + ",";
  json += "\"inputs_validated\":true,";
  json += "\"warnings\":[";
  if (warnings.length() > 0) {
    json += "\"" + warnings + "\"";
  }
  json += "],";
  json += "\"features\":{";
  json += "\"N\":" + String(n, 1) + ",";
  json += "\"P\":" + String(p, 1) + ",";
  json += "\"K\":" + String(k, 1) + ",";
  json += "\"temperature\":" + String(temp, 2) + ",";
  json += "\"humidity\":" + String(hum, 2) + ",";
  json += "\"ph\":" + String(ph, 2) + ",";
  json += "\"rainfall\":" + String(rain, 2);
  json += "},";
  json += "\"disclaimer\":\"Dataset-based recommendations are statistical guidelines based on 2,200 agricultural records and not an absolute agronomic yield guarantee.\"";
  json += "}";

  server.send(200, "application/json", json);
}

// Returns ML Model metadata, classes, features, and evaluation metrics
void handleApiModel() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");

  String json = "{";
  json += "\"model_name\":\"" + String(MODEL_NAME) + "\",";
  json += "\"model_version\":\"" + String(MODEL_VERSION) + "\",";
  json += "\"model_type\":\"Embedded Decision Tree Classifier\",";
  json += "\"deployment_type\":\"Direct C/C++ Static PROGMEM Flash\",";
  json += "\"num_classes\":" + String(MODEL_NUM_CLASSES) + ",";
  json += "\"num_features\":" + String(MODEL_NUM_FEATURES) + ",";
  json += "\"total_nodes\":" + String(MODEL_TOTAL_NODES) + ",";
  json += "\"max_depth\":" + String(MODEL_MAX_DEPTH) + ",";
  json += "\"metrics\":{";
  json += "\"test_accuracy\":0.9795,";
  json += "\"cv_accuracy_mean\":0.9852,";
  json += "\"cv_accuracy_std\":0.0068,";
  json += "\"macro_f1\":0.9794,";
  json += "\"model_size_bytes\":1200,";
  json += "\"ram_usage_bytes\":0,";
  json += "\"inference_latency_us\":1";
  json += "},";
  json += "\"classes\":[";
  for (int i = 0; i < MODEL_NUM_CLASSES; i++) {
    if (i > 0) json += ",";
    json += "\"" + String(MODEL_CROP_CLASSES[i]) + "\"";
  }
  json += "],";
  json += "\"features\":[";
  for (int i = 0; i < MODEL_NUM_FEATURES; i++) {
    if (i > 0) json += ",";
    json += "{\"name\":\"" + String(MODEL_FEATURE_NAMES[i]) + "\",";
    json += "\"unit\":\"" + String(MODEL_LIMITS[i].unit) + "\",";
    json += "\"min\":" + String(MODEL_LIMITS[i].min_val, 1) + ",";
    json += "\"max\":" + String(MODEL_LIMITS[i].max_val, 1) + "}";
  }
  json += "]}";

  server.send(200, "application/json", json);
}

// Onboard LED remote hardware toggle
void handleApiLed() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "POST, GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");

  if (server.hasArg("state")) {
    String state = server.arg("state");
    ledState = (state == "1" || state == "true" || state == "on");
  } else {
    ledState = !ledState;
  }
  digitalWrite(ONBOARD_LED_PIN, ledState ? HIGH : LOW);

  String json = "{\"success\":true,\"led\":" + String(ledState ? "true" : "false") + "}";
  server.send(200, "application/json", json);
}

// Preflight CORS handler
void handleCorsOptions() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  server.sendHeader("Access-Control-Allow-Private-Network", "true");
  server.send(204);
}

void handleNotFound() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  String msg = "404 Not Found\n\n";
  msg += "URI: " + server.uri() + "\n";
  msg += "Available CROP SMART endpoints:\n";
  msg += "  GET  /             -> Standalone Mobile Dashboard\n";
  msg += "  GET  /api/readings -> Live Sensor Telemetry (JSON)\n";
  msg += "  POST /api/predict  -> On-Device Crop Recommendation Inference (JSON)\n";
  msg += "  GET  /api/model    -> Machine Learning Model Information (JSON)\n";
  msg += "  POST /api/led      -> Onboard Status LED Toggle\n";
  server.send(404, "text/plain; charset=utf-8", msg);
}

// ==============================================================================
// 5. SETUP
// ==============================================================================
void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(ONBOARD_LED_PIN, OUTPUT);
  digitalWrite(ONBOARD_LED_PIN, LOW);

  analogReadResolution(12);
  dht.begin();

  // Configure Wi-Fi in Standalone Soft Access Point Mode
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(apIP, apGateway, apSubnet);
  bool apStarted = WiFi.softAP(AP_SSID, AP_PASSWORD);

  // Register Web Server Routes
  server.on("/", HTTP_GET, handleRoot);
  
  server.on("/api/readings", HTTP_GET, handleApiReadings);
  server.on("/api/readings", HTTP_OPTIONS, handleCorsOptions);

  server.on("/api/predict", HTTP_POST, handleApiPredict);
  server.on("/api/predict", HTTP_GET, handleApiPredict);
  server.on("/api/predict", HTTP_OPTIONS, handleCorsOptions);

  server.on("/api/model", HTTP_GET, handleApiModel);
  server.on("/api/model", HTTP_OPTIONS, handleCorsOptions);

  server.on("/api/led", HTTP_POST, handleApiLed);
  server.on("/api/led", HTTP_GET, handleApiLed);
  server.on("/api/led", HTTP_OPTIONS, handleCorsOptions);

  server.onNotFound(handleNotFound);

  server.begin();

  // Read initial sensor values
  readSensors();
  bootTimestamp = millis();

  // Serial Diagnostic Banner
  Serial.println();
  Serial.println("====================================================");
  Serial.println("  🌱 CROP SMART — AI-POWERED SMART AGRICULTURE");
  Serial.println("====================================================");
  if (apStarted) {
    Serial.println("Wi-Fi Mode          : Standalone Access Point (SoftAP)");
    Serial.print  ("Network SSID        : "); Serial.println(AP_SSID);
    Serial.print  ("Network Password    : "); Serial.println(AP_PASSWORD);
    Serial.print  ("ESP32 IP Address    : "); Serial.println(WiFi.softAPIP());
    Serial.println("----------------------------------------------------");
    Serial.print  ("📱 Mobile Dashboard : http://"); Serial.println(WiFi.softAPIP());
    Serial.print  ("⚡ Sensor Telemetry  : http://"); Serial.print(WiFi.softAPIP()); Serial.println("/api/readings");
    Serial.print  ("🧠 Crop Prediction  : http://"); Serial.print(WiFi.softAPIP()); Serial.println("/api/predict");
    Serial.print  ("📊 Model Metadata   : http://"); Serial.print(WiFi.softAPIP()); Serial.println("/api/model");
  } else {
    Serial.println("ERROR: Failed to start Access Point!");
  }
  Serial.println("====================================================");
  Serial.println("Ready! Connect your mobile to Wi-Fi 'soil' (12345678)");
  Serial.println("and navigate to http://192.168.4.1 in any browser.");
  Serial.println("====================================================");
}

// ==============================================================================
// 6. MAIN LOOP
// ==============================================================================
void loop() {
  server.handleClient();

  unsigned long currentMillis = millis();

  // Non-blocking sensor polling every 2000 ms
  if (currentMillis - lastSensorRead >= 2000) {
    lastSensorRead = currentMillis;
    readSensors();

    // Print live status to Serial Monitor
    Serial.print("Soil Raw: ");
    Serial.print(soilRaw);
    Serial.print(" | Moisture: ");
    if (soilValid) {
      Serial.print(soilPercent);
      Serial.print("%");
    } else {
      Serial.print("DISCONNECTED");
    }

    Serial.print(" | Temp: ");
    if (isnan(temperatureC)) {
      Serial.print("Unavailable");
    } else {
      Serial.print(temperatureC, 1);
      Serial.print(" C");
    }

    Serial.print(" | Hum: ");
    if (isnan(humidity)) {
      Serial.print("Unavailable");
    } else {
      Serial.print(humidity, 1);
      Serial.print("%");
    }

    Serial.print(" | Stations: ");
    Serial.println(WiFi.softAPgetStationNum());
  }
}
