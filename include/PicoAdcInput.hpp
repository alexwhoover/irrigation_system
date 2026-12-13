#pragma once

#include <cstdint>

#include "pico/types.h"

#include "AnalogInput.hpp"

/**
 * One channel of the RP2350's on-chip 12-bit ADC.
 *
 * Valid pins on the Pico 2 W are GP26 (ADC0), GP27 (ADC1) and GP28 (ADC2).
 * GP29 is not usable on the W variant (shared with the wireless chip).
 */
class PicoAdcInput final : public AnalogInput {
public:
    /** Panics if `gpio` is not an ADC-capable pin. */
    explicit PicoAdcInput(uint gpio);

    float readVoltage() override;

    /** Raw 12-bit ADC count (0..4095), averaged over kOversampleCount samples. */
    uint16_t readRaw();

    uint gpio() const { return gpio_; }

private:
    static constexpr uint kFirstAdcGpio = 26;
    static constexpr uint kLastAdcGpio = 28;
    static constexpr float kReferenceVoltage = 3.3f;
    static constexpr float kMaxCount = 4095.0f;
    static constexpr uint kOversampleCount = 32;

    static void ensureAdcInitialised();

    uint gpio_;
    uint channel_;
};
