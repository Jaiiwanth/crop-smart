/**
 * CROP SMART - Local Web Dashboard & ESP32 Proxy Server
 * 
 * Runs on Ubuntu laptop (http://localhost:3000).
 * Serves the responsive smart-agriculture dashboard and transparently
 * proxies HTTP requests to the ESP32 on the local Wi-Fi network
 * (bypassing any browser CORS or Private Network Access restrictions).
 * 
 * Uses ONLY built-in Node.js modules (http, url, fs, path, os).
 * No external npm packages or internet access required.
 */

const http = require('http');
const url = require('url');
const fs = require('fs');
const path = require('path');
const os = require('os');

const PORT = process.env.PORT ? parseInt(process.env.PORT, 10) : 3000;
const HOST = '0.0.0.0';
const PUBLIC_DIR = path.join(__dirname, '../public');

// MIME types dictionary for static file serving
const MIME_TYPES = {
  '.html': 'text/html; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.js': 'application/javascript; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.jpg': 'image/jpeg',
  '.jpeg': 'image/jpeg',
  '.ico': 'image/x-icon'
};

// Discover local Wi-Fi / LAN IP addresses on the Ubuntu laptop
function getLocalIpAddresses() {
  const interfaces = os.networkInterfaces();
  const addresses = [];
  for (const name of Object.keys(interfaces)) {
    for (const iface of interfaces[name]) {
      if (iface.family === 'IPv4' && !iface.internal) {
        addresses.push({ interface: name, address: iface.address });
      }
    }
  }
  return addresses;
}

let configuredEsp32Host = process.env.ESP32_HOST || '192.168.4.1';

// Restrict proxy target to configured ESP32 host or private RFC 1918 LAN addresses
function isAllowedHost(hostname) {
  if (!hostname) return false;
  const hostOnly = hostname.split(':')[0].toLowerCase();
  if (hostname === configuredEsp32Host || hostOnly === configuredEsp32Host) return true;
  if (hostOnly === 'localhost' || hostOnly === '127.0.0.1') return true;
  // RFC 1918 Private IPv4 ranges
  if (/^10\.\d{1,3}\.\d{1,3}\.\d{1,3}$/.test(hostOnly)) return true;
  if (/^192\.168\.\d{1,3}\.\d{1,3}$/.test(hostOnly)) return true;
  if (/^172\.(1[6-9]|2\d|3[01])\.\d{1,3}\.\d{1,3}$/.test(hostOnly)) return true;
  return false;
}

// Restrict target path to ESP32 API endpoints
function isAllowedPath(pathname) {
  return pathname === '/api/readings' || pathname === '/api/led' || pathname === '/api/predict' || pathname === '/api/model';
}

// Proxy an HTTP request to the ESP32 over the local Wi-Fi interface
function proxyToEsp32(clientReq, clientRes, targetUrlString) {
  let parsedTarget;
  try {
    parsedTarget = new URL(targetUrlString);
  } catch (err) {
    clientRes.writeHead(400, {
      'Content-Type': 'application/json',
      'Access-Control-Allow-Origin': '*'
    });
    clientRes.end(JSON.stringify({ error: 'Invalid target URL: ' + targetUrlString, connected: false }));
    return;
  }

  // Ensure request is HTTP
  if (parsedTarget.protocol !== 'http:') {
    clientRes.writeHead(400, {
      'Content-Type': 'application/json',
      'Access-Control-Allow-Origin': '*'
    });
    clientRes.end(JSON.stringify({ error: 'Only http:// is supported for local ESP32 communication', connected: false }));
    return;
  }

  // Security guard: Prevent open proxy abuse (only allowed local ESP32 hosts and paths)
  if (!isAllowedHost(parsedTarget.hostname)) {
    clientRes.writeHead(403, {
      'Content-Type': 'application/json',
      'Access-Control-Allow-Origin': '*'
    });
    clientRes.end(JSON.stringify({
      error: `Access to ${parsedTarget.hostname} forbidden. Proxy is restricted to local ESP32 devices and private subnets.`,
      connected: false
    }));
    return;
  }

  if (!isAllowedPath(parsedTarget.pathname)) {
    clientRes.writeHead(403, {
      'Content-Type': 'application/json',
      'Access-Control-Allow-Origin': '*'
    });
    clientRes.end(JSON.stringify({
      error: `Endpoint ${parsedTarget.pathname} forbidden. Proxy only allows /api/readings, /api/predict, /api/model, and /api/led.`,
      connected: false
    }));
    return;
  }

  const headers = {
    'User-Agent': 'CROP-SMART-Dashboard/3.1'
  };
  if (clientReq.headers['content-type']) {
    headers['content-type'] = clientReq.headers['content-type'];
  }
  if (clientReq.headers['content-length']) {
    headers['content-length'] = clientReq.headers['content-length'];
  }

  const options = {
    hostname: parsedTarget.hostname,
    port: parsedTarget.port || 80,
    path: parsedTarget.pathname + parsedTarget.search,
    method: clientReq.method,
    headers: headers,
    timeout: 3000
  };

  const proxyReq = http.request(options, (proxyRes) => {
    clientRes.writeHead(proxyRes.statusCode, {
      'Content-Type': proxyRes.headers['content-type'] || 'application/json',
      'Access-Control-Allow-Origin': '*',
      'Access-Control-Allow-Methods': 'GET, POST, OPTIONS',
      'Access-Control-Allow-Headers': '*',
      'Access-Control-Allow-Private-Network': 'true',
      'Cache-Control': 'no-cache, no-store, must-revalidate'
    });
    proxyRes.pipe(clientRes);
  });

  proxyReq.on('timeout', () => {
    proxyReq.destroy();
    if (!clientRes.headersSent) {
      clientRes.writeHead(504, {
        'Content-Type': 'application/json',
        'Access-Control-Allow-Origin': '*',
        'Access-Control-Allow-Private-Network': 'true'
      });
      clientRes.end(JSON.stringify({
        error: `ESP32 connection timed out at ${parsedTarget.hostname}. Ensure your laptop is connected to the same Wi-Fi network.`,
        connected: false
      }));
    }
  });

  proxyReq.on('error', (err) => {
    if (!clientRes.headersSent) {
      clientRes.writeHead(503, {
        'Content-Type': 'application/json',
        'Access-Control-Allow-Origin': '*',
        'Access-Control-Allow-Private-Network': 'true'
      });
      clientRes.end(JSON.stringify({
        error: `Cannot reach ESP32 at ${parsedTarget.hostname} (${err.code || err.message}). Check Wi-Fi connection and ESP32 IP.`,
        connected: false
      }));
    }
  });

  // Pipe client request body if POST
  clientReq.pipe(proxyReq);
}

// Main HTTP Server
const server = http.createServer((req, res) => {
  const parsedUrl = url.parse(req.url, true);
  const pathname = parsedUrl.pathname;

  // Add CORS headers to all responses
  res.setHeader('Access-Control-Allow-Origin', '*');
  res.setHeader('Access-Control-Allow-Methods', 'GET, POST, OPTIONS');
  res.setHeader('Access-Control-Allow-Headers', '*');
  res.setHeader('Access-Control-Allow-Private-Network', 'true');

  if (req.method === 'OPTIONS') {
    res.writeHead(204);
    res.end();
    return;
  }

  // 1. Direct Dedicated ESP32 Endpoints
  if (pathname === '/api/esp32/readings' || pathname === '/api/readings') {
    proxyToEsp32(req, res, `http://${configuredEsp32Host}/api/readings`);
    return;
  }

  if (pathname === '/api/esp32/predict' || pathname === '/api/predict') {
    proxyToEsp32(req, res, `http://${configuredEsp32Host}/api/predict`);
    return;
  }

  if (pathname === '/api/esp32/model' || pathname === '/api/model') {
    proxyToEsp32(req, res, `http://${configuredEsp32Host}/api/model`);
    return;
  }

  if (pathname === '/api/esp32/led' || pathname === '/api/led') {
    const qs = parsedUrl.search || '';
    proxyToEsp32(req, res, `http://${configuredEsp32Host}/api/led${qs}`);
    return;
  }

  // 2. Server-side ESP32 IP Configuration Endpoint
  if (pathname === '/api/config/esp32-host') {
    if (req.method === 'POST') {
      let body = '';
      req.on('data', chunk => { body += chunk; });
      req.on('end', () => {
        try {
          const parsed = JSON.parse(body);
          const rawInput = (parsed.host || parsed.ip || parsed.url || parsed.baseUrl || '').trim();
          const newHost = rawInput.replace(/^https?:\/\//i, '').replace(/\/.*$/, '');
          if (newHost && isAllowedHost(newHost)) {
            configuredEsp32Host = newHost;
            res.writeHead(200, { 'Content-Type': 'application/json' });
            res.end(JSON.stringify({
              success: true,
              host: configuredEsp32Host,
              baseUrl: `http://${configuredEsp32Host}`,
              laptop_network: getLocalIpAddresses()
            }));
          } else {
            res.writeHead(400, { 'Content-Type': 'application/json' });
            res.end(JSON.stringify({ error: 'Invalid or disallowed IP address / URL format' }));
          }
        } catch (e) {
          res.writeHead(400, { 'Content-Type': 'application/json' });
          res.end(JSON.stringify({ error: 'Malformed JSON payload' }));
        }
      });
      return;
    }

    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify({
      host: configuredEsp32Host,
      baseUrl: `http://${configuredEsp32Host}`,
      laptop_network: getLocalIpAddresses()
    }));
    return;
  }

  // 3. Generic Target Proxy Endpoint (Guarded against arbitrary open proxying)
  if (pathname === '/api/proxy') {
    const target = parsedUrl.query.target;
    if (!target) {
      res.writeHead(400, { 'Content-Type': 'application/json' });
      res.end(JSON.stringify({ error: 'Missing ?target= parameter (e.g. ?target=http://10.76.80.75/api/readings)' }));
      return;
    }
    proxyToEsp32(req, res, target);
    return;
  }

  // 2. Health & System Diagnostics Endpoint (/api/health)
  if (pathname === '/api/health') {
    const info = {
      status: 'ok',
      service: 'CROP SMART Local Dashboard Server',
      version: '3.1.0',
      port: PORT,
      laptop_network: getLocalIpAddresses(),
      timestamp: new Date().toISOString()
    };
    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify(info, null, 2));
    return;
  }

  // 3. Static File Serving from public/
  let filePath = path.join(PUBLIC_DIR, pathname === '/' ? 'index.html' : pathname);

  // Prevent directory traversal
  if (!filePath.startsWith(PUBLIC_DIR)) {
    res.writeHead(403, { 'Content-Type': 'text/plain' });
    res.end('403 Forbidden');
    return;
  }

  fs.stat(filePath, (err, stats) => {
    if (err || !stats.isFile()) {
      // Fall back to index.html for client-side routing if requested path not found
      filePath = path.join(PUBLIC_DIR, 'index.html');
    }

    fs.readFile(filePath, (readErr, content) => {
      if (readErr) {
        res.writeHead(404, { 'Content-Type': 'text/plain' });
        res.end('404 Not Found');
        return;
      }

      const ext = path.extname(filePath).toLowerCase();
      const contentType = MIME_TYPES[ext] || 'application/octet-stream';

      res.writeHead(200, {
        'Content-Type': contentType,
        'Content-Length': Buffer.byteLength(content),
        'Cache-Control': ext === '.html' ? 'no-cache' : 'public, max-age=3600'
      });
      res.end(content);
    });
  });
});

server.listen(PORT, HOST, () => {
  const localIps = getLocalIpAddresses();
  console.log('===============================================================');
  console.log(' CROP SMART - ESP32 Smart Agriculture Dashboard');
  console.log('===============================================================');
  console.log(` Web Dashboard URL : http://localhost:${PORT}/`);
  localIps.forEach(net => {
    console.log(` LAN Access URL    : http://${net.address}:${PORT}/ (${net.interface})`);
  });
  console.log(` Proxy API Service : http://localhost:${PORT}/api/proxy?target=http://<ESP32_IP>/api/readings`);
  console.log(` Default ESP32 Host: ${configuredEsp32Host} (SoftAP SSID 'soil')`);
  console.log('===============================================================');
});
