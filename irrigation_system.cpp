#include <vector>

#include "pico/stdlib.h"

#include "CsvReporter.hpp"
#include "MoistureSensor.hpp"
#include "PicoAdcInput.hpp"
#include "PlantProfiles.hpp"

namespace {
constexpr uint32_t kSampleIntervalMs = 5000;

// Calibration voltages: dry = sensor held in air, wet = sensor in water.
// Measured ranges were dry 2.725-2.733 V and wet 1.165-1.185 V; these are
// the midpoints. Give each sensor its own values if they diverge.
constexpr float kDryVoltage = 2.729f;
constexpr float kWetVoltage = 1.175f;
}  // namespace

int main() {
    stdio_init_all();

    // Hardware inputs (sensor AOUT -> GPxx, sensor VCC -> 3V3, GND -> GND).
    PicoAdcInput adc0(26);
    PicoAdcInput adc1(27);
    PicoAdcInput adc2(28);

    // Each sensor monitors one plant: name, input, dry V, wet V, plant type.
    std::vector<MoistureSensor> sensors;
    sensors.reserve(3);
    sensors.emplace_back("sensor0", adc0, kDryVoltage, kWetVoltage, PlantType::MiniRose);
    sensors.emplace_back("sensor1", adc1, kDryVoltage, kWetVoltage, PlantType::MiniRose);
    // sensors.emplace_back("sensor2", adc2, kDryVoltage, kWetVoltage, PlantType::MiniRose);

    const CsvReporter reporter(stdout);
    std::vector<MoistureReading> readings(sensors.size());
    bool wasConnected = false;

    while (true) {
        // (Re)print the CSV header whenever a serial monitor connects, so
        // every capture starts with column names.
        const bool connected = stdio_usb_connected();
        if (connected && !wasConnected) {
            reporter.printHeader(sensors);
        }
        wasConnected = connected;

        for (size_t i = 0; i < sensors.size(); ++i) {
            readings[i] = sensors[i].read();
        }
        reporter.printRow(to_ms_since_boot(get_absolute_time()), readings);

        sleep_ms(kSampleIntervalMs);
    }
}
