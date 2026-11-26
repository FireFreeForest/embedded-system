// ==================================================
// WIFI CONNECTION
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
// MQTT CONNECTION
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
