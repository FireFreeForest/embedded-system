
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Adafruit_Sensor.h>
#include <DHT.h>
#include <DHT_U.h>
#include <time.h>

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

#define FIRMWARE_VERSION "1.3.0"

#define RECONNECT_INTERVAL 3000UL
#define SMOKE_BUZZER_INTERVAL 300UL

// ==================================================
// 7. OBJECTS
// ==================================================

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

DHT_Unified dht(DHT_PIN, DHT_TYPE);

// ==================================================
// 8. MQTT TOPICS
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
// 9. SENSOR VARIABLES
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
// 10. ACTUATOR VARIABLES
// ==================================================

bool pumpState = false;
bool buzzerState = false;
bool buzzerOutputState = false;

bool automaticPumpActive = false;

unsigned long pumpStartTime = 0;
unsigned long pumpDuration = 0;

// ==================================================
// 11. TIMER VARIABLES
// ==================================================

unsigned long lastSensorRead = 0;
unsigned long lastEnvironmentPublish = 0;
unsigned long lastFirePublish = 0;
unsigned long lastDevicePublish = 0;
unsigned long lastReconnect = 0;
unsigned long lastWiFiAttempt = 0;

// ==================================================
// 12. EVENT STATES
// ==================================================

bool previousFlame = false;
bool previousSmoke = false;
bool previousHighTemp = false;
bool previousSensorError = false;

// ==================================================
// 13. BUZZER VARIABLES
// ==================================================

unsigned long lastBuzzerToggle = 0;
bool smokeBuzzerMode = false;

// ==================================================
// 14. TIMESTAMP
// ==================================================

String getTimestamp() {
    time_t now = time(nullptr);

    if (now < 100000) {
        return "";
    }

    struct tm timeinfo;
    localtime_r(&now, &timeinfo);

    char buffer[30];

    snprintf(
        buffer,
        sizeof(buffer),
        "%04d-%02d-%02dT%02d:%02d:%02d+07:00",
        timeinfo.tm_year + 1900,
        timeinfo.tm_mon + 1,
        timeinfo.tm_mday,
        timeinfo.tm_hour,
        timeinfo.tm_min,
        timeinfo.tm_sec
    );

    return String(buffer);
}

// ==================================================
// 15. MULTIPLEXER CONTROL
// ==================================================

void selectChannel(uint8_t channel) {
    digitalWrite(MUX_S0, channel & 0x01);
    digitalWrite(MUX_S1, (channel >> 1) & 0x01);
    digitalWrite(MUX_S2, (channel >> 2) & 0x01);
}

int readMux(uint8_t channel) {
    selectChannel(channel);

    delayMicroseconds(500);

    // Discard first reading
    analogRead(MUX_SIG);

    const int samples = 5;
    long total = 0;

    for (int i = 0; i < samples; i++) {
        total += analogRead(MUX_SIG);
        delayMicroseconds(200);
    }

    return total / samples;
}

// ==================================================
// 16. BATTERY MONITORING
// ==================================================

float readBatteryVoltage() {
    int raw = readMux(CHANNEL_BATTERY);

    float correctedADC = max(0, raw - ADC_OFFSET);

    float voltageA0 =
        (correctedADC / ADC_MAX) * ADC_REFERENCE;

    float voltage =
        voltageA0 *
        ((BATTERY_R1 + BATTERY_R2) / BATTERY_R2);

    return voltage;
}

int getBatteryPercentage(float voltage) {
    if (voltage <= batteryLevels[0][0]) {
        return 0;
    }

    if (voltage >= batteryLevels[batteryLevelCount - 1][0]) {
        return 100;
    }

    for (int i = 0; i < batteryLevelCount - 1; i++) {
        float lowerVoltage = batteryLevels[i][0];
        float upperVoltage = batteryLevels[i + 1][0];

        if (
            voltage >= lowerVoltage &&
            voltage <= upperVoltage
        ) {
            float lowerPercent = batteryLevels[i][1];
            float upperPercent = batteryLevels[i + 1][1];

            float percentage =
                lowerPercent +
                (voltage - lowerVoltage) *
                (upperPercent - lowerPercent) /
                (upperVoltage - lowerVoltage);

            return round(percentage);
        }
    }

    return 0;
}

void readBattery() {
    batteryVoltage = readBatteryVoltage();

    batteryPercentage =
        getBatteryPercentage(batteryVoltage);
}

// ==================================================
// 17. WIFI CONNECTION
// ==================================================

void setupWiFi() {
    Serial.println();
    Serial.println("================================");
    Serial.println("       WIFI CONNECTION");
    Serial.println("================================");

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    Serial.print("[WiFi] Connecting");

    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }

    Serial.println();
    Serial.println("[WiFi] CONNECTED");

    Serial.print("[WiFi] SSID: ");
    Serial.println(WiFi.SSID());

    Serial.print("[WiFi] IP Address: ");
    Serial.println(WiFi.localIP());

    Serial.print("[WiFi] Signal Strength: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");

    configTime(
        7 * 3600,
        0,
        "pool.ntp.org",
        "time.nist.gov"
    );

    Serial.println("[NTP] Time synchronization started");
}

void handleWiFi() {
    if (WiFi.status() == WL_CONNECTED) {
        return;
    }

    if (
        millis() - lastWiFiAttempt <
        RECONNECT_INTERVAL
    ) {
        return;
    }

    lastWiFiAttempt = millis();

    Serial.println("[WiFi] Connection lost!");
    Serial.println("[WiFi] Reconnecting...");

    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

// ==================================================
// 18. ACTUATORS
// ==================================================

void setPump(bool state) {
    pumpState = state;

    digitalWrite(
        RELAY_PIN,
        state ? RELAY_ON : RELAY_OFF
    );

    if (!state) {
        pumpDuration = 0;
    }

    Serial.print("[ACTUATOR] Pump: ");
    Serial.println(state ? "ON" : "OFF");
}

// ==================================================
// 19. AUTOMATIC PUMP CONTROLLER
// ==================================================

void updatePumpController() {
    // Activate pump if flame OR smoke is detected.

    bool shouldActivate =
        flameDetected || smokeDetected;

    if (shouldActivate) {
        automaticPumpActive = true;

        // Cancel manual timer during danger.
        pumpDuration = 0;

        if (!pumpState) {
            setPump(true);

            Serial.println(
                "[PUMP] Automatic activation: FIRE/SMOKE DETECTED"
            );
        }

        return;
    }

    // Deactivate pump when danger has cleared.

    if (automaticPumpActive) {
        automaticPumpActive = false;

        setPump(false);

        Serial.println(
            "[PUMP] Automatic deactivation: ALL CLEAR"
        );
    }
}

// ==================================================
// 20. BUZZER OUTPUT
// ==================================================

void setBuzzerOutput(bool state) {
    if (buzzerOutputState == state) {
        return;
    }

    buzzerOutputState = state;

    digitalWrite(
        BUZZER_PIN,
        state ? HIGH : LOW
    );
}

// ==================================================
// 21. BUZZER CONTROLLER
// ==================================================

void updateBuzzer() {
    unsigned long now = millis();

    // PRIORITY 1: FLAME DETECTED

    if (flameDetected) {
        buzzerState = true;
        smokeBuzzerMode = false;

        setBuzzerOutput(true);

        return;
    }

    // PRIORITY 2: SMOKE DETECTED

    if (smokeDetected) {
        buzzerState = true;

        if (!smokeBuzzerMode) {
            smokeBuzzerMode = true;

            lastBuzzerToggle = now;

            setBuzzerOutput(true);

            return;
        }

        if (
            now - lastBuzzerToggle >=
            SMOKE_BUZZER_INTERVAL
        ) {
            lastBuzzerToggle = now;

            setBuzzerOutput(!buzzerOutputState);
        }

        return;
    }

    // NORMAL: NO ALARM

    buzzerState = false;
    smokeBuzzerMode = false;

    setBuzzerOutput(false);
}

// ==================================================
// 22. SENSOR READING
// ==================================================

void readSensors() {
    sensors_event_t event;

    // DHT11 TEMPERATURE

    dht.temperature().getEvent(&event);

    if (isnan(event.temperature)) {
        temperature = NAN;

        Serial.println(
            "[DHT11] ERROR: Temperature reading failed!"
        );
    } else {
        temperature = event.temperature;
    }

    // DHT11 HUMIDITY

    dht.humidity().getEvent(&event);

    if (isnan(event.relative_humidity)) {
        humidity = NAN;

        Serial.println(
            "[DHT11] ERROR: Humidity reading failed!"
        );
    } else {
        humidity = event.relative_humidity;
    }

    // MQ-2 THROUGH CD4051 CHANNEL 0

    mq2Value = readMux(CHANNEL_MQ2);

    // FLAME THROUGH CD4051 CHANNEL 1

    flameValue = readMux(CHANNEL_FLAME);

    // SOIL MOISTURE THROUGH CD4051 CHANNEL 2

    soilValue = readMux(CHANNEL_SOIL);

    // BATTERY THROUGH CD4051 CHANNEL 3

    readBattery();

    // FLAME DETECTION

#if FLAME_ACTIVE_BELOW
    flameDetected = flameValue <= FLAME_THRESHOLD;
#else
    flameDetected = flameValue >= FLAME_THRESHOLD;
#endif

    // SMOKE DETECTION

    smokeDetected = mq2Value >= MQ2_THRESHOLD;

    // SERIAL OUTPUT

    Serial.println();
    Serial.println("========== SENSOR DATA ==========");

    Serial.print("[DHT11] Temperature: ");

    if (isnan(temperature)) {
        Serial.println("NULL");
    } else {
        Serial.print(temperature);
        Serial.println(" °C");
    }

    Serial.print("[DHT11] Humidity: ");

    if (isnan(humidity)) {
        Serial.println("NULL");
    } else {
        Serial.print(humidity);
        Serial.println(" %");
    }

    Serial.print("[FLAME] ADC: ");
    Serial.println(flameValue);

    Serial.print("[FLAME] Detected: ");
    Serial.println(flameDetected ? "YES" : "NO");

    Serial.print("[MQ2] ADC: ");
    Serial.println(mq2Value);

    Serial.print("[MQ2] Smoke: ");
    Serial.println(
        smokeDetected ? "DETECTED" : "NORMAL"
    );

    Serial.print("[SOIL] ADC: ");
    Serial.println(soilValue);

    Serial.print("[BATTERY] Voltage: ");
    Serial.print(batteryVoltage, 3);
    Serial.println(" V");

    Serial.print("[BATTERY] Percentage: ");
    Serial.print(batteryPercentage);
    Serial.println(" %");

    Serial.println("=================================");
}

// ==================================================
// 23. EVENT PUBLISHER
// ==================================================

void publishEvent(
    const char* eventType,
    const char* severity,
    const char* source,
    const char* message
) {
    if (!mqtt.connected()) {
        Serial.println(
            "[MQTT] Cannot publish event: disconnected"
        );

        return;
    }

    StaticJsonDocument<384> doc;

    doc["device_id"] = DEVICE_ID;
    doc["event_type"] = eventType;
    doc["severity"] = severity;
    doc["source"] = source;
    doc["message"] = message;

    String timestamp = getTimestamp();

    if (timestamp.length() > 0) {
        doc["timestamp"] = timestamp;
    }

    char buffer[384];

    serializeJson(doc, buffer);

    bool success = mqtt.publish(
        eventTopic.c_str(),
        buffer
    );

    Serial.print("[MQTT] EVENT ");
    Serial.println(success ? "PUBLISHED" : "FAILED");

    Serial.print("[MQTT] Topic: ");
    Serial.println(eventTopic);

    Serial.println(buffer);
}

// ==================================================
// 24. EVENT DETECTION
// ==================================================

void detectEvents() {
    bool highTemperature =
        !isnan(temperature) &&
        temperature >= TEMPERATURE_THRESHOLD;

    bool sensorError =
        isnan(temperature) ||
        isnan(humidity);

    // FIRE DETECTED

    if (flameDetected && !previousFlame) {
        publishEvent(
            "FIRE_DETECTED",
            "critical",
            "flame_sensor",
            "Potential fire detected!"
        );
    }

    // SMOKE DETECTED

    if (smokeDetected && !previousSmoke) {
        publishEvent(
            "SMOKE_DETECTED",
            "warning",
            "mq2_sensor",
            "Smoke concentration exceeded threshold!"
        );
    }

    // HIGH TEMPERATURE

    if (highTemperature && !previousHighTemp) {
        publishEvent(
            "TEMPERATURE_HIGH",
            "warning",
            "dht11",
            "Temperature exceeded normal threshold!"
        );
    }

    // SENSOR ERROR

    if (sensorError && !previousSensorError) {
        publishEvent(
            "SENSOR_ERROR",
            "error",
            "dht11",
            "DHT11 sensor reading failed!"
        );
    }

    // UPDATE EVENT STATES

    previousFlame = flameDetected;
    previousSmoke = smokeDetected;
    previousHighTemp = highTemperature;
    previousSensorError = sensorError;
}

// ==================================================
// 25. ENVIRONMENT TELEMETRY
// ==================================================

bool publishEnvironment() {
    if (!mqtt.connected()) {
        return false;
    }

    StaticJsonDocument<384> doc;

    doc["device_id"] = DEVICE_ID;

    JsonObject sensors =
        doc.createNestedObject("sensors");

    if (!isnan(temperature)) {
        sensors["temperature"] = temperature;
    }

    if (!isnan(humidity)) {
        sensors["humidity"] = humidity;
    }

    sensors["soil_moisture"] = soilValue;

    String timestamp = getTimestamp();

    if (timestamp.length() > 0) {
        doc["timestamp"] = timestamp;
    }

    char buffer[384];

    serializeJson(doc, buffer);

    bool success = mqtt.publish(
        environmentTopic.c_str(),
        buffer
    );

    Serial.print("[MQTT] ENVIRONMENT ");
    Serial.println(success ? "PUBLISHED" : "FAILED");

    Serial.print("[MQTT] Topic: ");
    Serial.println(environmentTopic);

    Serial.println(buffer);

    return success;
}

// ==================================================
// 26. FIRE TELEMETRY
// ==================================================

bool publishFireTelemetry() {
    if (!mqtt.connected()) {
        return false;
    }

    StaticJsonDocument<512> doc;

    doc["device_id"] = DEVICE_ID;

    JsonObject sensors =
        doc.createNestedObject("sensors");

    sensors["flame_detected"] = flameDetected;
    sensors["flame_level"] = flameValue;
    sensors["smoke_level"] = mq2Value;

    JsonObject actuators =
        doc.createNestedObject("actuators");

    actuators["pump"] = pumpState;
    actuators["buzzer"] = buzzerState;

    String timestamp = getTimestamp();

    if (timestamp.length() > 0) {
        doc["timestamp"] = timestamp;
    }

    char buffer[512];

    serializeJson(doc, buffer);

    bool success = mqtt.publish(
        fireTopic.c_str(),
        buffer
    );

    Serial.print("[MQTT] FIRE TELEMETRY ");
    Serial.println(success ? "PUBLISHED" : "FAILED");

    Serial.print("[MQTT] Topic: ");
    Serial.println(fireTopic);

    Serial.println(buffer);

    return success;
}

// ==================================================
// 27. DEVICE TELEMETRY
// ==================================================

bool publishDeviceTelemetry() {
    if (!mqtt.connected()) {
        return false;
    }

    StaticJsonDocument<384> doc;

    doc["device_id"] = DEVICE_ID;
    doc["firmware_version"] = FIRMWARE_VERSION;

    JsonObject wifi = doc.createNestedObject("wifi");
    wifi["rssi"] = WiFi.RSSI();

    // BATTERY TELEMETRY

    JsonObject battery = doc.createNestedObject("battery");

    battery["voltage"] = batteryVoltage;
    battery["percentage"] = batteryPercentage;

    String timestamp = getTimestamp();

    if (timestamp.length() > 0) {
        doc["timestamp"] = timestamp;
    }

    char buffer[384];

    serializeJson(doc, buffer);

    bool success = mqtt.publish(
        deviceTopic.c_str(),
        buffer
    );

    Serial.print("[MQTT] DEVICE TELEMETRY ");
    Serial.println(success ? "PUBLISHED" : "FAILED");

    Serial.print("[MQTT] Topic: ");
    Serial.println(deviceTopic);

    Serial.println(buffer);

    return success;
}

// ==================================================
// 28. COMMAND ACKNOWLEDGMENT
// ==================================================

void publishAck(
    const String& commandId,
    const char* status,
    const char* message
) {
    if (!mqtt.connected()) {
        return;
    }

    StaticJsonDocument<384> doc;

    doc["device_id"] = DEVICE_ID;
    doc["command_id"] = commandId;
    doc["status"] = status;
    doc["message"] = message;

    String timestamp = getTimestamp();

    if (timestamp.length() > 0) {
        doc["timestamp"] = timestamp;
    }

    char buffer[384];

    serializeJson(doc, buffer);

    bool success = mqtt.publish(
        ackTopic.c_str(),
        buffer
    );

    Serial.print("[MQTT] ACK ");
    Serial.println(success ? "PUBLISHED" : "FAILED");

    Serial.println(buffer);
}

// ==================================================
// 29. GET ALL TELEMETRY
// ==================================================

bool publishAllTelemetry() {
    if (!mqtt.connected()) {
        Serial.println(
            "[MQTT] Cannot refresh telemetry: disconnected"
        );

        return false;
    }

    Serial.println();
    Serial.println(
        "[MQTT] GET_ALL_TELEMETRY: refreshing all data..."
    );

    // Read fresh sensor values before publishing.
    readSensors();

    // Update event and actuator states.
    detectEvents();
    updatePumpController();
    updateBuzzer();

    // Publish all three telemetry streams.
    bool environmentOk = publishEnvironment();
    bool fireOk = publishFireTelemetry();
    bool deviceOk = publishDeviceTelemetry();

    bool allPublished =
        environmentOk &&
        fireOk &&
        deviceOk;

    Serial.print("[MQTT] GET_ALL_TELEMETRY result: ");
    Serial.println(
        allPublished ? "SUCCESS" : "PARTIAL/FAILED"
    );

    return allPublished;
}

// ==================================================
// 30. MQTT COMMAND HANDLER
// ==================================================

void mqttCallback(
    char* topic,
    byte* payload,
    unsigned int length
) {
    Serial.println();
    Serial.println("[MQTT] COMMAND RECEIVED");

    Serial.print("[MQTT] Topic: ");
    Serial.println(topic);

    StaticJsonDocument<512> doc;

    DeserializationError error =
        deserializeJson(doc, payload, length);

    if (error) {
        Serial.print("[MQTT] JSON ERROR: ");
        Serial.println(error.c_str());

        return;
    }

    String deviceId = doc["device_id"] | "";
    String commandId = doc["command_id"] | "";
    String action = doc["action"] | "";

    if (deviceId != DEVICE_ID) {
        Serial.println(
            "[MQTT] Command for another device"
        );

        return;
    }

    if (commandId.length() == 0) {
        Serial.println("[MQTT] Missing command_id");
        return;
    }

    // ==============================================
    // GET ALL TELEMETRY
    // ==============================================

    if (action == "GET_ALL_TELEMETRY") {
        bool success = publishAllTelemetry();

        publishAck(
            commandId,
            success ? "success" : "failed",
            success
                ? "All telemetry published"
                : "One or more telemetry messages failed"
        );

        return;
    }

    // ==============================================
    // SET PUMP
    // ==============================================

    if (action == "SET_PUMP") {
        JsonObject data = doc["payload"];

        if (
            data.isNull() ||
            !data["state"].is<bool>()
        ) {
            publishAck(
                commandId,
                "failed",
                "Invalid pump payload"
            );

            return;
        }

        bool state = data["state"];

        unsigned long duration =
            data["duration"] | 0UL;

        // MAXIMUM DURATION: 300 SECONDS

        if (duration > 300) {
            publishAck(
                commandId,
                "failed",
                "Maximum duration is 300 seconds"
            );

            return;
        }

        // REJECT OFF COMMAND DURING DANGER

        if (
            !state &&
            (flameDetected || smokeDetected)
        ) {
            setPump(true);

            publishAck(
                commandId,
                "failed",
                "Cannot deactivate pump while fire or smoke is detected"
            );

            return;
        }

        // MANUAL PUMP CONTROL

        setPump(state);

        if (state && duration > 0) {
            pumpStartTime = millis();
            pumpDuration = duration * 1000UL;
        }

        publishAck(
            commandId,
            "success",
            state ? "Pump activated" : "Pump deactivated"
        );

        return;
    }

    // ==============================================
    // UNKNOWN COMMAND
    // ==============================================

    publishAck(
        commandId,
        "failed",
        "Unknown command"
    );
}

// ==================================================
// 31. MQTT CONNECTION
// ==================================================

void connectMQTT() {
    if (mqtt.connected()) {
        return;
    }

    String clientId =
        String(DEVICE_ID) + "-" +
        String(ESP.getChipId(), HEX);

    Serial.println();
    Serial.println("================================");
    Serial.println("       MQTT CONNECTION");
    Serial.println("================================");

    Serial.print("[MQTT] Broker: ");
    Serial.print(MQTT_HOST);
    Serial.print(":");
    Serial.println(MQTT_PORT);

    Serial.print("[MQTT] Client ID: ");
    Serial.println(clientId);

    Serial.println("[MQTT] Connecting...");

    bool connected;

    if (strlen(MQTT_USERNAME) > 0) {
        connected = mqtt.connect(
            clientId.c_str(),
            MQTT_USERNAME,
            MQTT_PASSWORD
        );
    } else {
        connected = mqtt.connect(
            clientId.c_str()
        );
    }

    if (connected) {
        Serial.println(
            "[MQTT] CONNECTED SUCCESSFULLY!"
        );

        bool subscribed = mqtt.subscribe(
            commandTopic.c_str(),
            1
        );

        Serial.print("[MQTT] Subscribe command: ");
        Serial.println(
            subscribed ? "SUCCESS" : "FAILED"
        );

        Serial.print("[MQTT] Listening on: ");
        Serial.println(commandTopic);

        Serial.println("[MQTT] Ready!");
    } else {
        Serial.print("[MQTT] CONNECTION FAILED. State: ");
        Serial.println(mqtt.state());
    }

    Serial.println("================================");
}

// ==================================================
// 32. PUMP AUTO-OFF
// ==================================================

void handlePumpTimer() {
    if (
        pumpState &&
        pumpDuration > 0 &&
        millis() - pumpStartTime >= pumpDuration
    ) {
        setPump(false);

        Serial.println(
            "[PUMP] Duration completed"
        );
    }
}

// ==================================================
// 33. SETUP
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
// 34. MAIN LOOP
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
