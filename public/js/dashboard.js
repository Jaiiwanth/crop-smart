/**
 * CROP SMART — Smart Agriculture & Live Telemetry Client
 * Standalone offline execution for ESP32 DevKit V1 with on-device ML
 */

(function () {
  'use strict';

  // --- Configuration & Default Settings ---
  // When accessed directly on ESP32 AP (e.g. 192.168.4.1), use direct origin
  const isDirectEsp32 = window.location.hostname === '192.168.4.1' || 
                        window.location.port === '' || 
                        window.location.port === '80';
  const DEFAULT_IP = isDirectEsp32 ? window.location.origin : 'http://192.168.4.1';

  let esp32BaseUrl = localStorage.getItem('cropsmart_esp32_ip') || localStorage.getItem('uzhavan_esp32_ip') || DEFAULT_IP;
  let pollingIntervalMs = 2000;
  let pollTimer = null;
  let isFetching = false;
  let consecutiveFails = 0;
  let lastSuccessfulReadings = null;
  let activeTabId = 'overview';
  let tempManualOverride = false;
  let humManualOverride = false;
  let currentLedState = false;

  // History buffer for live sparkline & table
  const telemetryHistory = [];
  const MAX_HISTORY = 25;

  // Model & Agronomic Knowledge Base
  const CROP_PROFILES = {
    rice: "Paddy rice requires high water retention, heavy clay/loamy soil, warm temperatures (20-35°C), high humidity (>80%), and substantial rainfall/irrigation (150-300mm).",
    maize: "Maize thrives in well-drained fertile loamy soils with moderate nitrogen, warm growing seasons (18-27°C), and 50-100mm rainfall. Sensitive to waterlogging.",
    chickpea: "Chickpea is a cool-season pulse crop preferring neutral to slightly alkaline well-drained soil (pH 6.0-7.5), lower humidity (<40%), and low rainfall (60-90mm).",
    kidneybeans: "Requires mild cool climates (15-25°C), high soil organic matter, moderate rainfall (60-150mm), and slightly acidic to neutral pH (5.5-6.5).",
    pigeonpeas: "Drought-resistant deep-rooted legume. Adapts to deep well-drained soils, warm tropical temperatures (20-30°C), and low to moderate rainfall.",
    mothbeans: "Extremely drought-tolerant arid-zone pulse. Thrives in dry, sandy soils with low fertility, high heat, and minimal rainfall (30-80mm).",
    mungbean: "Short-duration warm-season pulse crop. Requires well-drained loams, warm weather (25-35°C), and moderate moisture. Highly beneficial for green manuring.",
    blackgram: "Demands well-drained fertile soils with good water-holding capacity, humid sub-tropical climates (25-35°C), and 60-100mm rainfall.",
    lentil: "Cool-climate pulse crop grown primarily in winter. Requires well-drained sandy loams, cool temperatures (15-22°C), and moderate moisture.",
    pomegranate: "Subtropical fruit tree favoring semi-arid climates, hot dry summers, sandy loam soils (pH 6.5-7.5), and moderate irrigation with high potassium.",
    banana: "Heavy consumer of potassium and nitrogen. Requires rich, moisture-retentive loamy soils (pH 6.0-7.5), high temperatures (25-35°C), and frequent irrigation.",
    mango: "Deep-rooted perennial requiring deep alluvial/lateritic soils, distinct dry winters for flowering, and warm summers (24-30°C).",
    grapes: "Requires well-drained gravelly or sandy loam soils, dry sunny ripening seasons, high potassium, and controlled irrigation (50-100mm).",
    watermelon: "Warm-season crop requiring rich sandy loam soils, warm sunny weather (>25°C), moderate nitrogen, and regulated moisture during fruit development.",
    muskmelon: "Thrives in warm, sunny, dry climates with long growing days. Prefers well-drained sandy soils and low relative humidity during ripening.",
    apple: "Temperate deciduous fruit requiring winter chilling (<7°C), rich well-drained soils with high phosphorus and potassium, and moderate rainfall (100-150mm).",
    orange: "Citrus tree preferring subtropical climates (20-32°C), well-drained sandy loam or alluvial soils (pH 6.0-7.5), and regular potassium-rich feeding.",
    papaya: "Fast-growing tropical plant requiring frost-free warmth (22-30°C), deep rich loams with excellent drainage, and high humidity.",
    coconut: "Tropical palm thriving in coastal sandy/alluvial soils with high potassium, high humidity (>70%), uniform warm temperatures, and abundant moisture.",
    cotton: "Major fiber crop demanding high nitrogen, warm climate, long frost-free periods (>200 days), black cotton soil (regur), and 60-100mm rainfall.",
    jute: "Golden fiber crop requiring warm humid monsoon weather (24-35°C, humidity >70%), alluvial river basin soils, and heavy rainfall (150-250mm).",
    coffee: "Shade-tolerant plantation crop requiring high rainfall (150-250mm), rich organic acidic soils (pH 5.0-6.5), and cool tropical highlands (15-28°C)."
  };

  const MODEL_LIMITS = {
    N: { min: 0, max: 140, unit: "kg/ha" },
    P: { min: 5, max: 145, unit: "kg/ha" },
    K: { min: 5, max: 205, unit: "kg/ha" },
    temperature: { min: 8.8, max: 43.7, unit: "°C" },
    humidity: { min: 14.3, max: 100.0, unit: "%" },
    ph: { min: 3.5, max: 9.9, unit: "pH" },
    rainfall: { min: 20.2, max: 298.6, unit: "mm" }
  };

  const PRESETS = {
    rice: { N: 90, P: 42, K: 43, temperature: 20.87, humidity: 82.00, ph: 6.50, rainfall: 202.93 },
    apple: { N: 20, P: 130, K: 200, temperature: 22.00, humidity: 92.00, ph: 5.80, rainfall: 110.00 },
    coffee: { N: 100, P: 30, K: 30, temperature: 25.00, humidity: 60.00, ph: 6.80, rainfall: 160.00 },
    cotton: { N: 120, P: 50, K: 20, temperature: 24.00, humidity: 80.00, ph: 7.00, rainfall: 80.00 },
    chickpea: { N: 40, P: 60, K: 80, temperature: 18.00, humidity: 17.00, ph: 7.30, rainfall: 80.00 },
    maize: { N: 80, P: 48, K: 20, temperature: 22.50, humidity: 65.00, ph: 6.20, rainfall: 70.00 }
  };

  // --- Helper to build target endpoint URL ---
  function getEndpointUrl(path) {
    let cleanBase = esp32BaseUrl.trim();
    if (!cleanBase.startsWith('http://') && !cleanBase.startsWith('https://')) {
      cleanBase = 'http://' + cleanBase;
    }
    cleanBase = cleanBase.replace(/\/+$/, '');

    // If running on local dev server (port 3000), use proxy to avoid browser private network blocks
    if (window.location.port === '3000' && !cleanBase.includes('localhost:3000')) {
      return `/api/proxy?target=${encodeURIComponent(cleanBase + path)}`;
    }
    return `${cleanBase}${path}`;
  }

  // --- Tab Navigation Switcher ---
  window.switchTab = function (tabId) {
    activeTabId = tabId;

    // 1. Hide all tab sections
    document.querySelectorAll('.tab-view').forEach(el => el.classList.remove('active'));
    const targetSection = document.getElementById('tab-' + tabId);
    if (targetSection) targetSection.classList.add('active');

    // 2. Update Left Sidebar items
    document.querySelectorAll('.nav-item').forEach(el => el.classList.remove('active'));
    const activeNav = document.getElementById('nav-' + tabId);
    if (activeNav) activeNav.classList.add('active');

    // 3. Update Left Icon Strip items
    document.querySelectorAll('.icon-strip-btn').forEach(el => el.classList.remove('active'));
    const activeStrip = document.getElementById('strip-' + tabId);
    if (activeStrip) activeStrip.classList.add('active');

    // 4. Update breadcrumbs and title
    const breadcrumb = document.getElementById('activeBreadcrumb');
    const pageHeading = document.getElementById('pageHeading');
    const titles = {
      overview: 'Overview',
      monitoring: 'Live Monitoring',
      recommendation: 'Crop Recommendation',
      soil: 'Soil Analytics',
      environment: 'Environmental Analytics',
      model: 'ML Model Information',
      device: 'Device Management',
      settings: 'Settings'
    };

    if (breadcrumb && titles[tabId]) breadcrumb.textContent = titles[tabId];
    if (pageHeading && titles[tabId]) pageHeading.textContent = `Smart Agriculture — ${titles[tabId]}`;

    // Close mobile drawer if open
    window.toggleSidebar(false);

    // If opening Model Info tab, lazy load model metadata
    if (tabId === 'model') {
      loadModelMetadata();
    }
  };

  // --- Mobile Sidebar Drawer Toggle ---
  window.toggleSidebar = function (open) {
    const sidebar = document.getElementById('sidebar');
    const overlay = document.getElementById('mobileOverlay');
    if (sidebar && overlay) {
      if (open) {
        sidebar.classList.add('open');
        overlay.classList.add('active');
      } else {
        sidebar.classList.remove('open');
        overlay.classList.remove('active');
      }
    }
  };

  // --- Save ESP32 Target Node Address ---
  window.saveEsp32Ip = function (newAddress) {
    if (!newAddress || !newAddress.trim()) return;
    esp32BaseUrl = newAddress.trim();
    localStorage.setItem('cropsmart_esp32_ip', esp32BaseUrl);

    // Sync input values across header and settings
    const headerInput = document.getElementById('ipInputHeader');
    const settingsInput = document.getElementById('ipInputSettings');
    if (headerInput) headerInput.value = esp32BaseUrl;
    if (settingsInput) settingsInput.value = esp32BaseUrl;

    consecutiveFails = 0;
    fetchReadings();
  };

  // --- Telemetry Polling Engine ---
  async function fetchReadings() {
    if (isFetching) return;
    isFetching = true;

    const controller = new AbortController();
    const timeoutId = setTimeout(() => controller.abort(), 2800);
    const endpoint = getEndpointUrl('/api/readings');

    try {
      const response = await fetch(endpoint, {
        signal: controller.signal,
        headers: { 'Accept': 'application/json' }
      });
      clearTimeout(timeoutId);

      if (!response.ok) throw new Error(`HTTP ${response.status}`);
      const data = await response.json();

      consecutiveFails = 0;
      lastSuccessfulReadings = data;
      renderTelemetry(data);
      updateConnectionStatus(true);
    } catch (err) {
      clearTimeout(timeoutId);
      consecutiveFails++;
      updateConnectionStatus(false);
      // Retain last known cached readings gracefully
      if (lastSuccessfulReadings) {
        renderTelemetry(lastSuccessfulReadings, true);
      }
    } finally {
      isFetching = false;
    }
  }

  function startPolling() {
    if (pollTimer) clearInterval(pollTimer);
    if (pollingIntervalMs > 0) {
      pollTimer = setInterval(fetchReadings, pollingIntervalMs);
    }
  }

  window.retryConnection = function () {
    consecutiveFails = 0;
    fetchReadings();
  };

  window.changePollInterval = function (newInterval) {
    pollingIntervalMs = parseInt(newInterval, 10);
    startPolling();
  };

  // --- Render Telemetry on Dashboard ---
  function renderTelemetry(data, isCached = false) {
    // 1. Soil Moisture
    const soilValEl = document.getElementById('topSoilVal');
    const soilStatusEl = document.getElementById('topSoilStatus');
    const soilRawEl = document.getElementById('topSoilRaw');
    const soilCard = document.getElementById('cardSoil');
    const gaugeSoilNum = document.getElementById('gaugeSoilNumber');
    const gaugeSoilLbl = document.getElementById('gaugeSoilLabel');
    const soilGaugeArc = document.getElementById('soilGaugeArc');
    const targetCurrentVal = document.getElementById('targetCurrentVal');
    const soilAnalyticsPercent = document.getElementById('soilAnalyticsPercent');
    const soilAnalyticsCondition = document.getElementById('soilAnalyticsCondition');
    const soilAnalyticsRaw = document.getElementById('soilAnalyticsRaw');
    const soilAnalyticsBand = document.getElementById('soilAnalyticsBand');
    const centerRawValue = document.getElementById('centerRawValue');

    if (soilCard) {
      if (isCached) soilCard.classList.add('stale');
      else soilCard.classList.remove('stale');
    }

    if (data.soil_moisture !== null && data.soil_moisture !== undefined) {
      const moisture = Math.round(data.soil_moisture);
      if (soilValEl) soilValEl.textContent = moisture;
      if (gaugeSoilNum) gaugeSoilNum.textContent = moisture + '%';
      if (targetCurrentVal) targetCurrentVal.textContent = moisture + '%';
      if (soilAnalyticsPercent) soilAnalyticsPercent.textContent = moisture + '%';

      let condition = 'Optimal';
      let band = 'Optimal (40-70%)';
      let strokeColor = 'var(--blue-accent)';

      if (moisture < 25) {
        condition = 'Dry Root Zone';
        band = 'Dry (<25%)';
        strokeColor = 'var(--amber)';
      } else if (moisture > 75) {
        condition = 'Saturated / Wet';
        band = 'Wet (>75%)';
        strokeColor = 'var(--blue-hover)';
      } else {
        strokeColor = 'var(--emerald)';
      }

      if (soilStatusEl) soilStatusEl.textContent = condition;
      if (gaugeSoilLbl) gaugeSoilLbl.textContent = condition;
      if (soilAnalyticsCondition) soilAnalyticsCondition.textContent = condition;
      if (soilAnalyticsBand) soilAnalyticsBand.textContent = band;

      // Update semicircular gauge stroke
      if (soilGaugeArc) {
        const offset = 251.327 - (moisture / 100) * 251.327;
        soilGaugeArc.style.strokeDashoffset = offset;
        soilGaugeArc.style.stroke = strokeColor;
      }
    } else {
      if (soilValEl) soilValEl.textContent = '--';
      if (soilStatusEl) soilStatusEl.textContent = 'Probe Disconnected';
      if (gaugeSoilNum) gaugeSoilNum.textContent = '--%';
      if (gaugeSoilLbl) gaugeSoilLbl.textContent = 'Disconnected';
      if (soilAnalyticsPercent) soilAnalyticsPercent.textContent = '--';
    }

    if (data.soil_raw !== undefined) {
      if (soilRawEl) soilRawEl.textContent = data.soil_raw;
      if (centerRawValue) centerRawValue.textContent = data.soil_raw;
      if (soilAnalyticsRaw) soilAnalyticsRaw.textContent = data.soil_raw;
    }

    // 2. Ambient Temperature (DHT11)
    const tempValEl = document.getElementById('topTempVal');
    const tempStatusEl = document.getElementById('topTempStatus');
    const tempCard = document.getElementById('cardTemp');
    const envAnalyticsTemp = document.getElementById('envAnalyticsTemp');

    if (tempCard) {
      if (isCached) tempCard.classList.add('stale');
      else tempCard.classList.remove('stale');
    }

    if (data.temperature !== null && data.temperature !== undefined) {
      const temp = parseFloat(data.temperature).toFixed(1);
      if (tempValEl) tempValEl.textContent = temp;
      if (tempStatusEl) tempStatusEl.textContent = temp > 32 ? 'High Heat' : (temp < 15 ? 'Cool' : 'Optimal');
      if (envAnalyticsTemp) envAnalyticsTemp.textContent = temp;

      // Auto-populate Crop Recommendation form if not manually overridden
      if (!tempManualOverride) {
        const inputTemp = document.getElementById('inputTemp');
        const tagSourceTemp = document.getElementById('tagSourceTemp');
        if (inputTemp) inputTemp.value = temp;
        if (tagSourceTemp) {
          tagSourceTemp.textContent = 'DHT11 Sensor';
          tagSourceTemp.className = 'source-tag sensor-tag';
        }
      }
    } else {
      if (tempValEl) tempValEl.textContent = '--';
      if (tempStatusEl) tempStatusEl.textContent = 'Unavailable';
      if (envAnalyticsTemp) envAnalyticsTemp.textContent = '--';
    }

    // 3. Air Humidity (DHT11)
    const humValEl = document.getElementById('topHumVal');
    const humStatusEl = document.getElementById('topHumStatus');
    const humCard = document.getElementById('cardHum');
    const gaugeHumNum = document.getElementById('gaugeHumNumber');
    const humGaugeArc = document.getElementById('humGaugeArc');
    const envAnalyticsHum = document.getElementById('envAnalyticsHum');
    const envAnalyticsVpd = document.getElementById('envAnalyticsVpd');

    if (humCard) {
      if (isCached) humCard.classList.add('stale');
      else humCard.classList.remove('stale');
    }

    if (data.humidity !== null && data.humidity !== undefined) {
      const hum = parseFloat(data.humidity).toFixed(1);
      if (humValEl) humValEl.textContent = hum;
      if (humStatusEl) humStatusEl.textContent = hum > 70 ? 'Humid' : (hum < 40 ? 'Arid' : 'Comfortable');
      if (gaugeHumNum) gaugeHumNum.textContent = Math.round(hum) + '%';
      if (envAnalyticsHum) envAnalyticsHum.textContent = hum;

      if (humGaugeArc) {
        const offset = 251.327 - (hum / 100) * 251.327;
        humGaugeArc.style.strokeDashoffset = offset;
      }

      // Compute Vapor Pressure Deficit (VPD) in kPa
      if (data.temperature !== null) {
        const t = parseFloat(data.temperature);
        const svp = 0.61078 * Math.exp((17.27 * t) / (t + 237.3));
        const avp = svp * (parseFloat(hum) / 100);
        const vpd = Math.max(0, svp - avp).toFixed(2);
        if (envAnalyticsVpd) envAnalyticsVpd.textContent = vpd;
      }

      // Auto-populate Crop Recommendation form if not manually overridden
      if (!humManualOverride) {
        const inputHum = document.getElementById('inputHum');
        const tagSourceHum = document.getElementById('tagSourceHum');
        if (inputHum) inputHum.value = hum;
        if (tagSourceHum) {
          tagSourceHum.textContent = 'DHT11 Sensor';
          tagSourceHum.className = 'source-tag sensor-tag';
        }
      }
    } else {
      if (humValEl) humValEl.textContent = '--';
      if (humStatusEl) humStatusEl.textContent = 'Unavailable';
      if (gaugeHumNum) gaugeHumNum.textContent = '--%';
      if (envAnalyticsHum) envAnalyticsHum.textContent = '--';
    }

    // 4. Update Uptime & Connected Stations
    const diagUptime = document.getElementById('diagUptime');
    const diagConnected = document.getElementById('diagConnectedClients');
    if (data.uptime_seconds !== undefined && diagUptime) {
      const s = data.uptime_seconds;
      const mins = Math.floor(s / 60);
      const hrs = Math.floor(mins / 60);
      diagUptime.textContent = `${hrs}h ${mins % 60}m ${s % 60}s`;
    }
    if (data.connected_clients !== undefined && diagConnected) {
      diagConnected.textContent = data.connected_clients;
    }

    // 5. Append to history buffer & update sparkline
    if (!isCached) {
      const now = new Date();
      const timeStr = now.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', second: '2-digit' });
      telemetryHistory.unshift({
        time: timeStr,
        soil: data.soil_moisture !== null ? data.soil_moisture : '--',
        raw: data.soil_raw !== undefined ? data.soil_raw : '--',
        temp: data.temperature !== null ? data.temperature : '--',
        hum: data.humidity !== null ? data.humidity : '--',
        status: data.wifi_connected ? 'Valid' : 'Cached'
      });
      if (telemetryHistory.length > MAX_HISTORY) telemetryHistory.pop();

      updateHistoryChart();
      updateTelemetryTable();
    }

    // 6. Last updated badge
    const badge = document.getElementById('lastUpdatedBadge');
    if (badge) {
      const now = new Date();
      badge.textContent = `Updated ${now.toLocaleTimeString()}`;
    }
  }

  // --- Connection Status Management ---
  function updateConnectionStatus(online) {
    const dot = document.getElementById('sidebarStatusDot');
    const text = document.getElementById('sidebarStatusText');
    const banner = document.getElementById('staleBanner');
    const overviewTag = document.getElementById('overviewTagStatus');

    if (online) {
      if (dot) dot.className = 'status-dot-circle online';
      if (text) text.textContent = 'ESP32 Online';
      if (banner) banner.classList.remove('visible');
      if (overviewTag) {
        overviewTag.textContent = 'Online';
        overviewTag.className = 'tag-status-pill green-pill';
      }
    } else {
      if (dot) dot.className = 'status-dot-circle offline';
      if (text) text.textContent = 'Disconnected';
      if (banner) banner.classList.add('visible');
      if (overviewTag) {
        overviewTag.textContent = 'Disconnected';
        overviewTag.className = 'tag-status-pill amber-pill';
      }
    }
  }

  // --- Historical Sparkline Chart ---
  function updateHistoryChart() {
    const soilPath = document.getElementById('chartSoilPath');
    const tempPath = document.getElementById('chartTempPath');
    const humPath = document.getElementById('chartHumPath');
    const emptyMsg = document.getElementById('chartEmptyMessage');
    const sampleCount = document.getElementById('chartSampleCount');

    if (telemetryHistory.length < 2) {
      if (emptyMsg) emptyMsg.style.display = 'block';
      return;
    }
    if (emptyMsg) emptyMsg.style.display = 'none';
    if (sampleCount) sampleCount.textContent = `${telemetryHistory.length} samples`;

    const w = 500;
    const h = 130;
    const n = telemetryHistory.length;
    const stepX = w / (n - 1);

    let dSoil = '';
    let dTemp = '';
    let dHum = '';

    for (let i = 0; i < n; i++) {
      const idx = n - 1 - i; // chronological order
      const pt = telemetryHistory[idx];
      const x = (i * stepX).toFixed(1);

      if (pt.soil !== '--') {
        const ySoil = (h - (pt.soil / 100) * (h - 20) - 10).toFixed(1);
        dSoil += (dSoil === '' ? 'M' : 'L') + `${x},${ySoil} `;
      }
      if (pt.temp !== '--') {
        // Temperature range 0-50 C
        const yTemp = (h - (Math.min(50, Math.max(0, pt.temp)) / 50) * (h - 20) - 10).toFixed(1);
        dTemp += (dTemp === '' ? 'M' : 'L') + `${x},${yTemp} `;
      }
      if (pt.hum !== '--') {
        const yHum = (h - (pt.hum / 100) * (h - 20) - 10).toFixed(1);
        dHum += (dHum === '' ? 'M' : 'L') + `${x},${yHum} `;
      }
    }

    if (soilPath) soilPath.setAttribute('d', dSoil);
    if (tempPath) tempPath.setAttribute('d', dTemp);
    if (humPath) humPath.setAttribute('d', dHum);
  }

  // --- Update Telemetry Log Table ---
  function updateTelemetryTable() {
    const tbody = document.getElementById('telemetryTableBody');
    if (!tbody) return;

    if (telemetryHistory.length === 0) {
      tbody.innerHTML = '<tr><td colspan="6" class="text-center-muted">No telemetry records logged yet.</td></tr>';
      return;
    }

    let rowsHtml = '';
    for (const rec of telemetryHistory.slice(0, 15)) {
      rowsHtml += `
        <tr>
          <td><code>${rec.time}</code></td>
          <td><strong>${rec.soil}%</strong></td>
          <td>${rec.raw}</td>
          <td>${rec.temp} °C</td>
          <td>${rec.hum}%</td>
          <td><span class="tag-status-pill ${rec.status === 'Valid' ? 'green-pill' : 'blue-pill'}">${rec.status}</span></td>
        </tr>
      `;
    }
    tbody.innerHTML = rowsHtml;
  }

  window.clearTelemetryHistory = function () {
    telemetryHistory.length = 0;
    updateHistoryChart();
    updateTelemetryTable();
  };

  // --- Manual Override Toggles for Temp / Humidity ---
  window.toggleTempOverride = function () {
    tempManualOverride = !tempManualOverride;
    const tag = document.getElementById('tagSourceTemp');
    const btn = document.getElementById('btnToggleTempOverride');
    if (tempManualOverride) {
      if (tag) { tag.textContent = 'Manual Override'; tag.className = 'source-tag manual-tag'; }
      if (btn) btn.textContent = 'Auto-Sync';
    } else {
      if (tag) { tag.textContent = 'DHT11 Sensor'; tag.className = 'source-tag sensor-tag'; }
      if (btn) btn.textContent = 'Override';
      if (lastSuccessfulReadings && lastSuccessfulReadings.temperature) {
        document.getElementById('inputTemp').value = lastSuccessfulReadings.temperature;
      }
    }
  };

  window.toggleHumOverride = function () {
    humManualOverride = !humManualOverride;
    const tag = document.getElementById('tagSourceHum');
    const btn = document.getElementById('btnToggleHumOverride');
    if (humManualOverride) {
      if (tag) { tag.textContent = 'Manual Override'; tag.className = 'source-tag manual-tag'; }
      if (btn) btn.textContent = 'Auto-Sync';
    } else {
      if (tag) { tag.textContent = 'DHT11 Sensor'; tag.className = 'source-tag sensor-tag'; }
      if (btn) btn.textContent = 'Override';
      if (lastSuccessfulReadings && lastSuccessfulReadings.humidity) {
        document.getElementById('inputHum').value = lastSuccessfulReadings.humidity;
      }
    }
  };

  // --- Apply Preset Benchmark Profiles ---
  window.applyCropPreset = function (cropKey) {
    const preset = PRESETS[cropKey];
    if (!preset) return;

    document.getElementById('inputN').value = preset.N;
    document.getElementById('inputP').value = preset.P;
    document.getElementById('inputK').value = preset.K;
    document.getElementById('inputTemp').value = preset.temperature;
    document.getElementById('inputHum').value = preset.humidity;
    document.getElementById('inputPh').value = preset.ph;
    document.getElementById('inputRain').value = preset.rainfall;

    // Switch temperature & humidity tags to manual since preset is simulated
    tempManualOverride = true;
    humManualOverride = true;
    const tagT = document.getElementById('tagSourceTemp');
    const tagH = document.getElementById('tagSourceHum');
    if (tagT) { tagT.textContent = 'Preset Profile'; tagT.className = 'source-tag manual-tag'; }
    if (tagH) { tagH.textContent = 'Preset Profile'; tagH.className = 'source-tag manual-tag'; }

    validateInputsRealtime();
  };

  window.resetCropForm = function () {
    document.getElementById('inputN').value = '';
    document.getElementById('inputP').value = '';
    document.getElementById('inputK').value = '';
    document.getElementById('inputPh').value = '';
    document.getElementById('inputRain').value = '';

    tempManualOverride = false;
    humManualOverride = false;
    if (lastSuccessfulReadings) {
      if (lastSuccessfulReadings.temperature) document.getElementById('inputTemp').value = lastSuccessfulReadings.temperature;
      if (lastSuccessfulReadings.humidity) document.getElementById('inputHum').value = lastSuccessfulReadings.humidity;
    }

    const tagT = document.getElementById('tagSourceTemp');
    const tagH = document.getElementById('tagSourceHum');
    if (tagT) { tagT.textContent = 'DHT11 Sensor'; tagT.className = 'source-tag sensor-tag'; }
    if (tagH) { tagH.textContent = 'DHT11 Sensor'; tagH.className = 'source-tag sensor-tag'; }

    document.getElementById('predictionResultArea').style.display = 'none';
  };

  // --- Realtime Input Range Validation ---
  function validateInputsRealtime() {
    const fields = ['N', 'P', 'K', 'Temp', 'Hum', 'Ph', 'Rain'];
    const keys = ['N', 'P', 'K', 'temperature', 'humidity', 'ph', 'rainfall'];

    fields.forEach((f, i) => {
      const inputEl = document.getElementById('input' + f);
      const warnEl = document.getElementById('warn' + f);
      if (!inputEl || !warnEl) return;

      const val = parseFloat(inputEl.value);
      const lim = MODEL_LIMITS[keys[i]];

      if (!isNaN(val) && (val < lim.min || val > lim.max)) {
        warnEl.textContent = `Outside training range [${lim.min} - ${lim.max} ${lim.unit}]`;
        warnEl.style.display = 'block';
      } else {
        warnEl.style.display = 'none';
      }
    });
  }

  // --- Crop Recommendation Form Submission (POST /api/predict) ---
  window.handleCropPredictSubmit = async function (e) {
    e.preventDefault();

    const n = parseFloat(document.getElementById('inputN').value);
    const p = parseFloat(document.getElementById('inputP').value);
    const k = parseFloat(document.getElementById('inputK').value);
    const temp = parseFloat(document.getElementById('inputTemp').value);
    const hum = parseFloat(document.getElementById('inputHum').value);
    const ph = parseFloat(document.getElementById('inputPh').value);
    const rain = parseFloat(document.getElementById('inputRain').value);

    if (isNaN(n) || isNaN(p) || isNaN(k) || isNaN(temp) || isNaN(hum) || isNaN(ph) || isNaN(rain)) {
      alert("Please enter valid numeric values for all seven model features.");
      return;
    }

    const btn = document.getElementById('btnPredictCrop');
    const spinner = document.getElementById('btnPredictSpinner');
    const btnText = document.getElementById('btnPredictText');

    if (btn) btn.disabled = true;
    if (spinner) spinner.style.display = 'inline-block';
    if (btnText) btnText.textContent = 'Predicting on ESP32...';

    const payload = {
      N: n,
      P: p,
      K: k,
      temperature: temp,
      humidity: hum,
      ph: ph,
      rainfall: rain
    };

    const endpoint = getEndpointUrl('/api/predict');

    try {
      const response = await fetch(endpoint, {
        method: 'POST',
        headers: {
          'Content-Type': 'application/json',
          'Accept': 'application/json'
        },
        body: JSON.stringify(payload)
      });

      const res = await response.json();

      if (!response.ok || !res.success) {
        throw new Error(res.error || `HTTP ${response.status}`);
      }

      renderPredictionResult(res);
    } catch (err) {
      alert(`Prediction failed: ${err.message}. Ensure ESP32 is online at ${esp32BaseUrl}`);
    } finally {
      if (btn) btn.disabled = false;
      if (spinner) spinner.style.display = 'none';
      if (btnText) btnText.textContent = 'Predict Optimal Crop on ESP32';
    }
  };

  // --- Render Prediction Result ---
  function renderPredictionResult(res) {
    const area = document.getElementById('predictionResultArea');
    const cropNameEl = document.getElementById('resCropName');
    const purityScoreEl = document.getElementById('resPurityScore');
    const modelVersionEl = document.getElementById('resModelVersion');
    const pathDepthEl = document.getElementById('resPathDepth');
    const profileEl = document.getElementById('resCropProfile');
    const warningsBox = document.getElementById('resWarningsBox');
    const warningsList = document.getElementById('resWarningsList');
    const topCropVal = document.getElementById('topCropVal');

    if (!area) return;

    const crop = res.predicted_crop.toLowerCase();
    if (cropNameEl) cropNameEl.textContent = res.predicted_crop;
    if (topCropVal) topCropVal.textContent = res.predicted_crop.toUpperCase();

    if (purityScoreEl) {
      const pct = Math.round((res.prediction_score || 1.0) * 100);
      purityScoreEl.textContent = pct + '%';
    }

    if (modelVersionEl) modelVersionEl.textContent = res.model_name || 'CROP-SMART-CropDecisionTree-v2.0';
    if (pathDepthEl) pathDepthEl.textContent = `${res.path_depth || 7} decisions`;

    // Agronomic description
    if (profileEl) {
      const profile = CROP_PROFILES[crop] || 
        `${res.predicted_crop} is recommended based on the provided NPK values, soil pH, ambient temperature, humidity, and rainfall.`;
      profileEl.innerHTML = `<strong>Agronomic Guide for ${res.predicted_crop.toUpperCase()}:</strong> ${profile}`;
    }

    // Warnings list
    if (warningsBox && warningsList) {
      if (res.warnings && res.warnings.length > 0) {
        warningsList.innerHTML = res.warnings.map(w => `<li>${w}</li>`).join('');
        warningsBox.style.display = 'block';
      } else {
        warningsBox.style.display = 'none';
      }
    }

    area.style.display = 'block';
    area.scrollIntoView({ behavior: 'smooth', block: 'nearest' });
  }

  // --- Lazy Load Model Metadata & Confusion Matrix ---
  let modelLoaded = false;
  async function loadModelMetadata() {
    if (modelLoaded) return;

    const cropsListEl = document.getElementById('supportedCropsList');
    const matrixEl = document.getElementById('confusionMatrixContainer');

    const endpoint = getEndpointUrl('/api/model');

    try {
      const resp = await fetch(endpoint);
      const data = await resp.json();

      // Render supported crops
      if (cropsListEl && data.classes) {
        cropsListEl.innerHTML = data.classes
          .map(c => `<span class="crop-tag-pill">${c}</span>`)
          .join('');
      }

      // Render confusion matrix if available
      if (matrixEl && data.confusion_matrix && data.classes) {
        renderConfusionMatrix(data.classes, data.confusion_matrix);
      }

      modelLoaded = true;
    } catch (e) {
      // Fallback: render default 22 classes
      if (cropsListEl) {
        cropsListEl.innerHTML = Object.keys(CROP_PROFILES)
          .map(c => `<span class="crop-tag-pill">${c}</span>`)
          .join('');
      }
    }
  }

  function renderConfusionMatrix(classes, matrix) {
    const container = document.getElementById('confusionMatrixContainer');
    if (!container) return;

    let html = '<table class="matrix-table"><thead><tr><th>Actual / Predicted</th>';
    for (const c of classes) {
      html += `<th>${c.substring(0, 4)}</th>`;
    }
    html += '</tr></thead><tbody>';

    for (let r = 0; r < matrix.length; r++) {
      html += `<tr><th>${classes[r]}</th>`;
      for (let c = 0; c < matrix[r].length; c++) {
        const val = matrix[r][c];
        let cellClass = 'matrix-cell-zero';
        if (r === c && val > 0) cellClass = 'matrix-cell-match';
        else if (r !== c && val > 0) cellClass = 'matrix-cell-miss';
        html += `<td class="${cellClass}">${val}</td>`;
      }
      html += '</tr>';
    }
    html += '</tbody></table>';
    container.innerHTML = html;
  }

  // --- Onboard LED Remote Toggle (POST /api/led) ---
  window.toggleLed = async function () {
    const endpoint = getEndpointUrl(`/api/led?state=${currentLedState ? 0 : 1}`);
    try {
      const resp = await fetch(endpoint, { method: 'POST' });
      const data = await resp.json();
      currentLedState = data.led;
      const statusText = document.getElementById('deviceLedStatusText');
      if (statusText) statusText.textContent = `Current state: ${currentLedState ? 'ON' : 'OFF'}`;
    } catch (e) {
      alert("Failed to toggle ESP32 LED. Check device connection.");
    }
  };

  // --- Settings Reset ---
  window.resetAllSettings = function () {
    if (confirm("Reset all stored ESP32 settings and clear telemetry history?")) {
      localStorage.removeItem('cropsmart_esp32_ip');
      localStorage.removeItem('uzhavan_esp32_ip');
      window.location.reload();
    }
  };

  // --- Initialization ---
  document.addEventListener('DOMContentLoaded', () => {
    // Populate header & settings inputs
    const headerInput = document.getElementById('ipInputHeader');
    const settingsInput = document.getElementById('ipInputSettings');
    if (headerInput) headerInput.value = esp32BaseUrl;
    if (settingsInput) settingsInput.value = esp32BaseUrl;

    // Attach input listeners for realtime bounds checking
    ['N', 'P', 'K', 'Temp', 'Hum', 'Ph', 'Rain'].forEach(f => {
      const el = document.getElementById('input' + f);
      if (el) el.addEventListener('input', validateInputsRealtime);
    });

    // Start live polling
    fetchReadings();
    startPolling();
  });

})();
