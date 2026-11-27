/**
 * Helper to sync public/ files into PROGMEM strings for:
 *  - soil/soil.ino (DASHBOARD[] PROGMEM)
 *  - firmware/esp32_soil_iot/index_html.h (INDEX_HTML[] PROGMEM)
 */

const fs = require('fs');
const path = require('path');

const publicDir = path.join(__dirname, '../public');
const htmlFile = path.join(publicDir, 'index.html');
const cssFile = path.join(publicDir, 'css/dashboard.css');
const jsFile = path.join(publicDir, 'js/dashboard.js');

const htmlContent = fs.readFileSync(htmlFile, 'utf8');
const cssContent = fs.readFileSync(cssFile, 'utf8');
const jsContent = fs.readFileSync(jsFile, 'utf8');

// Replace <link rel="stylesheet" href="css/dashboard.css"> with <style>...</style>
// Replace <script src="js/dashboard.js"></script> with <script>...</script>
let bundled = htmlContent.replace(
  '<link rel="stylesheet" href="css/dashboard.css">',
  `<style>\n${cssContent}\n</style>`
);

bundled = bundled.replace(
  '<script src="js/dashboard.js"></script>',
  `<script>\n${jsContent}\n</script>`
);

// 1. Update soil/soil.ino
const soilInoPath = path.join(__dirname, '../soil/soil.ino');
let soilIno = fs.readFileSync(soilInoPath, 'utf8');
soilIno = soilIno.replace(
  /const char DASHBOARD\[\] PROGMEM = R"HTML\([\s\S]*?\)HTML";/,
  `const char DASHBOARD[] PROGMEM = R"HTML(\n${bundled}\n)HTML";`
);
fs.writeFileSync(soilInoPath, soilIno, 'utf8');
console.log('Updated soil/soil.ino successfully.');

// 2. Update firmware/esp32_soil_iot/index_html.h
const indexHtmlHPath = path.join(__dirname, '../firmware/esp32_soil_iot/index_html.h');
let indexHtmlH = fs.readFileSync(indexHtmlHPath, 'utf8');
indexHtmlH = indexHtmlH.replace(
  /const char INDEX_HTML\[\] PROGMEM = R"rawliteral\([\s\S]*?\)rawliteral";/,
  `const char INDEX_HTML[] PROGMEM = R"rawliteral(\n${bundled}\n)rawliteral";`
);
fs.writeFileSync(indexHtmlHPath, indexHtmlH, 'utf8');
console.log('Updated firmware/esp32_soil_iot/index_html.h successfully.');

// 3. Update sibling esp32soil/esp32_soil_iot/index_html.h if present
const extEsp32Path = path.join(__dirname, '../../esp32soil/esp32_soil_iot/index_html.h');
if (fs.existsSync(extEsp32Path)) {
  fs.writeFileSync(extEsp32Path, indexHtmlH, 'utf8');
  console.log('Updated sibling esp32soil/esp32_soil_iot/index_html.h successfully.');
}

