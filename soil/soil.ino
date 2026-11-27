/*
 * ==============================================================================
 * CROP SMART — Smart Soil Monitoring & Agriculture IoT Dashboard
 *
 * Hardware Pinout (ESP32 DevKit V1):
 *  - DHT11 Temperature & Humidity Sensor : GPIO 4 (Digital I/O)
 *  - Capacitive Soil Moisture Sensor     : GPIO 34 (ADC1 Channel 6)
 *  - Onboard Status & Control LED        : GPIO 2 (Digital Output)
 *
 * Architecture:
 *  - Direct HTTP server on Port 80 (No MQTT, no WebSockets, no external backend).
 *  - Serves enterprise-grade responsive dashboard matching design reference at GET /
 *  - Exposes live sensor JSON data at GET /api/readings
 *  - Remote LED hardware toggle at POST /api/led
 * ==============================================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>
#include <math.h>
#include "crop_model.h"

// ==============================================================================
// 1. WI-FI CONFIGURATION
// Configure your 2.4 GHz Wi-Fi SSID and Password here.
// ==============================================================================
const char* WIFI_SSID     = "soil";
const char* WIFI_PASSWORD = "12345678";

// ==============================================================================
// 2. HARDWARE PIN DEFINITIONS
// ==============================================================================
#define DHT_PIN     4       // DHT11 Data line
#define DHT_TYPE    DHT11
#define SOIL_PIN    34      // ADC1 Channel 6 (analogRead safe with active Wi-Fi)
#define LED_PIN     2       // Onboard blue status LED

// ==============================================================================
// 3. SENSOR CALIBRATION PARAMETERS
// ==============================================================================
const int SOIL_DRY_VALUE  = 3000;   // Raw ADC in dry air (~0% moisture)
const int SOIL_WET_VALUE  = 1300;   // Raw ADC in water (~100% moisture)

// ==============================================================================
// 4. DEVICE IDENTIFIER & HTTP SERVER
// ==============================================================================
const char* DEVICE_ID = "CROP-SMART-ESP32";

DHT dht(DHT_PIN, DHT_TYPE);
WebServer server(80);

// ==============================================================================
// 5. RUNTIME STATE VARIABLES
// ==============================================================================
float temperatureC = NAN;
float humidity = NAN;

int soilRaw = 0;
int soilPercent = 0;
bool soilValid = false;

unsigned long lastSensorRead = 0;
unsigned long lastWiFiAttempt = 0;
bool ledState = false;

// ==============================================================================
// 6. ENTERPRISE REDESIGNED DASHBOARD (Stored in PROGMEM flash)
// Closely matches the reference dashboard layout:
//  - Clean white & light-gray canvas (#F8F9FA)
//  - Fixed left icon-strip and navigation sidebar
//  - Compact header with breadcrumbs and live status badge
//  - Three prominent summary cards
//  - Custom SVG semicircular moisture & humidity gauges
//  - Centered "ESP32 Device Connection" action banner
//  - Session trend history chart with empty-state handling
//  - Completely self-contained: zero external CDNs, 100% offline-ready
// ==============================================================================
const char DASHBOARD[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
  <meta name="theme-color" content="#10B981">
  <title>CROP SMART — Smart Agriculture</title>
  <style>
/* ==============================================================================
   CROP SMART — Smart Agriculture & Soil Monitoring Stylesheet
   Color Palette: Enterprise Clean Canvas (#F8F9FA), Pure White (#FFFFFF),
   Dark Navy Typography (#111827), Emerald Green (#10B981), Forest Green (#059669)
   ============================================================================== */

:root {
  --bg-canvas: #F8F9FA;
  --card-bg: #FFFFFF;
  --border-subtle: #EAECF0;
  --border-card: #E5E7EB;
  --text-navy: #111827;
  --text-heading: #1F2937;
  --text-muted: #6B7280;
  --text-light: #9CA3AF;
  
  --blue-accent: #3B82F6;
  --blue-hover: #2563EB;
  --blue-subtle: #EFF6FF;
  --blue-border: #DBEAFE;
  --blue-track: #E0F2FE;
  
  --emerald: #10B981;
  --emerald-hover: #059669;
  --emerald-dark: #047857;
  --emerald-bg: #ECFDF5;
  --emerald-border: #A7F3D0;
  --emerald-glow: rgba(16, 185, 129, 0.25);
  
  --purple: #8B5CF6;
  --purple-bg: #F5F3FF;
  --purple-border: #DDD6FE;
  
  --amber: #F59E0B;
  --amber-bg: #FFFBEB;
  --amber-border: #FDE68A;
  
  --rose: #EF4444;
  --rose-bg: #FEF2F2;
  --rose-border: #FECACA;
  
  --sidebar-width: 240px;
  --iconstrip-width: 56px;
  --radius-sm: 8px;
  --radius-md: 12px;
  --radius-lg: 16px;
  --shadow-card: 0 1px 3px rgba(16, 24, 40, 0.05), 0 1px 2px rgba(16, 24, 40, 0.03);
  --shadow-hover: 0 4px 12px rgba(16, 24, 40, 0.08);
}

* {
  box-sizing: border-box;
  margin: 0;
  padding: 0;
  -webkit-tap-highlight-color: transparent;
}

body {
  font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif;
  background-color: var(--bg-canvas);
  color: var(--text-navy);
  display: flex;
  min-height: 100vh;
  overflow-x: hidden;
}

/* -------------------------------------------------------------
   1. Leftmost Icon Strip (56px)
   ------------------------------------------------------------- */
.icon-strip {
  width: var(--iconstrip-width);
  background: #FFFFFF;
  border-right: 1px solid var(--border-subtle);
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: space-between;
  padding: 16px 0;
  flex-shrink: 0;
  z-index: 30;
}

.icon-strip-top, .icon-strip-bottom {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 14px;
}

.brand-mark {
  width: 36px;
  height: 36px;
  border-radius: 10px;
  background: linear-gradient(135deg, #10B981, #047857);
  color: #FFFFFF;
  display: flex;
  align-items: center;
  justify-content: center;
  box-shadow: 0 2px 8px var(--emerald-glow);
  cursor: pointer;
  transition: transform 0.2s ease, box-shadow 0.2s ease;
}

.brand-mark:hover {
  transform: scale(1.05);
  box-shadow: 0 4px 12px var(--emerald-glow);
}

.icon-strip-btn {
  width: 36px;
  height: 36px;
  border-radius: 8px;
  display: flex;
  align-items: center;
  justify-content: center;
  color: var(--text-muted);
  cursor: pointer;
  border: none;
  background: transparent;
  transition: all 0.15s ease;
}

.icon-strip-btn:hover {
  background: var(--emerald-bg);
  color: var(--emerald-hover);
}

.icon-strip-btn.active {
  background: var(--emerald-bg);
  color: var(--emerald-hover);
  box-shadow: inset 0 0 0 1px var(--emerald-border);
}

.user-avatar-pill {
  width: 32px;
  height: 32px;
  border-radius: 50%;
  background: var(--emerald-bg);
  color: var(--emerald-hover);
  font-weight: 700;
  font-size: 0.75rem;
  display: flex;
  align-items: center;
  justify-content: center;
  border: 1px solid var(--emerald-border);
}

/* -------------------------------------------------------------
   2. Left Navigation Sidebar (240px)
   ------------------------------------------------------------- */
.sidebar {
  width: var(--sidebar-width);
  background: #FFFFFF;
  border-right: 1px solid var(--border-subtle);
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  padding: 20px 14px;
  flex-shrink: 0;
  z-index: 25;
  transition: transform 0.25s ease;
}

.sidebar-header {
  padding: 0 8px 16px 8px;
  border-bottom: 1px solid #F3F4F6;
  margin-bottom: 16px;
}

.sidebar-title {
  font-size: 0.95rem;
  font-weight: 700;
  color: var(--text-navy);
  display: flex;
  align-items: center;
  justify-content: space-between;
}

.sidebar-subtitle {
  font-size: 0.75rem;
  color: var(--text-light);
  margin-top: 2px;
}

.badge-ai-pill {
  font-size: 0.65rem;
  font-weight: 700;
  padding: 2px 6px;
  border-radius: 12px;
  background: var(--emerald-bg);
  color: var(--emerald);
  border: 1px solid var(--emerald-border);
}

.nav-section-title {
  font-size: 0.7rem;
  font-weight: 700;
  color: var(--text-light);
  text-transform: uppercase;
  letter-spacing: 0.05em;
  padding: 10px 10px 6px 10px;
}

.nav-list {
  list-style: none;
  display: flex;
  flex-direction: column;
  gap: 2px;
}

.nav-item {
  display: flex;
  align-items: center;
  gap: 10px;
  padding: 8px 10px;
  font-size: 0.85rem;
  font-weight: 500;
  color: var(--text-muted);
  text-decoration: none;
  border-radius: var(--radius-sm);
  cursor: pointer;
  transition: all 0.15s ease;
}

.nav-item svg {
  width: 17px;
  height: 17px;
  flex-shrink: 0;
  stroke-width: 2;
}

.nav-item:hover {
  background: #F9FAFB;
  color: var(--text-navy);
}

.nav-item.active {
  background: var(--emerald-bg);
  color: var(--emerald-hover);
  font-weight: 600;
}

.nav-item.active svg {
  stroke: var(--emerald);
}

.nav-highlight {
  position: relative;
}

.nav-pill-badge {
  margin-left: auto;
  font-size: 0.65rem;
  font-weight: 700;
  background: var(--emerald);
  color: #FFFFFF;
  padding: 1px 6px;
  border-radius: 10px;
}

.sidebar-bottom {
  padding-top: 14px;
  border-top: 1px solid #F3F4F6;
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.status-pill-badge {
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 8px 10px;
  border-radius: 8px;
  background: #F9FAFB;
  font-size: 0.78rem;
  font-weight: 500;
  color: var(--text-muted);
}

.status-dot-circle {
  width: 8px;
  height: 8px;
  border-radius: 50%;
  flex-shrink: 0;
}

.status-dot-circle.online {
  background: var(--emerald);
  box-shadow: 0 0 0 3px rgba(16, 185, 129, 0.2);
}

.status-dot-circle.offline {
  background: var(--rose);
  box-shadow: 0 0 0 3px rgba(239, 68, 68, 0.2);
}

.status-dot-circle.reconnecting {
  background: var(--amber);
  box-shadow: 0 0 0 3px rgba(245, 158, 11, 0.2);
}

.sidebar-footer-btn {
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 6px;
  padding: 7px 12px;
  font-size: 0.8rem;
  font-weight: 600;
  border: 1px solid var(--border-subtle);
  border-radius: var(--radius-sm);
  background: #FFFFFF;
  color: var(--text-muted);
  cursor: pointer;
  transition: all 0.15s ease;
}

.sidebar-footer-btn:hover {
  background: #F9FAFB;
  color: var(--text-navy);
}

/* -------------------------------------------------------------
   3. Main Content Wrapper & Header
   ------------------------------------------------------------- */
.main-wrapper {
  flex: 1;
  display: flex;
  flex-direction: column;
  min-width: 0;
  overflow-y: auto;
}

.top-header {
  height: 60px;
  background: #FFFFFF;
  border-bottom: 1px solid var(--border-subtle);
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 0 24px;
  flex-shrink: 0;
  z-index: 10;
}

.mobile-menu-toggle {
  display: none;
  background: transparent;
  border: none;
  color: var(--text-navy);
  cursor: pointer;
  padding: 4px;
}

.breadcrumb-area {
  display: flex;
  align-items: center;
  gap: 8px;
  font-size: 0.85rem;
  color: var(--text-muted);
}

.breadcrumb-area strong {
  color: var(--text-navy);
  font-weight: 600;
}

.header-controls {
  display: flex;
  align-items: center;
  gap: 10px;
}

.ip-pill-box {
  display: flex;
  align-items: center;
  background: #F9FAFB;
  border: 1px solid var(--border-subtle);
  border-radius: var(--radius-sm);
  padding: 2px 4px 2px 8px;
  gap: 6px;
}

.ip-pill-label {
  font-size: 0.75rem;
  font-weight: 600;
  color: var(--text-muted);
  display: flex;
  align-items: center;
  gap: 4px;
}

.ip-input {
  border: none;
  background: transparent;
  font-size: 0.8rem;
  color: var(--text-navy);
  font-weight: 500;
  width: 140px;
  outline: none;
}

.header-btn {
  display: flex;
  align-items: center;
  gap: 5px;
  padding: 6px 12px;
  font-size: 0.8rem;
  font-weight: 600;
  border-radius: var(--radius-sm);
  border: 1px solid var(--border-subtle);
  background: #FFFFFF;
  color: var(--text-navy);
  cursor: pointer;
  transition: all 0.15s ease;
}

.header-btn:hover {
  background: #F9FAFB;
  border-color: #D1D5DB;
}

.header-btn-primary {
  background: var(--emerald);
  color: #FFFFFF;
  border-color: var(--emerald-hover);
}

.header-btn-primary:hover {
  background: var(--emerald-hover);
}

/* Stale / Disconnection Banner */
.stale-banner {
  display: none;
  background: #FFFBEB;
  border-bottom: 1px solid #FDE68A;
  padding: 8px 24px;
  align-items: center;
  justify-content: space-between;
  font-size: 0.82rem;
  color: #92400E;
}

.stale-banner.visible {
  display: flex;
}

.stale-banner-content {
  display: flex;
  align-items: center;
  gap: 8px;
}

/* -------------------------------------------------------------
   4. Content Body & Grid Structure
   ------------------------------------------------------------- */
.content-body {
  padding: 24px;
  flex: 1;
}

.page-title-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 20px;
}

.page-title {
  font-size: 1.35rem;
  font-weight: 700;
  color: var(--text-navy);
  letter-spacing: -0.02em;
}

.page-subtitle {
  font-size: 0.82rem;
  color: var(--text-muted);
  margin-top: 3px;
}

.date-filter-pill {
  display: flex;
  align-items: center;
  gap: 6px;
  background: #FFFFFF;
  border: 1px solid var(--border-subtle);
  padding: 6px 12px;
  border-radius: var(--radius-sm);
  font-size: 0.78rem;
  font-weight: 500;
  color: var(--text-muted);
}

/* Tab Views Container */
.tab-view {
  display: none;
}

.tab-view.active {
  display: block;
}

/* Top 4 KPI Cards Grid */
.top-cards-row {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
  gap: 16px;
  margin-bottom: 16px;
}

.metric-card {
  background: var(--card-bg);
  border: 1px solid var(--border-card);
  border-radius: var(--radius-md);
  padding: 16px;
  box-shadow: var(--shadow-card);
  position: relative;
  display: flex;
  flex-direction: column;
  justify-content: space-between;
  min-height: 120px;
  transition: transform 0.15s ease, box-shadow 0.15s ease;
}

.metric-card:hover {
  transform: translateY(-2px);
  box-shadow: var(--shadow-hover);
}

.card-ai-highlight {
  cursor: pointer;
  border-color: var(--emerald-border);
  background: linear-gradient(180deg, #FFFFFF, #F0FDF4);
}

.metric-card-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
}

.metric-label {
  font-size: 0.8rem;
  font-weight: 600;
  color: var(--text-muted);
  display: flex;
  align-items: center;
  gap: 5px;
}

.info-tooltip-icon {
  color: var(--text-light);
  cursor: help;
}

.card-badge-pill {
  font-size: 0.7rem;
  font-weight: 600;
  padding: 2px 7px;
  border-radius: 10px;
  background: #F3F4F6;
  color: var(--text-muted);
}

.badge-green {
  background: var(--emerald-bg);
  color: var(--emerald);
  border: 1px solid var(--emerald-border);
}

.metric-card-body {
  display: flex;
  align-items: center;
  gap: 12px;
  margin: 10px 0;
}

.metric-icon-box {
  width: 40px;
  height: 40px;
  border-radius: 10px;
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}

.metric-icon-box svg {
  width: 20px;
  height: 20px;
}

.blue-box { background: var(--blue-subtle); color: var(--blue-accent); }
.amber-box { background: var(--amber-bg); color: var(--amber); }
.emerald-box { background: var(--emerald-bg); color: var(--emerald); }
.purple-box { background: var(--purple-bg); color: var(--purple); }

.metric-card-value {
  font-size: 1.8rem;
  font-weight: 700;
  color: var(--text-navy);
  line-height: 1;
}

.text-crop-highlight {
  font-size: 1.4rem;
  color: var(--emerald-hover);
}

.metric-unit {
  font-size: 0.9rem;
  font-weight: 500;
  color: var(--text-muted);
  margin-left: 2px;
}

.metric-card-footer {
  font-size: 0.75rem;
  color: var(--text-muted);
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding-top: 8px;
  border-top: 1px solid #F9FAFB;
}

.stale-watermark {
  display: none;
  position: absolute;
  top: 8px;
  right: 8px;
  font-size: 0.65rem;
  font-weight: 700;
  color: #92400E;
  background: #FEF3C7;
  padding: 2px 6px;
  border-radius: 4px;
}

.metric-card.stale .stale-watermark {
  display: block;
}

/* Connection Action Banner */
.connection-action-divider {
  margin-bottom: 16px;
}

.connection-panel-card {
  background: #FFFFFF;
  border: 1px solid var(--border-card);
  border-radius: var(--radius-md);
  padding: 14px 18px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  box-shadow: var(--shadow-card);
}

.connection-left-meta {
  display: flex;
  align-items: center;
  gap: 12px;
}

.conn-icon-circle {
  width: 38px;
  height: 38px;
  border-radius: 50%;
  background: var(--blue-subtle);
  color: var(--blue-accent);
  display: flex;
  align-items: center;
  justify-content: center;
}

.conn-title {
  font-size: 0.88rem;
  font-weight: 600;
  color: var(--text-navy);
}

.conn-sub {
  font-size: 0.75rem;
  color: var(--text-muted);
  margin-top: 1px;
}

.conn-right-actions {
  display: flex;
  align-items: center;
  gap: 10px;
}

.tag-status-pill {
  font-size: 0.72rem;
  font-weight: 700;
  padding: 4px 10px;
  border-radius: 12px;
}

.green-pill {
  background: var(--emerald-bg);
  color: var(--emerald);
  border: 1px solid var(--emerald-border);
}

.blue-pill {
  background: var(--blue-subtle);
  color: var(--blue-accent);
  border: 1px solid var(--blue-border);
}

/* Semicircular Gauges Grid */
.lower-grid {
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  gap: 16px;
  margin-bottom: 16px;
}

.gauge-card, .center-metric-card, .target-val-card {
  background: var(--card-bg);
  border: 1px solid var(--border-card);
  border-radius: var(--radius-md);
  padding: 16px;
  box-shadow: var(--shadow-card);
  display: flex;
  flex-direction: column;
  justify-content: space-between;
}

.gauge-card-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
}

.gauge-range-tag {
  font-size: 0.7rem;
  font-weight: 600;
  color: var(--text-light);
}

.gauge-center-wrapper {
  position: relative;
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  padding: 12px 0 6px 0;
}

.gauge-svg {
  width: 100%;
  max-width: 200px;
  height: 105px;
}

.gauge-bg-path {
  fill: none;
  stroke: #F3F4F6;
  stroke-width: 14;
  stroke-linecap: round;
}

.gauge-fill-path {
  fill: none;
  stroke: var(--blue-accent);
  stroke-width: 14;
  stroke-linecap: round;
  stroke-dasharray: 251.327;
  stroke-dashoffset: 251.327;
  transition: stroke-dashoffset 0.8s ease, stroke 0.4s ease;
}

.gauge-data-center {
  position: absolute;
  top: 55px;
  left: 0;
  right: 0;
  text-align: center;
}

.gauge-val-big {
  font-size: 1.6rem;
  font-weight: 700;
  color: var(--text-navy);
}

.gauge-label-sub {
  font-size: 0.75rem;
  font-weight: 500;
  color: var(--text-muted);
}

.center-metric-body {
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 8px;
  padding: 30px 0;
}

.center-metric-number {
  font-size: 2.2rem;
  font-weight: 700;
  color: var(--text-navy);
}

/* Target Card & History Sparkline */
.target-number-row {
  display: flex;
  align-items: baseline;
  gap: 6px;
  margin: 18px 0 10px 0;
}

.target-primary {
  font-size: 2.2rem;
  font-weight: 700;
  color: var(--text-navy);
}

.target-secondary {
  font-size: 0.85rem;
  color: var(--text-muted);
}

.impact-pill {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  background: var(--blue-subtle);
  color: var(--blue-hover);
  padding: 4px 8px;
  border-radius: 6px;
  font-size: 0.75rem;
  font-weight: 600;
  margin-bottom: 12px;
}

.history-card-wide {
  grid-column: span 2;
  background: var(--card-bg);
  border: 1px solid var(--border-card);
  border-radius: var(--radius-md);
  padding: 16px;
  box-shadow: var(--shadow-card);
  display: flex;
  flex-direction: column;
  justify-content: space-between;
}

.history-card-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
}

.history-legend {
  display: flex;
  align-items: center;
  gap: 14px;
}

.legend-item {
  display: flex;
  align-items: center;
  gap: 5px;
  font-size: 0.75rem;
  font-weight: 600;
  color: var(--text-muted);
}

.legend-indicator {
  width: 8px;
  height: 8px;
  border-radius: 2px;
}

.chart-container {
  height: 120px;
  position: relative;
  margin: 12px 0 6px 0;
}

.chart-svg-main {
  width: 100%;
  height: 100%;
}

.empty-state-message {
  position: absolute;
  top: 50%;
  left: 50%;
  transform: translate(-50%, -50%);
  font-size: 0.8rem;
  color: var(--text-light);
  text-align: center;
}

/* -------------------------------------------------------------
   5. Crop Recommendation Workspace Styles
   ------------------------------------------------------------- */
.card-section {
  background: #FFFFFF;
  border: 1px solid var(--border-card);
  border-radius: var(--radius-md);
  padding: 24px;
  box-shadow: var(--shadow-card);
}

.section-header-row {
  display: flex;
  align-items: flex-start;
  justify-content: space-between;
  margin-bottom: 18px;
}

.section-heading {
  font-size: 1.15rem;
  font-weight: 700;
  color: var(--text-navy);
}

.section-sub {
  font-size: 0.8rem;
  color: var(--text-muted);
  margin-top: 3px;
}

.info-alert-box {
  background: var(--blue-subtle);
  border: 1px solid var(--blue-border);
  border-radius: var(--radius-sm);
  padding: 12px 14px;
  display: flex;
  align-items: flex-start;
  gap: 10px;
  font-size: 0.82rem;
  color: #1E40AF;
  line-height: 1.45;
  margin-bottom: 20px;
}

.info-alert-box svg {
  flex-shrink: 0;
  margin-top: 2px;
}

.preset-pills-row {
  display: flex;
  align-items: center;
  flex-wrap: wrap;
  gap: 8px;
  margin-bottom: 20px;
  padding-bottom: 14px;
  border-bottom: 1px solid var(--border-subtle);
}

.preset-label {
  font-size: 0.78rem;
  font-weight: 600;
  color: var(--text-muted);
  margin-right: 4px;
}

.preset-btn {
  background: #F9FAFB;
  border: 1px solid var(--border-subtle);
  border-radius: 14px;
  padding: 4px 10px;
  font-size: 0.75rem;
  font-weight: 600;
  color: var(--text-navy);
  cursor: pointer;
  transition: all 0.15s ease;
}

.preset-btn:hover {
  background: var(--blue-subtle);
  color: var(--blue-accent);
  border-color: var(--blue-border);
}

.features-form-grid {
  display: grid;
  grid-template-columns: repeat(3, 1fr);
  gap: 16px;
  margin-bottom: 20px;
}

.feature-input-card {
  background: #F9FAFB;
  border: 1px solid var(--border-subtle);
  border-radius: var(--radius-sm);
  padding: 14px;
  transition: border-color 0.15s ease, background 0.15s ease;
}

.feature-input-card:focus-within {
  background: #FFFFFF;
  border-color: var(--blue-accent);
  box-shadow: 0 0 0 3px rgba(59, 130, 246, 0.1);
}

.feature-sensor-card {
  border-left: 3px solid var(--emerald);
}

.feature-card-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 8px;
}

.feature-title {
  font-size: 0.82rem;
  font-weight: 600;
  color: var(--text-navy);
}

.source-tag {
  font-size: 0.65rem;
  font-weight: 700;
  padding: 2px 6px;
  border-radius: 10px;
}

.sensor-tag {
  background: var(--emerald-bg);
  color: var(--emerald-hover);
  border: 1px solid var(--emerald-border);
}

.manual-tag {
  background: var(--purple-bg);
  color: var(--purple);
  border: 1px solid var(--purple-border);
}

.btn-micro-toggle {
  background: #FFFFFF;
  border: 1px solid #D1D5DB;
  border-radius: 4px;
  font-size: 0.65rem;
  font-weight: 600;
  color: var(--text-muted);
  padding: 1px 5px;
  cursor: pointer;
}

.btn-micro-toggle:hover {
  background: #F3F4F6;
  color: var(--text-navy);
}

.feature-input-row {
  display: flex;
  align-items: center;
  background: #FFFFFF;
  border: 1px solid var(--border-card);
  border-radius: var(--radius-sm);
  padding: 4px 8px;
}

.feature-field {
  width: 100%;
  border: none;
  background: transparent;
  font-size: 1.05rem;
  font-weight: 600;
  color: var(--text-navy);
  outline: none;
}

.feature-unit {
  font-size: 0.8rem;
  font-weight: 600;
  color: var(--text-muted);
  padding-left: 6px;
  white-space: nowrap;
}

.feature-hint {
  font-size: 0.7rem;
  color: var(--text-light);
  margin-top: 6px;
}

.feature-warning {
  font-size: 0.72rem;
  color: #DC2626;
  margin-top: 4px;
  display: none;
}

.predict-actions-row {
  display: flex;
  align-items: center;
  gap: 12px;
  padding-top: 14px;
  border-top: 1px solid var(--border-subtle);
}

.btn-predict-primary {
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 11px 22px;
  font-size: 0.9rem;
  font-weight: 700;
  background: linear-gradient(135deg, #10B981, #059669);
  color: #FFFFFF;
  border: none;
  border-radius: var(--radius-sm);
  cursor: pointer;
  box-shadow: 0 2px 6px rgba(16, 185, 129, 0.25);
  transition: all 0.2s ease;
}

.btn-predict-primary:hover {
  background: linear-gradient(135deg, #059669, #047857);
  transform: translateY(-1px);
}

.btn-spinner {
  width: 16px;
  height: 16px;
  border: 2px solid rgba(255, 255, 255, 0.3);
  border-top-color: #FFFFFF;
  border-radius: 50%;
  animation: spin 0.8s linear infinite;
}

@keyframes spin {
  to { transform: rotate(360deg); }
}

.btn-clean-action {
  padding: 8px 14px;
  font-size: 0.82rem;
  font-weight: 600;
  border: 1px solid var(--border-subtle);
  border-radius: var(--radius-sm);
  background: #FFFFFF;
  color: var(--text-navy);
  cursor: pointer;
  transition: all 0.15s ease;
}

.btn-clean-action:hover {
  background: #F9FAFB;
  border-color: #D1D5DB;
}

.btn-primary-action {
  padding: 8px 14px;
  font-size: 0.82rem;
  font-weight: 600;
  border: 1px solid var(--blue-hover);
  border-radius: var(--radius-sm);
  background: var(--blue-accent);
  color: #FFFFFF;
  cursor: pointer;
  transition: all 0.15s ease;
}

.btn-primary-action:hover {
  background: var(--blue-hover);
}

/* Result Hero Card */
.result-hero-card {
  background: #FFFFFF;
  border: 2px solid var(--emerald-border);
  border-radius: var(--radius-md);
  padding: 24px;
  box-shadow: 0 4px 16px rgba(16, 185, 129, 0.1);
  animation: fadeIn 0.3s ease;
}

@keyframes fadeIn {
  from { opacity: 0; transform: translateY(6px); }
  to { opacity: 1; transform: translateY(0); }
}

.result-header {
  display: flex;
  align-items: flex-start;
  justify-content: space-between;
  border-bottom: 1px solid var(--border-subtle);
  padding-bottom: 18px;
}

.result-super-title {
  font-size: 0.72rem;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.08em;
  color: var(--emerald-hover);
}

.result-crop-name {
  font-size: 2.2rem;
  font-weight: 800;
  color: var(--text-navy);
  text-transform: capitalize;
  margin-top: 4px;
}

.result-badge-purity {
  background: var(--emerald-bg);
  border: 1px solid var(--emerald-border);
  border-radius: var(--radius-md);
  padding: 10px 16px;
  text-align: right;
}

.purity-title {
  display: block;
  font-size: 0.7rem;
  font-weight: 600;
  color: var(--emerald-hover);
}

.purity-number {
  font-size: 1.6rem;
  font-weight: 800;
  color: var(--emerald-hover);
}

.purity-sub {
  font-size: 0.65rem;
  color: var(--text-muted);
}

.result-details-grid {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
  gap: 12px;
  margin: 18px 0;
}

.detail-pill {
  background: #F9FAFB;
  border: 1px solid var(--border-subtle);
  border-radius: var(--radius-sm);
  padding: 10px;
}

.detail-label {
  display: block;
  font-size: 0.7rem;
  color: var(--text-muted);
  margin-bottom: 2px;
}

.detail-pill strong {
  font-size: 0.85rem;
  color: var(--text-navy);
}

.text-emerald { color: var(--emerald-hover) !important; }
.text-blue { color: var(--blue-accent) !important; }
.text-purple { color: var(--purple) !important; }

.crop-agronomic-profile {
  background: #F9FAFB;
  border-left: 3px solid var(--blue-accent);
  border-radius: 4px;
  padding: 14px;
  margin: 14px 0;
  font-size: 0.85rem;
  line-height: 1.5;
  color: var(--text-navy);
}

.result-warnings-box {
  background: #FFFBEB;
  border: 1px solid #FDE68A;
  border-radius: var(--radius-sm);
  padding: 12px;
  margin: 14px 0;
  font-size: 0.8rem;
  color: #92400E;
}

.result-warnings-box ul {
  padding-left: 20px;
  margin-top: 4px;
}

.result-disclaimer {
  font-size: 0.72rem;
  color: var(--text-light);
  line-height: 1.4;
  margin-top: 14px;
}

/* -------------------------------------------------------------
   6. ML Model Information & Confusion Matrix
   ------------------------------------------------------------- */
.model-kpi-grid {
  display: grid;
  grid-template-columns: repeat(6, 1fr);
  gap: 12px;
  margin-top: 16px;
}

.model-kpi-card {
  background: #F9FAFB;
  border: 1px solid var(--border-subtle);
  border-radius: var(--radius-sm);
  padding: 14px;
  text-align: center;
}

.kpi-title {
  display: block;
  font-size: 0.72rem;
  font-weight: 600;
  color: var(--text-muted);
  margin-bottom: 4px;
}

.kpi-value {
  display: block;
  font-size: 1.4rem;
  font-weight: 800;
  color: var(--text-navy);
}

.kpi-sub {
  display: block;
  font-size: 0.68rem;
  color: var(--text-light);
  margin-top: 4px;
}

.subsection-title {
  font-size: 0.92rem;
  font-weight: 700;
  color: var(--text-navy);
  margin-bottom: 8px;
}

.crop-tags-container {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
}

.crop-tag-pill {
  font-size: 0.75rem;
  font-weight: 600;
  padding: 4px 10px;
  border-radius: 12px;
  background: #F3F4F6;
  color: var(--text-navy);
  text-transform: capitalize;
  border: 1px solid var(--border-subtle);
}

/* Confusion Matrix Table */
.matrix-scroll-wrapper {
  overflow-x: auto;
  border: 1px solid var(--border-card);
  border-radius: var(--radius-sm);
  margin-top: 10px;
}

.matrix-table {
  border-collapse: collapse;
  font-size: 0.72rem;
  width: 100%;
  min-width: 800px;
}

.matrix-table th, .matrix-table td {
  padding: 5px 8px;
  border: 1px solid #E5E7EB;
  text-align: center;
}

.matrix-table th {
  background: #F9FAFB;
  font-weight: 700;
  color: var(--text-muted);
  text-transform: capitalize;
}

.matrix-cell-match {
  background: #D1FAE5;
  color: #065F46;
  font-weight: 700;
}

.matrix-cell-miss {
  background: #FEE2E2;
  color: #991B1B;
  font-weight: 700;
}

.matrix-cell-zero {
  color: #9CA3AF;
}

/* Modern Data Table */
.modern-data-table {
  width: 100%;
  border-collapse: collapse;
  font-size: 0.82rem;
}

.modern-data-table th, .modern-data-table td {
  padding: 10px 14px;
  border-bottom: 1px solid #F3F4F6;
  text-align: left;
}

.modern-data-table th {
  font-weight: 600;
  color: var(--text-muted);
  background: #F9FAFB;
}

.modern-data-table td code {
  background: #F3F4F6;
  padding: 2px 6px;
  border-radius: 4px;
  font-size: 0.78rem;
}

.text-center-muted {
  text-align: center;
  color: var(--text-light);
  padding: 20px !important;
}

/* -------------------------------------------------------------
   7. Device Management & Settings Styles
   ------------------------------------------------------------- */
.hardware-card {
  background: var(--card-bg);
  border: 1px solid var(--border-card);
  border-radius: var(--radius-md);
  padding: 16px;
  box-shadow: var(--shadow-card);
}

.diagnostic-list {
  display: flex;
  flex-direction: column;
  gap: 10px;
}

.diag-row {
  display: flex;
  align-items: center;
  justify-content: space-between;
  font-size: 0.82rem;
  color: var(--text-muted);
}

.diag-row strong {
  color: var(--text-navy);
}

.settings-group {
  margin-bottom: 16px;
}

.settings-label {
  display: block;
  font-size: 0.82rem;
  font-weight: 600;
  color: var(--text-navy);
  margin-bottom: 6px;
}

/* -------------------------------------------------------------
   8. Responsive Media Queries
   ------------------------------------------------------------- */
@media (max-width: 1080px) {
  .top-cards-row {
    grid-template-columns: repeat(2, 1fr);
  }
  .lower-grid {
    grid-template-columns: repeat(2, 1fr);
  }
  .history-card-wide {
    grid-column: span 2;
  }
  .features-form-grid {
    grid-template-columns: repeat(2, 1fr);
  }
  .model-kpi-grid {
    grid-template-columns: repeat(3, 1fr);
  }
  .result-details-grid {
    grid-template-columns: repeat(2, 1fr);
  }
}

@media (max-width: 768px) {
  .icon-strip {
    display: none;
  }

  .sidebar {
    position: fixed;
    top: 0;
    bottom: 0;
    left: 0;
    transform: translateX(-100%);
    box-shadow: 4px 0 24px rgba(0, 0, 0, 0.15);
  }

  .sidebar.open {
    transform: translateX(0);
  }

  .mobile-overlay {
    display: none;
    position: fixed;
    inset: 0;
    background: rgba(0, 0, 0, 0.4);
    z-index: 20;
  }

  .mobile-overlay.active {
    display: block;
  }

  .mobile-menu-toggle {
    display: flex;
  }

  .top-header {
    padding: 0 16px;
  }

  .content-body {
    padding: 16px;
  }

  .top-cards-row {
    grid-template-columns: 1fr;
  }

  .lower-grid {
    grid-template-columns: 1fr;
  }

  .history-card-wide {
    grid-column: span 1;
  }

  .features-form-grid {
    grid-template-columns: 1fr;
  }

  .model-kpi-grid {
    grid-template-columns: repeat(2, 1fr);
  }

  .result-details-grid {
    grid-template-columns: 1fr;
  }

  .ip-pill-box {
    display: none; /* Hide IP pill on small mobile header, accessible via Settings */
  }

  .connection-panel-card {
    flex-direction: column;
    align-items: flex-start;
    gap: 12px;
  }
}

</style>
</head>
<body>

  <!-- 1. Left Icon Strip (56px) -->
  <aside class="icon-strip">
    <div class="icon-strip-top">
      <div class="brand-mark" onclick="switchTab('overview')" title="CROP SMART — Smart Agriculture">
        <!-- Sprout / Leaf Icon -->
        <svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round">
          <path d="M11 20A7 7 0 0 1 9.8 6.1C15.5 5 17 4.48 19 2c1 2 2 4.18 2 8 0 5.5-4.78 10-10 10Z"/>
          <path d="M2 21c0-3 1.85-5.36 5.08-6C9.5 14.52 12 13 13 12"/>
        </svg>
      </div>

      <!-- Quick Section Shortcuts -->
      <button class="icon-strip-btn active" id="strip-overview" onclick="switchTab('overview')" title="Overview">
        <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
          <rect x="3" y="3" width="7" height="7" rx="1"/><rect x="14" y="3" width="7" height="7" rx="1"/><rect x="14" y="14" width="7" height="7" rx="1"/><rect x="3" y="14" width="7" height="7" rx="1"/>
        </svg>
      </button>

      <button class="icon-strip-btn" id="strip-monitoring" onclick="switchTab('monitoring')" title="Live Monitoring">
        <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
          <polyline points="22 12 18 12 15 21 9 3 6 12 2 12"/>
        </svg>
      </button>

      <button class="icon-strip-btn" id="strip-recommendation" onclick="switchTab('recommendation')" title="Crop Recommendation">
        <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
          <path d="M12 2a10 10 0 1 0 10 10A10 10 0 0 0 12 2zm0 14a4 4 0 1 1 4-4 4 4 0 0 1-4 4z"/>
        </svg>
      </button>

      <button class="icon-strip-btn" id="strip-soil" onclick="switchTab('soil')" title="Soil Analytics">
        <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
          <path d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z"/>
        </svg>
      </button>

      <button class="icon-strip-btn" id="strip-environment" onclick="switchTab('environment')" title="Environmental Analytics">
        <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
          <path d="M14 14.76V3.5a2.5 2.5 0 0 0-5 0v11.26a4.5 4.5 0 1 0 5 0z"/>
        </svg>
      </button>

      <button class="icon-strip-btn" id="strip-model" onclick="switchTab('model')" title="ML Model Information">
        <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
          <rect x="4" y="4" width="16" height="16" rx="2"/><rect x="9" y="9" width="6" height="6"/><path d="M9 1v3M15 1v3M9 20v3M15 20v3M20 9h3M20 14h3M1 9h3M1 14h3"/>
        </svg>
      </button>

      <button class="icon-strip-btn" id="strip-device" onclick="switchTab('device')" title="Device Management">
        <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
          <circle cx="12" cy="12" r="10"/><line x1="2" y1="12" x2="22" y2="12"/><path d="M12 2a15.3 15.3 0 0 1 4 10 15.3 15.3 0 0 1-4 10 15.3 15.3 0 0 1-4-10 15.3 15.3 0 0 1 4-10z"/>
        </svg>
      </button>

      <button class="icon-strip-btn" id="strip-settings" onclick="switchTab('settings')" title="Settings">
        <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
          <circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 1 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 1 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/>
        </svg>
      </button>
    </div>

    <div class="icon-strip-bottom">
      <div class="user-avatar-pill" title="CROP SMART AI Node">CS</div>
    </div>
  </aside>

  <!-- Mobile Overlay -->
  <div id="mobileOverlay" class="mobile-overlay" onclick="toggleSidebar(false)"></div>

  <!-- 2. Left Navigation Sidebar (240px) -->
  <aside id="sidebar" class="sidebar">
    <div>
      <div class="sidebar-header">
        <div class="sidebar-title">
          <span style="display:flex; align-items:center; gap:8px;">
            <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="#10B981" stroke-width="2.3" stroke-linecap="round" stroke-linejoin="round">
              <path d="M11 20A7 7 0 0 1 9.8 6.1C15.5 5 17 4.48 19 2c1 2 2 4.18 2 8 0 5.5-4.78 10-10 10Z"/>
              <path d="M2 21c0-3 1.85-5.36 5.08-6C9.5 14.52 12 13 13 12"/>
            </svg>
            CROP SMART
          </span>
          <span class="badge-ai-pill">ESP32 ML</span>
        </div>
        <div class="sidebar-subtitle">Smart Agriculture & Crop AI</div>
      </div>

      <div class="nav-section-title">Telemetry & Realtime</div>
      <ul class="nav-list">
        <li>
          <a class="nav-item active" id="nav-overview" onclick="switchTab('overview')">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor">
              <rect x="3" y="3" width="7" height="7" rx="1"/><rect x="14" y="3" width="7" height="7" rx="1"/><rect x="14" y="14" width="7" height="7" rx="1"/><rect x="3" y="14" width="7" height="7" rx="1"/>
            </svg>
            Overview
          </a>
        </li>
        <li>
          <a class="nav-item" id="nav-monitoring" onclick="switchTab('monitoring')">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor">
              <polyline points="22 12 18 12 15 21 9 3 6 12 2 12"/>
            </svg>
            Live Monitoring
          </a>
        </li>
        <li>
          <a class="nav-item" id="nav-soil" onclick="switchTab('soil')">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor">
              <path d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z"/>
            </svg>
            Soil Analytics
          </a>
        </li>
        <li>
          <a class="nav-item" id="nav-environment" onclick="switchTab('environment')">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor">
              <path d="M14 14.76V3.5a2.5 2.5 0 0 0-5 0v11.26a4.5 4.5 0 1 0 5 0z"/>
            </svg>
            Environmental Analytics
          </a>
        </li>
      </ul>

      <div class="nav-section-title" style="margin-top: 14px;">On-Device Intelligence</div>
      <ul class="nav-list">
        <li>
          <a class="nav-item nav-highlight" id="nav-recommendation" onclick="switchTab('recommendation')">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor">
              <path d="M12 2a10 10 0 1 0 10 10A10 10 0 0 0 12 2zm0 14a4 4 0 1 1 4-4 4 4 0 0 1-4 4z"/>
            </svg>
            Crop Recommendation
            <span class="nav-pill-badge">AI</span>
          </a>
        </li>
        <li>
          <a class="nav-item" id="nav-model" onclick="switchTab('model')">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor">
              <rect x="4" y="4" width="16" height="16" rx="2"/><rect x="9" y="9" width="6" height="6"/><path d="M9 1v3M15 1v3M9 20v3M15 20v3M20 9h3M20 14h3M1 9h3M1 14h3"/>
            </svg>
            ML Model Info
          </a>
        </li>
      </ul>

      <div class="nav-section-title" style="margin-top: 14px;">System & Hardware</div>
      <ul class="nav-list">
        <li>
          <a class="nav-item" id="nav-device" onclick="switchTab('device')">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor">
              <circle cx="12" cy="12" r="10"/><line x1="2" y1="12" x2="22" y2="12"/><path d="M12 2a15.3 15.3 0 0 1 4 10 15.3 15.3 0 0 1-4 10 15.3 15.3 0 0 1-4-10 15.3 15.3 0 0 1 4-10z"/>
            </svg>
            Device Management
          </a>
        </li>
        <li>
          <a class="nav-item" id="nav-settings" onclick="switchTab('settings')">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor">
              <circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 1 1-4 0v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 1 1 0-4h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1z"/>
            </svg>
            Settings
          </a>
        </li>
      </ul>
    </div>

    <!-- Sidebar Bottom Device Status -->
    <div class="sidebar-bottom">
      <div class="status-pill-badge">
        <span id="sidebarStatusDot" class="status-dot-circle reconnecting"></span>
        <span id="sidebarStatusText">Connecting...</span>
      </div>

      <button class="sidebar-footer-btn" onclick="retryConnection()" title="Trigger immediate telemetry update">
        <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
          <path d="M21 12a9 9 0 0 0-9-9 9.75 9.75 0 0 0-6.74 2.74L3 8"/><path d="M3 3v5h5"/>
          <path d="M3 12a9 9 0 0 0 9 9 9.75 9.75 0 0 0 6.74-2.74L21 16"/><path d="M16 21h5v-5"/>
        </svg>
        Poll Now
      </button>
    </div>
  </aside>

  <!-- 3. Main Content Wrapper -->
  <div class="main-wrapper">
    <!-- Top Header Bar -->
    <header class="top-header">
      <div style="display:flex; align-items:center; gap:12px;">
        <button class="mobile-menu-toggle" onclick="toggleSidebar(true)" aria-label="Toggle navigation menu">
          <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
            <line x1="3" y1="12" x2="21" y2="12"/><line x1="3" y1="6" x2="21" y2="6"/><line x1="3" y1="18" x2="21" y2="18"/>
          </svg>
        </button>
        <div class="breadcrumb-area">
          <span style="font-weight:700; color:#059669;">CROP SMART</span>
          <span>/</span>
          <strong id="activeBreadcrumb">Overview</strong>
        </div>
      </div>

      <!-- Header Node Address & Controls -->
      <div class="header-controls">
        <div class="ip-pill-box">
          <span class="ip-pill-label">
            <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
              <rect x="4" y="4" width="16" height="16" rx="2"/><rect x="9" y="9" width="6" height="6"/>
            </svg>
            ESP32 Node:
          </span>
          <input type="text" id="ipInputHeader" class="ip-input" placeholder="http://192.168.4.1" title="ESP32 IP or URL" />
          <button class="header-btn header-btn-primary" onclick="saveEsp32Ip(document.getElementById('ipInputHeader').value)" title="Connect to ESP32">
            Save
          </button>
        </div>

        <button class="header-btn" onclick="retryConnection()" title="Retry connection">
          <svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
            <path d="M21 12a9 9 0 0 0-9-9 9.75 9.75 0 0 0-6.74 2.74L3 8"/><path d="M3 3v5h5"/>
          </svg>
          Sync
        </button>

        <button class="header-btn" onclick="switchTab('recommendation')" title="Open AI Crop Recommendation">
          <svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
            <path d="M12 2a10 10 0 1 0 10 10A10 10 0 0 0 12 2zm0 14a4 4 0 1 1 4-4 4 4 0 0 1-4 4z"/>
          </svg>
          Predict
        </button>
      </div>
    </header>

    <!-- Disconnection / Stale Data Banner -->
    <div id="staleBanner" class="stale-banner">
      <div class="stale-banner-content">
        <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
          <path d="m21.73 18-8-14a2 2 0 0 0-3.48 0l-8 14A2 2 0 0 0 4 21h16a2 2 0 0 0 1.73-3Z"/><line x1="12" y1="9" x2="12" y2="13"/><line x1="12" y1="17" x2="12.01" y2="17"/>
        </svg>
        <span id="staleBannerMsg">Disconnected from ESP32. Displaying cached readings. Polling to reconnect...</span>
      </div>
      <button class="header-btn" onclick="retryConnection()">Reconnect</button>
    </div>

    <!-- Content Body -->
    <main class="content-body">
      <!-- Title & Time Badge Row -->
      <div class="page-title-row">
        <div>
          <h1 class="page-title" id="pageHeading">Smart Soil & Agriculture Analytics</h1>
          <p class="page-subtitle" id="pageSubHeading">Real-time agricultural telemetry & on-device machine learning</p>
        </div>

        <div class="date-filter-pill">
          <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
            <circle cx="12" cy="12" r="10"/><polyline points="12 6 12 12 16 14"/>
          </svg>
          <span id="lastUpdatedBadge">Connecting...</span>
        </div>
      </div>

      <!-- ============================================================== -->
      <!-- SECTION 1: OVERVIEW PAGE                                       -->
      <!-- ============================================================== -->
      <section id="tab-overview" class="tab-view active">
        <!-- Top 4 Metric KPI Cards -->
        <div class="top-cards-row">
          <!-- Card 1: Soil Moisture -->
          <div class="metric-card" id="cardSoil">
            <span class="stale-watermark">Cached</span>
            <div class="metric-card-header">
              <span class="metric-label">
                Soil Moisture
                <svg class="info-tooltip-icon" width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><line x1="12" y1="16" x2="12" y2="12"/><line x1="12" y1="8" x2="12.01" y2="8"/></svg>
              </span>
              <span class="card-badge-pill" id="badgeSoil">Sensor Active</span>
            </div>
            <div class="metric-card-body">
              <div class="metric-icon-box blue-box">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                  <path d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z"/>
                </svg>
              </div>
              <div id="topSoilDisplay">
                <span id="topSoilVal" class="metric-card-value">--</span><span class="metric-unit">%</span>
              </div>
            </div>
            <div class="metric-card-footer">
              <span>Condition: <strong id="topSoilStatus">--</strong></span>
              <span>Raw ADC: <strong id="topSoilRaw">--</strong></span>
            </div>
          </div>

          <!-- Card 2: Ambient Temperature -->
          <div class="metric-card" id="cardTemp">
            <span class="stale-watermark">Cached</span>
            <div class="metric-card-header">
              <span class="metric-label">
                Temperature
                <svg class="info-tooltip-icon" width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><line x1="12" y1="16" x2="12" y2="12"/><line x1="12" y1="8" x2="12.01" y2="8"/></svg>
              </span>
              <span class="card-badge-pill" id="badgeTemp">DHT11</span>
            </div>
            <div class="metric-card-body">
              <div class="metric-icon-box amber-box">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                  <path d="M14 14.76V3.5a2.5 2.5 0 0 0-5 0v11.26a4.5 4.5 0 1 0 5 0z"/>
                </svg>
              </div>
              <div id="topTempDisplay">
                <span id="topTempVal" class="metric-card-value">--</span><span class="metric-unit">°C</span>
              </div>
            </div>
            <div class="metric-card-footer">
              <span>Sensor: <strong>DHT11 (GPIO 4)</strong></span>
              <span id="topTempStatus">--</span>
            </div>
          </div>

          <!-- Card 3: Air Humidity -->
          <div class="metric-card" id="cardHum">
            <span class="stale-watermark">Cached</span>
            <div class="metric-card-header">
              <span class="metric-label">
                Air Humidity
                <svg class="info-tooltip-icon" width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><line x1="12" y1="16" x2="12" y2="12"/><line x1="12" y1="8" x2="12.01" y2="8"/></svg>
              </span>
              <span class="card-badge-pill" id="badgeHum">DHT11</span>
            </div>
            <div class="metric-card-body">
              <div class="metric-icon-box emerald-box">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                  <path d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z"/>
                  <path d="M8.5 14a3.5 3.5 0 0 0 7 0"/>
                </svg>
              </div>
              <div id="topHumDisplay">
                <span id="topHumVal" class="metric-card-value">--</span><span class="metric-unit">%</span>
              </div>
            </div>
            <div class="metric-card-footer">
              <span>Comfort: <strong id="topHumStatus">--</strong></span>
              <span>Optimal: 40-70%</span>
            </div>
          </div>

          <!-- Card 4: Latest Crop Recommendation -->
          <div class="metric-card card-ai-highlight" id="cardLatestCrop" onclick="switchTab('recommendation')">
            <div class="metric-card-header">
              <span class="metric-label">
                AI Crop Recommendation
                <svg class="info-tooltip-icon" width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><line x1="12" y1="16" x2="12" y2="12"/><line x1="12" y1="8" x2="12.01" y2="8"/></svg>
              </span>
              <span class="card-badge-pill badge-green">On-Device ML</span>
            </div>
            <div class="metric-card-body">
              <div class="metric-icon-box purple-box">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                  <path d="M12 2a10 10 0 1 0 10 10A10 10 0 0 0 12 2zm0 14a4 4 0 1 1 4-4 4 4 0 0 1-4 4z"/>
                </svg>
              </div>
              <div>
                <span id="topCropVal" class="metric-card-value text-crop-highlight">Ready</span>
              </div>
            </div>
            <div class="metric-card-footer">
              <span>Model: <strong id="topCropModel">v2.0 Decision Tree</strong></span>
              <span>Tap to Predict &rarr;</span>
            </div>
          </div>
        </div>

        <!-- Central ESP32 Device Connection Panel -->
        <div class="connection-action-divider">
          <div class="connection-panel-card">
            <div class="connection-left-meta">
              <div class="conn-icon-circle">
                <svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                  <circle cx="12" cy="12" r="10"/><line x1="2" y1="12" x2="22" y2="12"/><path d="M12 2a15.3 15.3 0 0 1 4 10 15.3 15.3 0 0 1-4 10 15.3 15.3 0 0 1-4-10 15.3 15.3 0 0 1 4-10z"/>
                </svg>
              </div>
              <div>
                <div class="conn-title" id="overviewConnTitle">ESP32 SoftAP Active — SSID: <strong>soil</strong> (Password: 12345678)</div>
                <div class="conn-sub" id="overviewConnSub">Direct standalone node at <strong>http://192.168.4.1/</strong> (Zero cloud / no router needed)</div>
              </div>
            </div>
            <div class="conn-right-actions">
              <span class="tag-status-pill green-pill" id="overviewTagStatus">Online</span>
              <button class="btn-clean-action" onclick="switchTab('device')">Device Settings</button>
            </div>
          </div>
        </div>

        <!-- Semicircular Circular Gauges & Raw Counts -->
        <div class="lower-grid">
          <!-- Soil Moisture Gauge -->
          <div class="gauge-card">
            <div class="gauge-card-header">
              <span class="metric-label">
                Soil Moisture Gauge
                <svg class="info-tooltip-icon" width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><line x1="12" y1="16" x2="12" y2="12"/><line x1="12" y1="8" x2="12.01" y2="8"/></svg>
              </span>
              <span class="gauge-range-tag">0 - 100%</span>
            </div>
            <div class="gauge-center-wrapper">
              <svg class="gauge-svg" viewBox="0 0 200 110">
                <path class="gauge-bg-path" d="M 20 100 A 80 80 0 0 1 180 100" />
                <path id="soilGaugeArc" class="gauge-fill-path" d="M 20 100 A 80 80 0 0 1 180 100" />
              </svg>
              <div class="gauge-data-center">
                <div id="gaugeSoilNumber" class="gauge-val-big">--%</div>
                <div id="gaugeSoilLabel" class="gauge-label-sub">Condition</div>
              </div>
            </div>
            <div class="metric-card-footer">
              <span>Thresholds: <strong>&lt;25% Dry | &gt;75% Saturated</strong></span>
            </div>
          </div>

          <!-- Raw Sensor ADC Card -->
          <div class="center-metric-card">
            <div class="gauge-card-header">
              <span class="metric-label">
                Raw Probe ADC Counts
                <svg class="info-tooltip-icon" width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><line x1="12" y1="16" x2="12" y2="12"/><line x1="12" y1="8" x2="12.01" y2="8"/></svg>
              </span>
              <span class="gauge-range-tag">GPIO 34</span>
            </div>
            <div class="center-metric-body">
              <svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="#3B82F6" stroke-width="2">
                <path d="M12 2v20M17 5H9.5a3.5 3.5 0 0 0 0 7h5a3.5 3.5 0 0 1 0 7H6"/>
              </svg>
              <span id="centerRawValue" class="center-metric-number">--</span>
            </div>
            <div class="metric-card-footer">
              <span>Calibration: <strong>Dry: 3000 | Water: 1300</strong></span>
              <span>12-bit ADC</span>
            </div>
          </div>

          <!-- Air Humidity Semicircular Gauge -->
          <div class="gauge-card">
            <div class="gauge-card-header">
              <span class="metric-label">
                Relative Humidity Gauge
                <svg class="info-tooltip-icon" width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><line x1="12" y1="16" x2="12" y2="12"/><line x1="12" y1="8" x2="12.01" y2="8"/></svg>
              </span>
              <span class="gauge-range-tag">DHT11</span>
            </div>
            <div class="gauge-center-wrapper">
              <svg class="gauge-svg" viewBox="0 0 200 110">
                <path class="gauge-bg-path" d="M 20 100 A 80 80 0 0 1 180 100" />
                <path id="humGaugeArc" class="gauge-fill-path" d="M 20 100 A 80 80 0 0 1 180 100" />
              </svg>
              <div class="gauge-data-center">
                <div id="gaugeHumNumber" class="gauge-val-big">--%</div>
                <div class="gauge-label-sub">Air Moisture</div>
              </div>
            </div>
            <div class="metric-card-footer">
              <span>Agronomic target: <strong>40% - 70%</strong></span>
            </div>
          </div>
        </div>

        <!-- Telemetry History Chart -->
        <div class="lower-grid" style="margin-top: 16px;">
          <!-- Soil Target Health -->
          <div class="target-val-card">
            <div class="gauge-card-header">
              <span class="metric-label">Agronomic Target</span>
            </div>
            <div class="target-number-row">
              <span id="targetCurrentVal" class="target-primary">--%</span>
              <span class="target-secondary">/ 60% optimal</span>
            </div>
            <div class="impact-pill">
              <svg width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="23 6 13.5 15.5 8.5 10.5 1 18"/><polyline points="17 6 23 6 23 12"/></svg>
              <span>Field moisture within optimal root zone</span>
            </div>
            <div class="metric-card-footer">
              <span>Automatic Soil Probe Diagnostics</span>
            </div>
          </div>

          <!-- Session Telemetry Sparkline -->
          <div class="history-card-wide">
            <div class="history-card-header">
              <span class="metric-label">Live Session Telemetry</span>
              <div class="history-legend">
                <div class="legend-item"><span class="legend-indicator" style="background:var(--blue-accent);"></span> Soil %</div>
                <div class="legend-item"><span class="legend-indicator" style="background:var(--amber);"></span> Temp °C</div>
                <div class="legend-item"><span class="legend-indicator" style="background:var(--emerald);"></span> Hum %</div>
              </div>
            </div>
            <div class="chart-container">
              <svg id="sessionChartSvg" class="chart-svg-main" viewBox="0 0 500 130" preserveAspectRatio="none">
                <line x1="0" y1="20" x2="500" y2="20" stroke="#F3F4F6" stroke-width="1"/>
                <line x1="0" y1="65" x2="500" y2="65" stroke="#F3F4F6" stroke-width="1"/>
                <line x1="0" y1="110" x2="500" y2="110" stroke="#F3F4F6" stroke-width="1"/>
                <path id="chartSoilPath" fill="none" stroke="var(--blue-accent)" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round" d=""/>
                <path id="chartTempPath" fill="none" stroke="var(--amber)" stroke-width="2" stroke-dasharray="3 3" stroke-linecap="round" d=""/>
                <path id="chartHumPath" fill="none" stroke="var(--emerald)" stroke-width="1.8" stroke-linecap="round" d=""/>
              </svg>
              <div id="chartEmptyMessage" class="empty-state-message">
                Awaiting telemetry samples from ESP32 node...
              </div>
            </div>
            <div class="metric-card-footer">
              <span>Rolling window: Last 25 live samples</span>
              <span id="chartSampleCount">0 samples</span>
            </div>
          </div>
        </div>
      </section>

      <!-- ============================================================== -->
      <!-- SECTION 2: LIVE MONITORING                                     -->
      <!-- ============================================================== -->
      <section id="tab-monitoring" class="tab-view">
        <div class="card-section">
          <div class="section-header-row">
            <div>
              <h2 class="section-heading">Live Telemetry Feeds</h2>
              <p class="section-sub">Real-time sampling from physical sensor array with historical logs</p>
            </div>
            <div class="action-buttons-group">
              <button class="btn-clean-action" onclick="clearTelemetryHistory()">Clear Buffer</button>
              <button class="btn-primary-action" onclick="retryConnection()">Refresh Readings</button>
            </div>
          </div>

          <div class="telemetry-table-wrapper">
            <table class="modern-data-table" id="telemetryHistoryTable">
              <thead>
                <tr>
                  <th>Timestamp</th>
                  <th>Soil Moisture (%)</th>
                  <th>Raw ADC (Counts)</th>
                  <th>Temperature (°C)</th>
                  <th>Humidity (%)</th>
                  <th>Status</th>
                </tr>
              </thead>
              <tbody id="telemetryTableBody">
                <tr><td colspan="6" class="text-center-muted">No telemetry records logged yet.</td></tr>
              </tbody>
            </table>
          </div>
        </div>
      </section>

      <!-- ============================================================== -->
      <!-- SECTION 3: CROP RECOMMENDATION WORKSPACE (AI ENGINE)           -->
      <!-- ============================================================== -->
      <section id="tab-recommendation" class="tab-view">
        <div class="card-section">
          <div class="section-header-row">
            <div>
              <div style="display:flex; align-items:center; gap:8px;">
                <h2 class="section-heading">On-Device Crop Recommendation</h2>
                <span class="badge-ai-pill">22 Crop Classes</span>
              </div>
              <p class="section-sub">
                Trained Decision Tree inference executed directly on ESP32 flash memory. No internet or external server required.
              </p>
            </div>
            <div class="model-badge-box">
              <span class="tag-status-pill green-pill">Model: v2.0 Embedded Tree</span>
              <span class="tag-status-pill blue-pill">Test Acc: 97.95%</span>
            </div>
          </div>

          <!-- Feature Integrity Notice -->
          <div class="info-alert-box">
            <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
              <circle cx="12" cy="12" r="10"/><line x1="12" y1="8" x2="12" y2="12"/><line x1="12" y1="16" x2="12.01" y2="16"/>
            </svg>
            <div>
              <strong>Sensor & Feature Integrity Protocol:</strong>
              Temperature and humidity are automatically populated from the live DHT11 sensor when available.
              Nitrogen, Phosphorus, Potassium, Soil pH, and Rainfall are not measured by the current physical sensor array and must be entered manually from soil testing or regional meteorological data.
              <em>Note: Soil moisture is not a substitute for rainfall.</em>
            </div>
          </div>

          <!-- Quick Test Profile Presets -->
          <div class="preset-pills-row">
            <span class="preset-label">Quick Benchmark Profiles:</span>
            <button class="preset-btn" onclick="applyCropPreset('rice')">Rice Profile</button>
            <button class="preset-btn" onclick="applyCropPreset('apple')">Apple Profile</button>
            <button class="preset-btn" onclick="applyCropPreset('coffee')">Coffee Profile</button>
            <button class="preset-btn" onclick="applyCropPreset('cotton')">Cotton Profile</button>
            <button class="preset-btn" onclick="applyCropPreset('chickpea')">Chickpea Profile</button>
            <button class="preset-btn" onclick="applyCropPreset('maize')">Maize Profile</button>
          </div>

          <!-- 7 Input Features Grid -->
          <form id="cropPredictForm" onsubmit="handleCropPredictSubmit(event)">
            <div class="features-form-grid">
              <!-- 1. Nitrogen (N) -->
              <div class="feature-input-card">
                <div class="feature-card-header">
                  <label for="inputN" class="feature-title">Nitrogen (N)</label>
                  <span class="source-tag manual-tag" id="tagSourceN">Manual Entry</span>
                </div>
                <div class="feature-input-row">
                  <input type="number" step="1" min="0" max="140" id="inputN" class="feature-field" placeholder="e.g. 90" required />
                  <span class="feature-unit">kg/ha</span>
                </div>
                <div class="feature-hint">Dataset range: 0 – 140 kg/ha</div>
                <div class="feature-warning" id="warnN"></div>
              </div>

              <!-- 2. Phosphorus (P) -->
              <div class="feature-input-card">
                <div class="feature-card-header">
                  <label for="inputP" class="feature-title">Phosphorus (P)</label>
                  <span class="source-tag manual-tag" id="tagSourceP">Manual Entry</span>
                </div>
                <div class="feature-input-row">
                  <input type="number" step="1" min="5" max="145" id="inputP" class="feature-field" placeholder="e.g. 42" required />
                  <span class="feature-unit">kg/ha</span>
                </div>
                <div class="feature-hint">Dataset range: 5 – 145 kg/ha</div>
                <div class="feature-warning" id="warnP"></div>
              </div>

              <!-- 3. Potassium (K) -->
              <div class="feature-input-card">
                <div class="feature-card-header">
                  <label for="inputK" class="feature-title">Potassium (K)</label>
                  <span class="source-tag manual-tag" id="tagSourceK">Manual Entry</span>
                </div>
                <div class="feature-input-row">
                  <input type="number" step="1" min="5" max="205" id="inputK" class="feature-field" placeholder="e.g. 43" required />
                  <span class="feature-unit">kg/ha</span>
                </div>
                <div class="feature-hint">Dataset range: 5 – 205 kg/ha</div>
                <div class="feature-warning" id="warnK"></div>
              </div>

              <!-- 4. Temperature -->
              <div class="feature-input-card feature-sensor-card">
                <div class="feature-card-header">
                  <label for="inputTemp" class="feature-title">Ambient Temperature</label>
                  <div style="display:flex; gap:6px;">
                    <span class="source-tag sensor-tag" id="tagSourceTemp">DHT11 Sensor</span>
                    <button type="button" class="btn-micro-toggle" id="btnToggleTempOverride" onclick="toggleTempOverride()" title="Toggle manual temperature override">Override</button>
                  </div>
                </div>
                <div class="feature-input-row">
                  <input type="number" step="0.1" min="8.8" max="43.7" id="inputTemp" class="feature-field" placeholder="e.g. 25.4" required />
                  <span class="feature-unit">°C</span>
                </div>
                <div class="feature-hint">Dataset range: 8.8 – 43.7 °C</div>
                <div class="feature-warning" id="warnTemp"></div>
              </div>

              <!-- 5. Humidity -->
              <div class="feature-input-card feature-sensor-card">
                <div class="feature-card-header">
                  <label for="inputHum" class="feature-title">Relative Humidity</label>
                  <div style="display:flex; gap:6px;">
                    <span class="source-tag sensor-tag" id="tagSourceHum">DHT11 Sensor</span>
                    <button type="button" class="btn-micro-toggle" id="btnToggleHumOverride" onclick="toggleHumOverride()" title="Toggle manual humidity override">Override</button>
                  </div>
                </div>
                <div class="feature-input-row">
                  <input type="number" step="0.1" min="14.3" max="100.0" id="inputHum" class="feature-field" placeholder="e.g. 62.0" required />
                  <span class="feature-unit">%</span>
                </div>
                <div class="feature-hint">Dataset range: 14.3 – 100.0 %</div>
                <div class="feature-warning" id="warnHum"></div>
              </div>

              <!-- 6. Soil pH -->
              <div class="feature-input-card">
                <div class="feature-card-header">
                  <label for="inputPh" class="feature-title">Soil pH</label>
                  <span class="source-tag manual-tag" id="tagSourcePh">Manual Entry</span>
                </div>
                <div class="feature-input-row">
                  <input type="number" step="0.1" min="3.5" max="9.9" id="inputPh" class="feature-field" placeholder="e.g. 6.5" required />
                  <span class="feature-unit">pH</span>
                </div>
                <div class="feature-hint">Dataset range: 3.5 – 9.9 pH</div>
                <div class="feature-warning" id="warnPh"></div>
              </div>

              <!-- 7. Rainfall -->
              <div class="feature-input-card">
                <div class="feature-card-header">
                  <label for="inputRain" class="feature-title">Rainfall</label>
                  <span class="source-tag manual-tag" id="tagSourceRain">Manual Entry</span>
                </div>
                <div class="feature-input-row">
                  <input type="number" step="0.1" min="20.2" max="298.6" id="inputRain" class="feature-field" placeholder="e.g. 202.9" required />
                  <span class="feature-unit">mm</span>
                </div>
                <div class="feature-hint">Dataset range: 20.2 – 298.6 mm</div>
                <div class="feature-warning" id="warnRain"></div>
              </div>
            </div>

            <!-- Submit Button Area -->
            <div class="predict-actions-row">
              <button type="submit" id="btnPredictCrop" class="btn-predict-primary">
                <span id="btnPredictSpinner" class="btn-spinner" style="display:none;"></span>
                <span id="btnPredictText">Predict Optimal Crop on ESP32</span>
              </button>
              <button type="button" class="btn-clean-action" onclick="resetCropForm()">Reset Inputs</button>
            </div>
          </form>

          <!-- Recommendation Result Card Area -->
          <div id="predictionResultArea" style="display: none; margin-top: 24px;">
            <div class="result-hero-card">
              <div class="result-header">
                <div>
                  <div class="result-super-title">ESP32 ON-DEVICE PREDICTION RESULT</div>
                  <h3 class="result-crop-name" id="resCropName">Rice</h3>
                </div>
                <div class="result-badge-purity">
                  <span class="purity-title">Leaf Purity Score</span>
                  <span class="purity-number" id="resPurityScore">100%</span>
                  <span class="purity-sub">(Decision Tree Leaf)</span>
                </div>
              </div>

              <div class="result-details-grid">
                <div class="detail-pill">
                  <span class="detail-label">Model Engine:</span>
                  <strong id="resModelVersion">CROP-SMART-CropDecisionTree-v2.0</strong>
                </div>
                <div class="detail-pill">
                  <span class="detail-label">Path Depth:</span>
                  <strong id="resPathDepth">7 comparisons</strong>
                </div>
                <div class="detail-pill">
                  <span class="detail-label">Validation Status:</span>
                  <strong class="text-emerald" id="resValidStatus">All 7 features verified</strong>
                </div>
                <div class="detail-pill">
                  <span class="detail-label">Inference Target:</span>
                  <strong id="resInferenceTarget">Local ESP32 Node</strong>
                </div>
              </div>

              <!-- Crop Agronomic Profile Info -->
              <div class="crop-agronomic-profile" id="resCropProfile">
                <!-- Dynamically populated agronomic description -->
              </div>

              <!-- Warnings List (if any out-of-bounds) -->
              <div id="resWarningsBox" class="result-warnings-box" style="display:none;">
                <strong>Input Range Advisory:</strong>
                <ul id="resWarningsList"></ul>
              </div>

              <!-- Agronomic Disclaimer -->
              <div class="result-disclaimer">
                <strong>Agronomic Notice:</strong> This recommendation is generated from mathematical decision boundaries derived from 2,200 verified agricultural records. Regional soil micro-nutrients, market demand, seed variety, and irrigation infrastructure must be evaluated before sowing.
              </div>
            </div>
          </div>
        </div>
      </section>

      <!-- ============================================================== -->
      <!-- SECTION 4: SOIL ANALYTICS                                      -->
      <!-- ============================================================== -->
      <section id="tab-soil" class="tab-view">
        <div class="card-section">
          <div class="section-header-row">
            <div>
              <h2 class="section-heading">Soil Moisture Analytics</h2>
              <p class="section-sub">Capacitive sensor calibration, condition bands, and moisture trend curves</p>
            </div>
          </div>

          <div class="lower-grid">
            <!-- Soil Condition Card -->
            <div class="metric-card">
              <div class="metric-card-header"><span class="metric-label">Capacitive Sensor Status</span></div>
              <div class="metric-card-body">
                <div class="metric-icon-box blue-box">
                  <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                    <path d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z"/>
                  </svg>
                </div>
                <div>
                  <span id="soilAnalyticsPercent" class="metric-card-value">--%</span>
                </div>
              </div>
              <div class="metric-card-footer">
                <span>Status: <strong id="soilAnalyticsCondition">--</strong></span>
                <span>Pin: GPIO 34 (ADC1)</span>
              </div>
            </div>

            <!-- Calibration Card -->
            <div class="metric-card">
              <div class="metric-card-header"><span class="metric-label">ADC Calibration Counts</span></div>
              <div class="metric-card-body">
                <div class="metric-icon-box amber-box">
                  <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                    <line x1="18" y1="20" x2="18" y2="10"/><line x1="12" y1="20" x2="12" y2="4"/><line x1="6" y1="20" x2="6" y2="14"/>
                  </svg>
                </div>
                <div>
                  <span id="soilAnalyticsRaw" class="metric-card-value">--</span><span class="metric-unit">counts</span>
                </div>
              </div>
              <div class="metric-card-footer">
                <span>Dry Air: 3000 | Saturated Water: 1300</span>
              </div>
            </div>

            <!-- Moisture Band Card -->
            <div class="metric-card">
              <div class="metric-card-header"><span class="metric-label">Soil State Band</span></div>
              <div class="metric-card-body">
                <div class="metric-icon-box emerald-box">
                  <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                    <path d="M22 11.08V12a10 10 0 1 1-5.93-9.14"/><polyline points="22 4 12 14.01 9 11.01"/>
                  </svg>
                </div>
                <div>
                  <span id="soilAnalyticsBand" class="metric-card-value" style="font-size:1.4rem;">--</span>
                </div>
              </div>
              <div class="metric-card-footer">
                <span>Healthy Root Range: 40% – 70%</span>
              </div>
            </div>
          </div>
        </div>
      </section>

      <!-- ============================================================== -->
      <!-- SECTION 5: ENVIRONMENTAL ANALYTICS                             -->
      <!-- ============================================================== -->
      <section id="tab-environment" class="tab-view">
        <div class="card-section">
          <div class="section-header-row">
            <div>
              <h2 class="section-heading">Microclimate & Environmental Analytics</h2>
              <p class="section-sub">Ambient thermal stability, relative humidity, and atmospheric comfort indices</p>
            </div>
          </div>

          <div class="lower-grid">
            <div class="metric-card">
              <div class="metric-card-header"><span class="metric-label">Ambient Temperature</span></div>
              <div class="metric-card-body">
                <div class="metric-icon-box amber-box">
                  <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                    <path d="M14 14.76V3.5a2.5 2.5 0 0 0-5 0v11.26a4.5 4.5 0 1 0 5 0z"/>
                  </svg>
                </div>
                <div>
                  <span id="envAnalyticsTemp" class="metric-card-value">--</span><span class="metric-unit">°C</span>
                </div>
              </div>
              <div class="metric-card-footer">
                <span>DHT11 Sensor on GPIO 4</span>
              </div>
            </div>

            <div class="metric-card">
              <div class="metric-card-header"><span class="metric-label">Relative Humidity</span></div>
              <div class="metric-card-body">
                <div class="metric-icon-box emerald-box">
                  <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                    <path d="M12 2.69l5.66 5.66a8 8 0 1 1-11.31 0z"/>
                  </svg>
                </div>
                <div>
                  <span id="envAnalyticsHum" class="metric-card-value">--</span><span class="metric-unit">%</span>
                </div>
              </div>
              <div class="metric-card-footer">
                <span>Optimal crop humidity: 50 – 80%</span>
              </div>
            </div>

            <div class="metric-card">
              <div class="metric-card-header"><span class="metric-label">Vapor Pressure Deficit (VPD)</span></div>
              <div class="metric-card-body">
                <div class="metric-icon-box purple-box">
                  <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                    <circle cx="12" cy="12" r="10"/><polyline points="12 6 12 12 14 14"/>
                  </svg>
                </div>
                <div>
                  <span id="envAnalyticsVpd" class="metric-card-value">--</span><span class="metric-unit">kPa</span>
                </div>
              </div>
              <div class="metric-card-footer">
                <span>Transpiration Stress Indicator</span>
              </div>
            </div>
          </div>
        </div>
      </section>

      <!-- ============================================================== -->
      <!-- SECTION 6: ML MODEL INFORMATION                                -->
      <!-- ============================================================== -->
      <section id="tab-model" class="tab-view">
        <div class="card-section">
          <div class="section-header-row">
            <div>
              <div style="display:flex; align-items:center; gap:8px;">
                <h2 class="section-heading">Machine Learning Model Architecture</h2>
                <span class="badge-ai-pill">ESP32 Native Flash</span>
              </div>
              <p class="section-sub">Trained Decision Tree Classifier optimized for embedded microcontrollers</p>
            </div>
            <div class="model-badge-box">
              <span class="tag-status-pill green-pill">Zero RAM Allocation</span>
              <span class="tag-status-pill blue-pill">Execution: &lt;1 µs</span>
            </div>
          </div>

          <!-- Model Specs KPI Cards -->
          <div class="model-kpi-grid">
            <div class="model-kpi-card">
              <span class="kpi-title">Test Accuracy</span>
              <span class="kpi-value text-emerald">97.95%</span>
              <span class="kpi-sub">431 / 440 test samples</span>
            </div>
            <div class="model-kpi-card">
              <span class="kpi-title">5-Fold CV Accuracy</span>
              <span class="kpi-value text-blue">98.52%</span>
              <span class="kpi-sub">&plusmn; 0.68% stratified split</span>
            </div>
            <div class="model-kpi-card">
              <span class="kpi-title">Macro F1-Score</span>
              <span class="kpi-value text-purple">0.9794</span>
              <span class="kpi-sub">Balanced across all 22 crops</span>
            </div>
            <div class="model-kpi-card">
              <span class="kpi-title">Decision Nodes</span>
              <span class="kpi-value">75</span>
              <span class="kpi-sub">Max depth: 13 comparisons</span>
            </div>
            <div class="model-kpi-card">
              <span class="kpi-title">Flash Memory Size</span>
              <span class="kpi-value">~1.2 KB</span>
              <span class="kpi-sub">0.09% of ESP32 Flash</span>
            </div>
            <div class="model-kpi-card">
              <span class="kpi-title">Inference Latency</span>
              <span class="kpi-value">&lt; 1 µs</span>
              <span class="kpi-sub">Xtensa dual-core @ 240MHz</span>
            </div>
          </div>

          <!-- 22 Supported Crop Classes Grid -->
          <div style="margin-top:24px;">
            <h3 class="subsection-title">22 Supported Crop Categories:</h3>
            <div class="crop-tags-container" id="supportedCropsList">
              <!-- Populated dynamically via JS -->
            </div>
          </div>

          <!-- Confusion Matrix Heatmap -->
          <div style="margin-top:28px;">
            <div class="section-header-row">
              <div>
                <h3 class="subsection-title">Evaluation Confusion Matrix (440 Test Samples)</h3>
                <p class="section-sub">Diagonal cells indicate correct classification. Off-diagonal cells indicate confusion.</p>
              </div>
            </div>
            <div class="matrix-scroll-wrapper" id="confusionMatrixContainer">
              <!-- Rendered via JS -->
            </div>
          </div>
        </div>
      </section>

      <!-- ============================================================== -->
      <!-- SECTION 7: DEVICE MANAGEMENT                                   -->
      <!-- ============================================================== -->
      <section id="tab-device" class="tab-view">
        <div class="card-section">
          <div class="section-header-row">
            <div>
              <h2 class="section-heading">ESP32 Hardware & Network Diagnostics</h2>
              <p class="section-sub">Pinout assignments, Wi-Fi SoftAP status, and remote hardware actuators</p>
            </div>
          </div>

          <div class="lower-grid">
            <!-- Hardware Pinout Table Card -->
            <div class="hardware-card">
              <h3 class="subsection-title">Hardware Pin Assignments (DevKit V1)</h3>
              <table class="modern-data-table" style="margin-top:12px;">
                <thead>
                  <tr>
                    <th>Component</th>
                    <th>ESP32 Pin</th>
                    <th>Function</th>
                    <th>Notes</th>
                  </tr>
                </thead>
                <tbody>
                  <tr>
                    <td><strong>DHT11 Sensor</strong></td>
                    <td><code>GPIO 4</code></td>
                    <td>Digital I/O</td>
                    <td>Ambient temp & humidity</td>
                  </tr>
                  <tr>
                    <td><strong>Capacitive Soil</strong></td>
                    <td><code>GPIO 34</code></td>
                    <td>ADC1_CH6</td>
                    <td>Wi-Fi safe 12-bit analog input</td>
                  </tr>
                  <tr>
                    <td><strong>Onboard Blue LED</strong></td>
                    <td><code>GPIO 2</code></td>
                    <td>Digital Output</td>
                    <td>Status indicator & remote toggle</td>
                  </tr>
                </tbody>
              </table>
            </div>

            <!-- Wi-Fi SoftAP Diagnostics Card -->
            <div class="hardware-card">
              <h3 class="subsection-title">Standalone Wi-Fi SoftAP</h3>
              <div class="diagnostic-list" style="margin-top:12px;">
                <div class="diag-row">
                  <span>SoftAP Network SSID:</span>
                  <strong>soil</strong>
                </div>
                <div class="diag-row">
                  <span>SoftAP Password:</span>
                  <strong>12345678</strong>
                </div>
                <div class="diag-row">
                  <span>ESP32 Gateway IP:</span>
                  <strong>192.168.4.1</strong>
                </div>
                <div class="diag-row">
                  <span>Connected Stations:</span>
                  <strong id="diagConnectedClients">1</strong>
                </div>
                <div class="diag-row">
                  <span>Device Uptime:</span>
                  <strong id="diagUptime">--</strong>
                </div>
              </div>

              <!-- Remote Hardware LED Control Button -->
              <div style="margin-top: 18px; padding-top: 16px; border-top: 1px solid var(--border-subtle);">
                <div style="display:flex; justify-content:space-between; align-items:center;">
                  <div>
                    <div style="font-weight:600; font-size:0.9rem;">Onboard LED (GPIO 2)</div>
                    <div style="font-size:0.75rem; color:var(--text-muted);" id="deviceLedStatusText">Current state: OFF</div>
                  </div>
                  <button id="deviceLedBtn" class="btn-clean-action" onclick="toggleLed()">Toggle LED</button>
                </div>
              </div>
            </div>
          </div>
        </div>
      </section>

      <!-- ============================================================== -->
      <!-- SECTION 8: SETTINGS                                            -->
      <!-- ============================================================== -->
      <section id="tab-settings" class="tab-view">
        <div class="card-section">
          <div class="section-header-row">
            <div>
              <h2 class="section-heading">Dashboard Configuration & Calibration</h2>
              <p class="section-sub">Manage network endpoints, polling intervals, and capacitive sensor thresholds</p>
            </div>
          </div>

          <div class="settings-form-wrapper">
            <div class="settings-group">
              <label for="ipInputSettings" class="settings-label">ESP32 Target Node Address:</label>
              <div style="display:flex; gap:10px; max-width:480px;">
                <input type="text" id="ipInputSettings" class="feature-field" placeholder="http://192.168.4.1" />
                <button class="header-btn header-btn-primary" onclick="saveEsp32Ip(document.getElementById('ipInputSettings').value)">Save Node</button>
              </div>
              <div class="feature-hint" style="margin-top:6px;">Default SoftAP address: <code>http://192.168.4.1</code></div>
            </div>

            <div class="settings-group" style="margin-top:20px;">
              <label for="selectPollInterval" class="settings-label">Telemetry Polling Interval:</label>
              <select id="selectPollInterval" class="feature-field" style="max-width:260px;" onchange="changePollInterval(this.value)">
                <option value="1000">1.0 second (High frequency)</option>
                <option value="2000" selected>2.0 seconds (Recommended)</option>
                <option value="5000">5.0 seconds (Power saver)</option>
                <option value="0">Manual only (Pause polling)</option>
              </select>
            </div>

            <div class="settings-group" style="margin-top:24px; padding-top:20px; border-top:1px solid var(--border-subtle);">
              <h3 class="subsection-title">Data Storage & Session Reset</h3>
              <p class="section-sub" style="margin-bottom:12px;">Clear local telemetry cache and restore default settings.</p>
              <button class="btn-clean-action" onclick="resetAllSettings()">Clear Cached Session Data</button>
            </div>
          </div>
        </div>
      </section>
    </main>
  </div>

  <script>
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

</script>
</body>
</html>

)HTML";

// ==============================================================================
// 7. READ SENSORS
// ==============================================================================
void readSensors() {
  // Read analog soil moisture on ADC1 (GPIO 34)
  long sum = 0;
  for (int i = 0; i < 5; i++) {
    sum += analogRead(SOIL_PIN);
    delay(2);
  }
  soilRaw = (int)(sum / 5);

  // Convert raw reading into calibrated percentage
  int percentage = map(soilRaw, SOIL_DRY_VALUE, SOIL_WET_VALUE, 0, 100);
  soilPercent = constrain(percentage, 0, 100);
  soilValid = (soilRaw >= 100 && soilRaw <= 4050);

  // Read DHT11 Temperature & Humidity
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  temperatureC = t;
  humidity = h;
}

// Lightweight JSON Float Extractor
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
// 8. DASHBOARD ROUTE (GET /)
// ==============================================================================
void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", DASHBOARD);
}

// ==============================================================================
// 9. JSON SENSOR API (GET /api/readings)
// ==============================================================================
void handleReadings() {
  String json = "{";
  json += "\"device_id\":\"" + String(DEVICE_ID) + "\",";
  json += "\"soil_raw\":" + String(soilRaw) + ",";
  json += "\"soil_moisture\":" + (soilValid ? String(soilPercent) : "null") + ",";
  json += "\"temperature\":" + (isnan(temperatureC) ? "null" : String(temperatureC, 1)) + ",";
  json += "\"humidity\":" + (isnan(humidity) ? "null" : String(humidity, 1)) + ",";
  json += "\"wifi_status\":\"Access Point Active (192.168.4.1)\",";
  json += "\"wifi_connected\":true,";
  json += "\"ap_ssid\":\"soil\",";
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

  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  server.sendHeader("Access-Control-Allow-Private-Network", "true");
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.send(200, "application/json", json);
}

// ==============================================================================
// 10. ON-DEVICE CROP PREDICTION (POST /api/predict)
// ==============================================================================
void handleApiPredict() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "POST, GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");

  float n = NAN, p = NAN, k = NAN;
  float temp = NAN, hum = NAN, ph = NAN, rain = NAN;

  if (server.hasArg("N")) n = server.arg("N").toFloat();
  if (server.hasArg("P")) p = server.arg("P").toFloat();
  if (server.hasArg("K")) k = server.arg("K").toFloat();
  if (server.hasArg("temperature")) temp = server.arg("temperature").toFloat();
  if (server.hasArg("humidity")) hum = server.arg("humidity").toFloat();
  if (server.hasArg("ph")) ph = server.arg("ph").toFloat();
  if (server.hasArg("rainfall")) rain = server.arg("rainfall").toFloat();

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

  String warnings = "";
  CropPredictionResult pred = predictCrop(n, p, k, temp, hum, ph, rain, warnings);

  if (!pred.valid) {
    String err = "{\"success\":false,\"status\":\"error\",\"error\":\"" + String(pred.error_message ? pred.error_message : "Inference failure") + "\",\"inputs_validated\":false}";
    server.send(400, "application/json", err);
    return;
  }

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

// ==============================================================================
// 11. MODEL METADATA (GET /api/model)
// ==============================================================================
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

// ==============================================================================
// 12. ONBOARD LED CONTROL (POST /api/led)
// ==============================================================================
void handleLed() {
  if (server.hasArg("state")) {
    String stateArg = server.arg("state");
    ledState = (stateArg == "1" || stateArg == "true" || stateArg == "on");
  } else {
    ledState = !ledState;
  }

  digitalWrite(LED_PIN, ledState ? HIGH : LOW);
  String response = "{\"success\":true,\"led\":" + String(ledState ? "true" : "false") + "}";
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "*");
  server.sendHeader("Access-Control-Allow-Private-Network", "true");
  server.send(200, "application/json", response);
}

// ==============================================================================
// 13. SETUP
// ==============================================================================
void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  analogReadResolution(12);
  dht.begin();

  // Standalone Access Point Mode
  IPAddress apIP(192, 168, 4, 1);
  IPAddress apGateway(192, 168, 4, 1);
  IPAddress apSubnet(255, 255, 255, 0);

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(apIP, apGateway, apSubnet);
  WiFi.softAP("soil", "12345678");

  // Register HTTP endpoints
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/readings", HTTP_GET, handleReadings);
  server.on("/api/predict", HTTP_POST, handleApiPredict);
  server.on("/api/predict", HTTP_GET, handleApiPredict);
  server.on("/api/model", HTTP_GET, handleApiModel);
  server.on("/api/led", HTTP_POST, handleLed);
  server.on("/api/led", HTTP_GET, handleLed);

  auto handleCors = []() {
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    server.sendHeader("Access-Control-Allow-Headers", "*");
    server.sendHeader("Access-Control-Allow-Private-Network", "true");
    server.send(204);
  };

  server.on("/api/readings", HTTP_OPTIONS, handleCors);
  server.on("/api/predict", HTTP_OPTIONS, handleCors);
  server.on("/api/model", HTTP_OPTIONS, handleCors);
  server.on("/api/led", HTTP_OPTIONS, handleCors);

  server.begin();

  // Initial read
  readSensors();

  Serial.println();
  Serial.println(F("=================================================="));
  Serial.println(F(" CROP SMART ESP32 AI Standalone Monitor           "));
  Serial.println(F(" Wi-Fi Mode : SoftAP (SSID: soil, Pass: 12345678) "));
  Serial.println(F(" Web URL    : http://192.168.4.1/                 "));
  Serial.println(F("=================================================="));
}

// ==============================================================================
// 14. MAIN LOOP
// ==============================================================================
void loop() {
  server.handleClient();

  unsigned long currentMillis = millis();

  // Read sensors every 2 seconds
  if (currentMillis - lastSensorRead >= 2000) {
    lastSensorRead = currentMillis;
    readSensors();

    Serial.print(F("Soil raw: "));
    Serial.print(soilRaw);
    Serial.print(F(" | Moisture: "));
    Serial.print(soilPercent);
    Serial.print(F("%"));

    Serial.print(F(" | Temperature: "));
    if (isnan(temperatureC)) {
      Serial.print(F("Unavailable"));
    } else {
      Serial.print(temperatureC, 1);
      Serial.print(F(" C"));
    }

    Serial.print(F(" | Humidity: "));
    if (isnan(humidity)) {
      Serial.println(F("Unavailable"));
    } else {
      Serial.print(humidity, 1);
      Serial.println(F("%"));
    }
  }
}

