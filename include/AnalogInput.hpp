#pragma once

/**
 * Abstract source of an analog voltage.
 *
 * Sensors depend on this interface rather than on a concrete ADC, so the
 * hardware behind a sensor (on-chip ADC, analog mux, external I2C ADC, ...)
 * can change without touching sensor or application code.
 */
class AnalogInput {
public:
    virtual ~AnalogInput() = default;

    /** Take a reading and return it in volts. */
    virtual float readVoltage() = 0;

protected:
    AnalogInput() = default;
    AnalogInput(const AnalogInput&) = delete;
    AnalogInput& operator=(const AnalogInput&) = delete;
};
