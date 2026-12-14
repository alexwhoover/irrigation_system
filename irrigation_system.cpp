#include <cstdio>
#include <vector>

#include "hardware/watchdog.h"
#include "pico/stdlib.h"

#include "CsvReporter.hpp"
#include "JsonFormatter.hpp"
#include "MoistureSensor.hpp"
#include "MqttPublisher.hpp"
#include "NetworkConfig.h"  // generated from secrets.cmake
#include "PicoAdcInput.hpp"
#include "PlantProfiles.hpp"
#include "WifiLink.hpp"

namespace {
constexpr uint32_t kSampleIntervalMs = 5000;

// Reboot if the main loop stops running (e.g. a hang in the network stack).
// Must comfortably exceed one loop iteration (kSampleIntervalMs + work).
constexpr uint32_t kWatchdogTimeoutMs = 10000;

// Calibration voltages: dry = sensor held in air, wet = sensor in water.
// Measured ranges were dry 2.725-2.733 V and wet 1.165-1.185 V; these are
// the midpoints. Give each sensor its own values if they diverge.
constexpr float kDryVoltage = 2.729f;
constexpr float kWetVoltage = 1.100f;
static_assert(kDryVoltage > kWetVoltage, "dry voltage must be above wet voltage");
}  // namespace

int main() {
    stdio_init_all();

    if (watchdog_caused_reboot()) {
        std::printf("# watchdog reboot\n");
    }

    // Network: joins WiFi and connects to the broker in the background.
    WifiLink wifi(WIFI_SSID, WIFI_PASSWORD);
    MqttPublisher mqtt({MQTT_BROKER, MQTT_BROKER_PORT, MQTT_DEVICE_ID, MQTT_USER, MQTT_PASSWORD});
    const std::string readingsTopic = mqtt.topic("readings");

    // Hardware inputs (sensor AOUT -> GPxx, sensor VCC -> 3V3, GND -> GND).
    PicoAdcInput adc0(26);
    PicoAdcInput adc1(27);
    PicoAdcInput adc2(28);

    // Each sensor monitors one plant: name, input, dry V, wet V, plant type.
    std::vector<MoistureSensor> sensors;
    sensors.reserve(3);
    sensors.emplace_back("sensor0", adc0, kDryVoltage, kWetVoltage, PlantType::Dracaena);  // Madagascar dragon tree
    sensors.emplace_back("sensor1", adc1, kDryVoltage, kWetVoltage, PlantType::Dracaena);  // Dracaena
    // sensors.emplace_back("sensor2", adc2, kDryVoltage, kWetVoltage, PlantType::MiniRose);

    const CsvReporter reporter(stdout);
    std::vector<MoistureReading> readings(sensors.size());
    bool wasConnected = false;

    watchdog_enable(kWatchdogTimeoutMs, true /* pause while debugging */);

    while (true) {
        // (Re)print the CSV header whenever a serial monitor connects, so
        // every capture starts with column names. Status lines starting with
        // "# " (wifi/mqtt) are interleaved as CSV comments.
        const bool usbConnected = stdio_usb_connected();
        if (usbConnected && !wasConnected) {
            reporter.printHeader(sensors);
        }
        wasConnected = usbConnected;

        for (size_t i = 0; i < sensors.size(); ++i) {
            readings[i] = sensors[i].read();
        }
        const uint32_t nowMs = to_ms_since_boot(get_absolute_time());
        reporter.printRow(nowMs, readings);

        const bool networkUp = wifi.poll(nowMs);
        mqtt.poll(nowMs, networkUp);
        if (mqtt.connected() &&
            !mqtt.publish(readingsTopic, formatReadingsJson(nowMs, sensors, readings))) {
            std::printf("# mqtt: publish failed\n");
        }

        watchdog_update();
        sleep_ms(kSampleIntervalMs);
    }
}
