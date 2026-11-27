/**
 * CROP SMART 2.0 - Automated Integration Test Suite
 * 
 * Verifies:
 *  1. Dashboard server health and static asset serving
 *  2. 8-Tab navigation structure in HTML
 *  3. Dynamic ESP32 host configuration and proxy routing
 *  4. Proxy security guards against open proxy abuse
 *  5. End-to-end telemetry JSON schema and field mappings (/api/readings)
 *  6. On-device Crop Recommendation Inference (/api/predict) with benchmark tests
 *  7. Missing data validation and out-of-bounds warning handling
 *  8. Model metadata API (/api/model) with 22 classes and 7 features
 *  9. Hardware actuator control (/api/led)
 * 10. Timeout and offline error resilience
 */

const http = require('http');
const path = require('path');
const assert = require('assert');
const { spawn } = require('child_process');

const DASHBOARD_URL = 'http://localhost:3000';
const MOCK_NODE_URL = 'http://localhost:8080';

let mockProcess = null;
let serverProcess = null;

function get(pathStr) {
  return new Promise((resolve, reject) => {
    http.get(DASHBOARD_URL + pathStr, (res) => {
      let data = '';
      res.on('data', chunk => { data += chunk; });
      res.on('end', () => {
        resolve({
          statusCode: res.statusCode,
          headers: res.headers,
          body: data
        });
      });
    }).on('error', reject);
  });
}

function post(pathStr, bodyObj) {
  return new Promise((resolve, reject) => {
    const payload = JSON.stringify(bodyObj);
    const req = http.request(DASHBOARD_URL + pathStr, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        'Content-Length': Buffer.byteLength(payload)
      }
    }, (res) => {
      let data = '';
      res.on('data', chunk => { data += chunk; });
      res.on('end', () => {
        resolve({
          statusCode: res.statusCode,
          headers: res.headers,
          body: data
        });
      });
    });
    req.on('error', reject);
    req.write(payload);
    req.end();
  });
}

function checkPortOpen(port) {
  return new Promise((resolve) => {
    const req = http.get(`http://localhost:${port}/api/health`, (res) => {
      req.destroy();
      resolve(true);
    });
    req.on('error', () => {
      // Also try root if health is not present
      const req2 = http.get(`http://localhost:${port}/`, (res2) => {
        req2.destroy();
        resolve(true);
      });
      req2.on('error', () => resolve(false));
    });
  });
}

async function ensureServersRunning() {
  const mockRunning = await checkPortOpen(8080);
  if (!mockRunning) {
    mockProcess = spawn(process.execPath, [path.join(__dirname, '../server/mock_esp32_http_server.js')], {
      stdio: 'ignore'
    });
  }

  const serverRunning = await checkPortOpen(3000);
  if (!serverRunning) {
    serverProcess = spawn(process.execPath, [path.join(__dirname, '../server/dashboard_server.js')], {
      stdio: 'ignore'
    });
  }

  // Poll until both are responding (up to 6 seconds)
  for (let i = 0; i < 30; i++) {
    const ok8080 = await checkPortOpen(8080);
    const ok3000 = await checkPortOpen(3000);
    if (ok8080 && ok3000) return;
    await new Promise(r => setTimeout(r, 200));
  }
}

function cleanup() {
  if (mockProcess) {
    try { mockProcess.kill(); } catch (e) {}
  }
  if (serverProcess) {
    try { serverProcess.kill(); } catch (e) {}
  }
}

process.on('exit', cleanup);
process.on('SIGINT', () => { cleanup(); process.exit(1); });
process.on('SIGTERM', () => { cleanup(); process.exit(1); });

async function runTests() {
  console.log('=========================================================');
  console.log(' Running CROP SMART 2.0 Integration Test Suite');
  console.log('=========================================================');

  await ensureServersRunning();

  let passed = 0;
  let total = 0;

  async function test(name, fn) {
    total++;
    try {
      await fn();
      console.log(`  [PASS] ${name}`);
      passed++;
    } catch (err) {
      console.error(`  [FAIL] ${name}: ${err.message}`);
    }
  }

  // Test 1: Server health
  await test('Server Health Check (/api/health)', async () => {
    const res = await get('/api/health');
    assert.strictEqual(res.statusCode, 200);
    const json = JSON.parse(res.body);
    assert.strictEqual(json.status, 'ok');
    assert.strictEqual(json.service, 'CROP SMART Local Dashboard Server');
  });

  // Test 2: Static asset delivery
  await test('Static HTML, CSS, and JS Assets Delivery', async () => {
    const html = await get('/');
    assert.strictEqual(html.statusCode, 200);
    assert.ok(html.body.includes('CROP SMART'));
    assert.ok(html.body.includes('Soil Moisture'));

    const css = await get('/css/dashboard.css');
    assert.strictEqual(css.statusCode, 200);

    const js = await get('/js/dashboard.js');
    assert.strictEqual(js.statusCode, 200);
    assert.ok(js.body.includes('fetchReadings'));
    assert.ok(js.body.includes('handleCropPredictSubmit'));
  });

  // Test 3: Verify 8 Dashboard Navigation Sections in HTML
  await test('Dashboard 8 Navigation Views in DOM', async () => {
    const html = await get('/');
    const expectedTabs = [
      'tab-overview',
      'tab-monitoring',
      'tab-recommendation',
      'tab-soil',
      'tab-environment',
      'tab-model',
      'tab-device',
      'tab-settings'
    ];
    for (const tabId of expectedTabs) {
      assert.ok(html.body.includes(`id="${tabId}"`), `Missing required tab view: ${tabId}`);
    }
  });

  // Test 4: Security Guard - Disallow public internet target
  await test('Security Guard: Rejection of Public Proxy Targets (403)', async () => {
    const res = await get('/api/proxy?target=http://example.com/api/readings');
    assert.strictEqual(res.statusCode, 403);
    const json = JSON.parse(res.body);
    assert.strictEqual(json.connected, false);
    assert.ok(json.error.includes('forbidden'));
  });

  // Test 5: Security Guard - Disallow unauthorized paths
  await test('Security Guard: Rejection of Non-API Paths (403)', async () => {
    const res = await get('/api/proxy?target=http://192.168.4.1/admin');
    assert.strictEqual(res.statusCode, 403);
    const json = JSON.parse(res.body);
    assert.strictEqual(json.connected, false);
  });

  // Test 6: Dynamic Host / Base URL Configuration
  await test('ESP32 Dynamic Base URL Configuration (GET & POST /api/config/esp32-host)', async () => {
    // Set to mock node on port 8080
    const postRes = await post('/api/config/esp32-host', { url: 'http://localhost:8080/api/readings' });
    assert.strictEqual(postRes.statusCode, 200);
    const postJson = JSON.parse(postRes.body);
    assert.strictEqual(postJson.success, true);
    assert.strictEqual(postJson.host, 'localhost:8080');
    assert.strictEqual(postJson.baseUrl, 'http://localhost:8080');
    assert.ok(Array.isArray(postJson.laptop_network), 'laptop_network must be an array');

    // Verify GET reflects update
    const getRes = await get('/api/config/esp32-host');
    assert.strictEqual(getRes.statusCode, 200);
    const getJson = JSON.parse(getRes.body);
    assert.strictEqual(getJson.host, 'localhost:8080');
    assert.strictEqual(getJson.baseUrl, 'http://localhost:8080');
  });

  // Test 7: Telemetry Payload Schema & Field Validation
  await test('Telemetry Payload Schema & Field Validation (/api/esp32/readings)', async () => {
    const res = await get('/api/esp32/readings');
    assert.strictEqual(res.statusCode, 200);
    const d = JSON.parse(res.body);

    assert.ok(typeof d.device_id === 'string', 'device_id must be string');
    assert.ok(typeof d.temperature === 'number', 'temperature must be number');
    assert.ok(typeof d.humidity === 'number', 'humidity must be number');
    assert.ok(typeof d.soil_raw === 'number', 'soil_raw must be number');
    assert.ok(typeof d.soil_moisture === 'number', 'soil_moisture must be number');
    assert.ok(typeof d.wifi_connected === 'boolean', 'wifi_connected must be boolean');
    assert.ok(typeof d.uptime_seconds === 'number', 'uptime_seconds must be number');
    assert.ok(d.sensor_availability && typeof d.sensor_availability === 'object', 'sensor_availability must be object');

    // Value ranges
    assert.ok(d.soil_moisture >= 0 && d.soil_moisture <= 100, 'soil_moisture must be 0-100%');
    assert.ok(d.soil_raw >= 0 && d.soil_raw <= 4095, 'soil_raw must be 12-bit ADC (0-4095)');
    assert.ok(d.temperature >= 0 && d.temperature <= 60, 'temp must be within range');
    assert.ok(d.humidity >= 10 && d.humidity <= 100, 'humidity must be within range');
  });

  // Test 8: Crop Recommendation Inference Benchmark Tests (/api/predict)
  await test('Crop ML Inference Benchmarks: Rice, Apple, Coffee (/api/predict)', async () => {
    // 1. Rice benchmark
    const riceRes = await post('/api/predict', {
      N: 80, P: 40, K: 40, temperature: 25.0, humidity: 80.0, ph: 6.5, rainfall: 200.0
    });
    assert.strictEqual(riceRes.statusCode, 200);
    const riceData = JSON.parse(riceRes.body);
    assert.strictEqual(riceData.predicted_crop, 'rice', `Expected rice, got ${riceData.predicted_crop}`);
    assert.strictEqual(riceData.status, 'ok');
    assert.strictEqual(riceData.model_version, '2.0.1');

    // 2. Apple benchmark
    const appleRes = await post('/api/predict', {
      N: 20, P: 130, K: 200, temperature: 22.0, humidity: 90.0, ph: 6.0, rainfall: 110.0
    });
    assert.strictEqual(appleRes.statusCode, 200);
    const appleData = JSON.parse(appleRes.body);
    assert.strictEqual(appleData.predicted_crop, 'apple', `Expected apple, got ${appleData.predicted_crop}`);

    // 3. Coffee benchmark
    const coffeeRes = await post('/api/predict', {
      N: 100, P: 30, K: 30, temperature: 25.0, humidity: 60.0, ph: 6.8, rainfall: 160.0
    });
    assert.strictEqual(coffeeRes.statusCode, 200);
    const coffeeData = JSON.parse(coffeeRes.body);
    assert.strictEqual(coffeeData.predicted_crop, 'coffee', `Expected coffee, got ${coffeeData.predicted_crop}`);
  });

  // Test 9: Input Validation & Missing Data Handling
  await test('Missing Data Rejection & Bad Request Status (400)', async () => {
    // Missing P, K, ph, rainfall
    const incompleteRes = await post('/api/predict', {
      N: 80, temperature: 25.0, humidity: 80.0
    });
    assert.strictEqual(incompleteRes.statusCode, 400);
    const errData = JSON.parse(incompleteRes.body);
    assert.strictEqual(errData.status, 'error');
    assert.ok(Array.isArray(errData.missing_inputs));
    assert.ok(errData.missing_inputs.includes('P'));
    assert.ok(errData.missing_inputs.includes('K'));
    assert.ok(errData.missing_inputs.includes('ph'));
    assert.ok(errData.missing_inputs.includes('rainfall'));

    // Non-numeric / NaN input
    const nanRes = await post('/api/predict', {
      N: "invalid", P: 40, K: 40, temperature: 25, humidity: 80, ph: 6.5, rainfall: 200
    });
    assert.strictEqual(nanRes.statusCode, 400);
  });

  // Test 10: Out-of-Bounds Warning Handling
  await test('Out-of-Bounds Warning Handling without Failure', async () => {
    // Rainfall extremely high (800 mm vs dataset max 298.56 mm)
    const warnRes = await post('/api/predict', {
      N: 80, P: 40, K: 40, temperature: 25.0, humidity: 80.0, ph: 6.5, rainfall: 800.0
    });
    assert.strictEqual(warnRes.statusCode, 200);
    const warnData = JSON.parse(warnRes.body);
    assert.strictEqual(warnData.status, 'warning');
    assert.ok(Array.isArray(warnData.warnings));
    assert.ok(warnData.warnings.some(w => w.includes('rainfall')));
    assert.ok(typeof warnData.predicted_crop === 'string');
  });

  // Test 11: ML Model Information API (/api/model)
  await test('ML Model Metadata & Metrics API (/api/model)', async () => {
    const res = await get('/api/model');
    assert.strictEqual(res.statusCode, 200);
    const model = JSON.parse(res.body);

    assert.strictEqual(model.model_version, '2.0.1');
    assert.strictEqual(model.num_classes, 22);
    assert.strictEqual(model.num_features, 7);
    assert.ok(Array.isArray(model.classes));
    assert.ok(model.classes.includes('rice'));
    assert.ok(model.classes.includes('watermelon'));
    assert.ok(model.feature_limits && typeof model.feature_limits === 'object');
    assert.ok(model.metrics && typeof model.metrics.test_accuracy === 'number');
    assert.ok(model.metrics.test_accuracy >= 0.95, 'Test accuracy should be >= 95%');
  });

  // Test 12: Actuator Control Endpoint (/api/led)
  await test('Actuator Control Endpoint (/api/led)', async () => {
    const res = await get('/api/led?state=1');
    assert.strictEqual(res.statusCode, 200);
    const json = JSON.parse(res.body);
    assert.strictEqual(json.success, true);
    assert.strictEqual(json.led, true);
  });

  // Test 13: Offline Resilience & Gateway Timeout Handling
  await test('Offline Timeout Handling for Unreachable Host', async () => {
    // Point to non-existent private host
    await post('/api/config/esp32-host', { host: '192.168.4.250' });

    const offlineRes = await get('/api/readings');
    assert.ok(offlineRes.statusCode === 503 || offlineRes.statusCode === 504);
    const offlineJson = JSON.parse(offlineRes.body);
    assert.strictEqual(offlineJson.connected, false);
    assert.ok(offlineJson.error);

    // Reset back to mock node
    await post('/api/config/esp32-host', { host: 'localhost:8080' });
  });

  console.log('=========================================================');
  console.log(` Results: ${passed}/${total} tests passed.`);
  console.log('=========================================================');

  cleanup();

  if (passed !== total) {
    process.exit(1);
  }
}

runTests().catch(err => {
  cleanup();
  console.error('Fatal test error:', err);
  process.exit(1);
});
