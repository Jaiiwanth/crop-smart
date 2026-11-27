/**
 * Local Mock ESP32 HTTP Server
 *
 * Emulates the ESP32 DevKit V1 WebServer on localhost/LAN for testing
 * without physical hardware.
 *
 * Implements:
 *  - GET /            -> Serves embedded dashboard
 *  - GET /api/readings -> Returns JSON sensor data
 *  - POST /api/led     -> Toggles LED state
 *
 * Uses ONLY built-in Node.js modules (http, url, fs). No npm install required.
 */

const http = require('http');
const url = require('url');
const fs = require('fs');
const path = require('path');
const cropModel = require('./crop_model');

let metricsData = null;
try {
  metricsData = JSON.parse(fs.readFileSync(path.join(__dirname, '../ml/output/model_metrics.json'), 'utf8'));
} catch (e) {
  // Fallback
}

const PORT = process.env.PORT ? parseInt(process.env.PORT) : 8080;
const HOST = '0.0.0.0';

let ledState = false;
let soilRaw = 2250;
let soilMoisture = 52.8;
let temperature = 24.6;
let humidity = 58.2;
const startTime = Date.now();

// Extract the HTML string from soil/soil.ino or firmware/esp32_soil_iot/index_html.h
function getEmbeddedHtml() {
  const candidates = [
    path.join(__dirname, '../soil/soil.ino'),
    path.join(__dirname, '../firmware/esp32_soil_iot/index_html.h')
  ];
  for (const candidate of candidates) {
    if (fs.existsSync(candidate)) {
      const content = fs.readFileSync(candidate, 'utf8');
      const match = content.match(/R"(?:HTML|rawliteral)\(([\s\S]*?)\)(?:HTML|rawliteral)"/);
      if (match && match[1]) {
        return match[1];
      }
    }
  }
  return '<h1>Soil Monitor</h1><p>Failed to extract dashboard HTML</p>';
}

const server = http.createServer((req, res) => {
  const parsedUrl = url.parse(req.url, true);
  const pathname = parsedUrl.pathname;

  // Set CORS headers
  res.setHeader('Access-Control-Allow-Origin', '*');
  res.setHeader('Access-Control-Allow-Methods', 'GET, POST, OPTIONS');
  res.setHeader('Access-Control-Allow-Headers', 'Content-Type');

  if (req.method === 'OPTIONS') {
    res.writeHead(204);
    res.end();
    return;
  }

  // 1. GET or HEAD / - Serve embedded dashboard HTML
  if (pathname === '/' && (req.method === 'GET' || req.method === 'HEAD')) {
    const html = getEmbeddedHtml();
    res.writeHead(200, {
      'Content-Type': 'text/html; charset=utf-8',
      'Content-Length': Buffer.byteLength(html)
    });
    if (req.method === 'HEAD') {
      res.end();
    } else {
      res.end(html);
    }
    return;
  }

  // 2. GET /api/readings - Return JSON sensor readings matching ESP32 firmware specification
  if (pathname === '/api/readings' && req.method === 'GET') {
    soilRaw = Math.round(2200 + (Math.random() * 80 - 40));
    soilMoisture = parseFloat((52.0 + (Math.random() * 2.0 - 1.0)).toFixed(1));
    temperature = parseFloat((24.5 + (Math.random() * 0.4 - 0.2)).toFixed(1));
    humidity = parseFloat((58.0 + (Math.random() * 1.0 - 0.5)).toFixed(1));

    const payload = {
      device_id: 'CROP-SMART-ESP32',
      temperature: temperature,
      humidity: humidity,
      soil_raw: soilRaw,
      soil_moisture: soilMoisture,
      wifi_status: 'Access Point Active (192.168.4.1)',
      wifi_connected: true,
      ap_ssid: 'soil',
      connected_clients: 1,
      uptime_seconds: Math.floor((Date.now() - startTime) / 1000),
      sensor_availability: {
        soil_moisture: true,
        temperature: true,
        humidity: true,
        nitrogen: false,
        phosphorus: false,
        potassium: false,
        ph: false,
        rainfall: false
      },
      last_reading_timestamp_ms: Date.now()
    };

    res.writeHead(200, {
      'Content-Type': 'application/json',
      'Cache-Control': 'no-cache, no-store, must-revalidate'
    });
    res.end(JSON.stringify(payload, null, 2));
    return;
  }

  // 3. POST /api/predict - Execute crop recommendation inference
  if (pathname === '/api/predict' && (req.method === 'POST' || req.method === 'GET')) {
    let bodyData = '';
    req.on('data', chunk => { bodyData += chunk; });
    req.on('end', () => {
      let inputs = {};
      if (req.method === 'GET' || Object.keys(parsedUrl.query).length > 0) {
        inputs = parsedUrl.query;
      }
      if (bodyData) {
        try {
          const parsedBody = JSON.parse(bodyData);
          inputs = { ...inputs, ...parsedBody };
        } catch (e) {
          // If form-urlencoded
          const params = new URLSearchParams(bodyData);
          for (const [k, v] of params) {
            inputs[k] = v;
          }
        }
      }

      const N = inputs.N !== undefined ? parseFloat(inputs.N) : NaN;
      const P = inputs.P !== undefined ? parseFloat(inputs.P) : NaN;
      const K = inputs.K !== undefined ? parseFloat(inputs.K) : NaN;
      const temp = inputs.temperature !== undefined ? parseFloat(inputs.temperature) : NaN;
      const hum = inputs.humidity !== undefined ? parseFloat(inputs.humidity) : NaN;
      const ph = inputs.ph !== undefined ? parseFloat(inputs.ph) : NaN;
      const rain = inputs.rainfall !== undefined ? parseFloat(inputs.rainfall) : NaN;

      const result = cropModel.predictCrop(N, P, K, temp, hum, ph, rain);
      res.writeHead(result.success ? 200 : 400, {
        'Content-Type': 'application/json',
        'Cache-Control': 'no-cache, no-store, must-revalidate'
      });
      res.end(JSON.stringify(result, null, 2));
    });
    return;
  }

  // 4. GET /api/model - Return model architecture, metrics and metadata
  if (pathname === '/api/model' && req.method === 'GET') {
    const modelInfo = {
      model_name: cropModel.MODEL_NAME,
      model_version: cropModel.MODEL_VERSION,
      model_type: 'Embedded Decision Tree Classifier',
      deployment_type: 'Direct C/C++ Static PROGMEM Flash',
      num_classes: cropModel.CROP_CLASSES.length,
      num_features: cropModel.FEATURE_NAMES.length,
      total_nodes: 75,
      max_depth: 13,
      classes: cropModel.CROP_CLASSES,
      features: cropModel.FEATURE_NAMES.map(f => ({
        name: f,
        unit: cropModel.MODEL_LIMITS[f].unit,
        min: cropModel.MODEL_LIMITS[f].min,
        max: cropModel.MODEL_LIMITS[f].max
      })),
      feature_limits: cropModel.MODEL_LIMITS,
      metrics: {
        test_accuracy: 0.9795,
        cv_accuracy_mean: 0.9852,
        cv_accuracy_std: 0.0068,
        macro_f1: 0.9794,
        model_size_bytes: 1200,
        ram_usage_bytes: 0,
        inference_latency_us: 1
      },
      confusion_matrix: metricsData ? metricsData.confusion_matrix : []
    };

    res.writeHead(200, {
      'Content-Type': 'application/json',
      'Cache-Control': 'no-cache, no-store, must-revalidate'
    });
    res.end(JSON.stringify(modelInfo, null, 2));
    return;
  }

  // 5. POST /api/led - Toggle onboard LED
  if (pathname === '/api/led' && (req.method === 'POST' || req.method === 'GET')) {
    if (parsedUrl.query && parsedUrl.query.state !== undefined) {
      ledState = (parsedUrl.query.state === '1' || parsedUrl.query.state === 'true');
    } else {
      ledState = !ledState;
    }

    console.log(`[Mock ESP32] Onboard LED switched to: ${ledState ? 'ON' : 'OFF'}`);

    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify({ success: true, led: ledState }));
    return;
  }

  // 404
  res.writeHead(404, { 'Content-Type': 'text/plain' });
  res.end('404 Not Found\n');
});

server.listen(PORT, HOST, () => {
  console.log('====================================================');
  console.log(' ESP32 Soil Monitor - Mock Local HTTP Server');
  console.log(` Running on: http://localhost:${PORT}/`);
  console.log(` API URL:    http://localhost:${PORT}/api/readings`);
  console.log('====================================================');
});
