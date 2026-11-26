// ==================================================
// MQTT COMMAND HANDLER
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
