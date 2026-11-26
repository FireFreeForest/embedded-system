#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Adafruit_Sensor.h>
#include <DHT.h>
#include <DHT_U.h>
#include <time.h>

#include "config.h"

// ==================================================
// OBJECTS
// ==================================================

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

DHT_Unified dht(DHT_PIN, DHT_TYPE);

// ==================================================
// MQTT TOPICS
// ==================================================

String baseTopic =
    String(MQTT_PREFIX) + "/" + DEVICE_ID;

String environmentTopic =
    baseTopic + "/telemetry/environment";

String fireTopic =
    baseTopic + "/telemetry/fire";

String deviceTopic =
    baseTopic + "/telemetry/device";

String eventTopic =
    baseTopic + "/event";

String commandTopic =
    baseTopic + "/command";

String ackTopic =
    baseTopic + "/command/ack";

// ==================================================
// SENSOR VARIABLES
// ==================================================

float temperature = NAN;
float humidity = NAN;

int mq2Value = 0;
int flameValue = 0;
int soilValue = 0;

float batteryVoltage = 0.0;
int batteryPercentage = 0;

bool flameDetected = false;
bool smokeDetected = false;

// ==================================================
// ACTUATOR VARIABLES
// ==================================================

bool pumpState = false;
bool buzzerState = false;
bool buzzerOutputState = false;

bool automaticPumpActive = false;

unsigned long pumpStartTime = 0;
unsigned long pumpDuration = 0;

// ==================================================
// TIMER VARIABLES
// ==================================================

unsigned long lastSensorRead = 0;
unsigned long lastEnvironmentPublish = 0;
unsigned long lastFirePublish = 0;
unsigned long lastDevicePublish = 0;
unsigned long lastReconnect = 0;
unsigned long lastWiFiAttempt = 0;

// ==================================================
// EVENT STATES
// ==================================================

bool previousFlame = false;
bool previousSmoke = false;
bool previousHighTemp = false;
bool previousSensorError = false;

// ==================================================
// BUZZER VARIABLES
// ==================================================

unsigned long lastBuzzerToggle = 0;
bool smokeBuzzerMode = false;

// ==================================================
// SETUP
// ==================================================

void setup() {
    Serial.begin(115200);

    delay(500);

    Serial.println();
    Serial.println("================================");
    Serial.println("       FIRE FREE FOREST");
    Serial.println("================================");

    Serial.print("[DEVICE] ID: ");
    Serial.println(DEVICE_ID);

    // MULTIPLEXER GPIO CONFIGURATION

    pinMode(MUX_S0, OUTPUT);
    pinMode(MUX_S1, OUTPUT);
    pinMode(MUX_S2, OUTPUT);

    // INITIALIZE MULTIPLEXER TO CHANNEL 0

    digitalWrite(MUX_S0, LOW);
    digitalWrite(MUX_S1, LOW);
    digitalWrite(MUX_S2, LOW);

    // ACTUATOR GPIO CONFIGURATION

    pinMode(RELAY_PIN, OUTPUT);
    pinMode(BUZZER_PIN, OUTPUT);

    // INITIAL ACTUATOR STATE

    digitalWrite(RELAY_PIN, RELAY_OFF);
    digitalWrite(BUZZER_PIN, LOW);

    // DHT11 INITIALIZATION

    Serial.println("[DHT11] Initializing...");

    dht.begin();

    sensor_t sensor;

    dht.temperature().getSensor(&sensor);

    Serial.print("[DHT11] Temperature Sensor: ");
    Serial.println(sensor.name);

    dht.humidity().getSensor(&sensor);

    Serial.print("[DHT11] Humidity Sensor: ");
    Serial.println(sensor.name);

    Serial.println("[DHT11] Initialized!");

    // MULTIPLEXER INITIALIZATION

    Serial.println("[MUX] CD4051 initialized");
    Serial.println("[MUX] Channel 0: MQ2");
    Serial.println("[MUX] Channel 1: FLAME");
    Serial.println("[MUX] Channel 2: SOIL");
    Serial.println("[MUX] Channel 3: BATTERY");

    // WIFI

    setupWiFi();

    // MQTT

    mqtt.setServer(MQTT_HOST, MQTT_PORT);
    mqtt.setCallback(mqttCallback);
    mqtt.setBufferSize(512);
    mqtt.setKeepAlive(30);

    connectMQTT();

    // FORCE INITIAL SENSOR READING AND TELEMETRY

    lastSensorRead = millis() - SENSOR_INTERVAL;

    lastFirePublish = millis() - FIRE_INTERVAL;

    lastEnvironmentPublish =
        millis() - ENVIRONMENT_INTERVAL;

    lastDevicePublish =
        millis() - DEVICE_INTERVAL;

    Serial.println();
    Serial.println("================================");
    Serial.println("   FREE FLAME FOREST READY!");
    Serial.println("================================");
}

// ==================================================
// MAIN LOOP
// ==================================================

void loop() {
    // WIFI

    handleWiFi();

    // MQTT

    if (WiFi.status() == WL_CONNECTED) {
        if (!mqtt.connected()) {
            if (
                millis() - lastReconnect >=
                RECONNECT_INTERVAL
            ) {
                lastReconnect = millis();

                connectMQTT();
            }
        } else {
            mqtt.loop();
        }
    }

    // PUMP MANUAL AUTO-OFF TIMER

    handlePumpTimer();

    // BUZZER CONTROLLER

    updateBuzzer();

    unsigned long now = millis();

    // SENSOR READING EVERY 2 SECONDS

    if (
        now - lastSensorRead >=
        SENSOR_INTERVAL
    ) {
        lastSensorRead = now;

        readSensors();

        detectEvents();

        updatePumpController();
    }

    // ENVIRONMENT TELEMETRY EVERY 5 MINUTES

    if (
        now - lastEnvironmentPublish >=
        ENVIRONMENT_INTERVAL
    ) {
        lastEnvironmentPublish = now;

        publishEnvironment();
    }

    // FIRE TELEMETRY EVERY 5 SECONDS

    if (
        now - lastFirePublish >=
        FIRE_INTERVAL
    ) {
        lastFirePublish = now;

        publishFireTelemetry();
    }

    // DEVICE TELEMETRY EVERY 5 MINUTES

    if (
        now - lastDevicePublish >=
        DEVICE_INTERVAL
    ) {
        lastDevicePublish = now;

        publishDeviceTelemetry();
    }
}
