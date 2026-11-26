// ==================================================
// ACTUATORS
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
// AUTOMATIC PUMP CONTROLLER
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
// BUZZER OUTPUT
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
// BUZZER CONTROLLER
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
// PUMP AUTO-OFF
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
