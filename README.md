# Fire Free Forest

ESP8266 firmware for an IoT forest fire detection device. It reads flame,
smoke (MQ-2), soil moisture, temperature/humidity (DHT11) and battery voltage
through a CD4051 multiplexer, then publishes telemetry over MQTT and controls
a pump relay and buzzer.

## Project structure

```
fire-free-forest/
├── fire-free-forest.ino   # includes, globals, setup(), loop()
├── config.example.h       # configuration template (committed)
├── config.h               # local config with credentials (gitignored)
├── connectivity.ino       # WiFi + MQTT connection
├── sensors.ino            # MUX, sensor + battery reading
├── actuators.ino          # pump, buzzer, timers
├── events.ino             # event detection
├── telemetry.ino          # telemetry + event publishing
└── commands.ino           # MQTT command handler
```

## Setup

1. Copy the configuration template and fill in your credentials:

   ```sh
   cp fire-free-forest/config.example.h fire-free-forest/config.h
   ```

   Edit `fire-free-forest/config.h` and set `DEVICE_ID`, `WIFI_SSID`,
   `WIFI_PASSWORD`, `MQTT_HOST`, and (optionally) `MQTT_USERNAME` /
   `MQTT_PASSWORD`.

2. Open the `fire-free-forest/` folder in Arduino IDE. The `.ino` files appear
   as editor tabs. Make sure the sketch folder name matches the main `.ino`
   file (`fire-free-forest`).

3. Select the board **NodeMCU 1.0 (ESP-12E Module)** (or your ESP8266 variant)
   and the correct port.

4. Verify and upload.

> `config.h` is gitignored because it holds credentials. Only
> `config.example.h` is tracked. A fresh clone must copy it to `config.h`
> before building.

## Required libraries

Install through Arduino IDE Library Manager:

- **PubSubClient** (Nick O'Leary)
- **ArduinoJson**
- **DHT sensor library** (Adafruit) and **Adafruit Unified Sensor** (dependency)
- **ESP8266** board core (Boards Manager, by ESP8266 Community)

## MQTT topics

Base topic: `fire-free-forest/<DEVICE_ID>`

| Topic                          | Direction | Description                                   |
| ------------------------------ | --------- | --------------------------------------------- |
| `.../telemetry/environment`    | publish   | Temperature, humidity, soil moisture          |
| `.../telemetry/fire`           | publish   | Flame/smoke levels and actuator states        |
| `.../telemetry/device`         | publish   | Firmware version, WiFi RSSI, battery level    |
| `.../event`                    | publish   | Fire/smoke/temperature/sensor-error events    |
| `.../command`                  | subscribe | Incoming commands                             |
| `.../command/ack`              | publish   | Command acknowledgment                        |

## Commands

Payload format:

```json
{
  "device_id": "FFF-DEVICE-ID",
  "command_id": "unique-id",
  "action": "SET_PUMP",
  "payload": { "state": true, "duration": 30 }
}
```

| Action              | Payload                              | Description                                             |
| ------------------- | ------------------------------------ | ------------------------------------------------------- |
| `SET_PUMP`          | `state` (bool), `duration` (sec)     | Manual pump control; max duration 300s, rejected during fire/smoke |
| `GET_ALL_TELEMETRY` | none                                 | Read fresh sensors and publish all telemetry streams    |

## Publish intervals

| Stream      | Interval  |
| ----------- | --------- |
| Sensors     | 2 seconds |
| Fire        | 5 seconds |
| Environment | 5 minutes |
| Device      | 5 minutes |
