#include "MoistureSensor.hpp"

#include <algorithm>
#include <cassert>
#include <utility>

MoistureSensor::MoistureSensor(std::string name, AnalogInput& input,
                               float dryVoltage, float wetVoltage,
                               PlantType plant)
    : name_(std::move(name)),
      input_(input),
      dryVoltage_(dryVoltage),
      wetVoltage_(wetVoltage),
      plant_(profileFor(plant)) {
    assert(dryVoltage_ > wetVoltage_ && "dry/wet calibration swapped or equal");
}

MoistureReading MoistureSensor::read() {
    const float voltage = input_.readVoltage();
    const float pct = toMoisturePercent(voltage);
    updateNeedsWater(pct);
    return {voltage, pct, needsWater_};
}

float MoistureSensor::toMoisturePercent(float voltage) const {
    // Voltage falls as moisture rises, so dry -> 0% and wet -> 100%.
    const float pct =
        (dryVoltage_ - voltage) / (dryVoltage_ - wetVoltage_) * 100.0f;
    return std::clamp(pct, 0.0f, 100.0f);
}

void MoistureSensor::updateNeedsWater(float moisturePct) {
    // Hysteresis: switch on below the minimum, off above the target, and
    // hold the current state in between.
    if (moisturePct < plant_.minMoisturePct) {
        needsWater_ = true;
    } else if (moisturePct > plant_.targetMoisturePct) {
        needsWater_ = false;
    }
}
