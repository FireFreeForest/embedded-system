// ==================================================
// TIMESTAMP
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
// EVENT PUBLISHER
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
// ENVIRONMENT TELEMETRY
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
// FIRE TELEMETRY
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
// DEVICE TELEMETRY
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
// COMMAND ACKNOWLEDGMENT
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
// GET ALL TELEMETRY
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
