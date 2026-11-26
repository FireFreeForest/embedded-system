// ==================================================
// MULTIPLEXER CONTROL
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
// BATTERY MONITORING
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
// SENSOR READING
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
