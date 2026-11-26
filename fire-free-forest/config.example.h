// Copy this file to config.h before building:
//   cp config.example.h config.h
// Then fill in your WiFi and MQTT credentials.

#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

// ==================================================
// 1. DEVICE CONFIGURATION
// ==================================================

#define DEVICE_ID "FFF-DEVICE-ID"
#define MQTT_PREFIX "fire-free-forest"

// ==================================================
// 2. WIFI CONFIGURATION
// ==================================================

const char* WIFI_SSID = "YOUR-WIFI-SSID";
const char* WIFI_PASSWORD = "YOUR-WIFI-PASSWORD";

// ==================================================
// 3. MQTT CONFIGURATION
// ==================================================

const char* MQTT_HOST = "YOUR-MQTT-BROKER";
const uint16_t MQTT_PORT = 1883;

const char* MQTT_USERNAME = "";
const char* MQTT_PASSWORD = "";

// ==================================================
// 4. PIN CONFIGURATION
// ==================================================

// DHT11
#define DHT_PIN D4
#define DHT_TYPE DHT11

// CD4051 MULTIPLEXER
#define MUX_S0 D1
#define MUX_S1 D2
#define MUX_S2 D5

#define MUX_SIG A0

// CD4051 CHANNELS
#define CHANNEL_MQ2       0
#define CHANNEL_FLAME     1
#define CHANNEL_SOIL      2
#define CHANNEL_BATTERY   3

// BATTERY VOLTAGE CONFIGURATION

const float ADC_REFERENCE = 3.163;
const float ADC_MAX = 1023.0;

const float BATTERY_R1 = 22000.0;
const float BATTERY_R2 = 22000.0;

const int ADC_OFFSET = 15;

// Estimated Li-ion 18650 voltage-to-percentage mapping

const float batteryLevels[][2] = {
    {3.00,   0},
    {3.30,  10},
    {3.50,  20},
    {3.60,  30},
    {3.65,  40},
    {3.70,  50},
    {3.75,  60},
    {3.80,  70},
    {3.90,  80},
    {4.00,  90},
    {4.20, 100}
};

const int batteryLevelCount =
    sizeof(batteryLevels) / sizeof(batteryLevels[0]);

// ACTUATORS
#define RELAY_PIN D7
#define BUZZER_PIN D6

// FLAME DETECTION POLARITY
#define FLAME_ACTIVE_BELOW true

// RELAY CONFIGURATION
#define RELAY_ON LOW
#define RELAY_OFF HIGH

// ==================================================
// 5. SENSOR THRESHOLDS
// ==================================================

#define MQ2_THRESHOLD 500
#define FLAME_THRESHOLD 500

#define TEMPERATURE_THRESHOLD 40.0

// ==================================================
// 6. INTERVAL CONFIGURATION
// ==================================================

#define SENSOR_INTERVAL 2000UL
#define ENVIRONMENT_INTERVAL 300000UL
#define FIRE_INTERVAL 5000UL
#define DEVICE_INTERVAL 300000UL

#define FIRMWARE_VERSION "1.4.0"

#define RECONNECT_INTERVAL 3000UL
#define SMOKE_BUZZER_INTERVAL 300UL

#endif
