#pragma once

#include <string>

#include "AnalogInput.hpp"
#include "PlantProfiles.hpp"

/** One processed sample from a MoistureSensor. */
struct MoistureReading {
    float voltage;      // raw sensor voltage (V)
    float moisturePct;  // 0..100, clamped
    bool needsWater;    // hysteresis state after this reading
};

/**
 * A capacitive soil moisture sensor (v2.0) monitoring one plant.
 *
 * Output voltage falls as soil moisture rises. Each sensor is calibrated with
 * its own dry (in air) and wet (in water) voltages, which map to 0% and 100%.
 *
 * The sensor does not own its AnalogInput; the input must outlive the sensor.
 */
class MoistureSensor {
public:
    /** Calls fail() if dryVoltage <= wetVoltage (likely swapped arguments). */
    MoistureSensor(std::string name, AnalogInput& input, float dryVoltage,
                   float wetVoltage, PlantType plant);

    /** Sample the sensor, convert to %, and update the needs-water state. */
    MoistureReading read();

    /** Map a voltage onto 0..100% using this sensor's calibration. */
    float toMoisturePercent(float voltage) const;

    const std::string& name() const { return name_; }
    const PlantProfile& plant() const { return plant_; }
    bool needsWater() const { return needsWater_; }

private:
    void updateNeedsWater(float moisturePct);

    std::string name_;
    AnalogInput& input_;
    float dryVoltage_;
    float wetVoltage_;
    const PlantProfile& plant_;
    bool needsWater_ = false;
};
