#ifndef CONFIG_H
#define CONFIG_H

// ==============================================================================
// Hardware Configuration & Network Settings
// ==============================================================================

#define DEVICE_ID             "CROP-SMART-ESP32"
#define FIRMWARE_VERSION      "2.0.0-HTTP"

// Wi-Fi Credentials
#define WIFI_SSID             "soil"
#define WIFI_PASSWORD         "12345678"

// Hardware Pin Assignments (ESP32 DevKit V1)
#define ONBOARD_LED_PIN       2    // Built-in status/control LED
#define DHT_PIN               4    // DHT11 temperature & humidity data pin
#define SOIL_ADC_PIN          34   // Capacitive soil moisture sensor analog pin (ADC1_CH6)

// HTTP Server Port
#define HTTP_SERVER_PORT      80

// Capacitive Soil Moisture Sensor Calibration Counts (12-bit ADC: 0-4095)
// In air (dry): ~3000-3200
// In water (saturated): ~1300-1500
#define SOIL_AIR_VALUE        3000
#define SOIL_WATER_VALUE      1300

#endif // CONFIG_H
