#pragma once

#include "AnalogInput.hpp"

/** Test double: returns whatever voltage the test sets. */
class FakeAnalogInput final : public AnalogInput {
public:
    explicit FakeAnalogInput(float voltage = 0.0f) : voltage_(voltage) {}

    void setVoltage(float voltage) { voltage_ = voltage; }
    float readVoltage() override { return voltage_; }

private:
    float voltage_;
};
