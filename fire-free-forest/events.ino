// ==================================================
// EVENT DETECTION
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
