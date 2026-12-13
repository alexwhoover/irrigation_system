#include "PicoAdcInput.hpp"

#include "hardware/adc.h"
#include "pico/stdlib.h"

#include "RoundedAverage.hpp"

PicoAdcInput::PicoAdcInput(uint gpio)
    : gpio_(gpio), channel_(gpio - kFirstAdcGpio) {
    if (gpio < kFirstAdcGpio || gpio > kLastAdcGpio) {
        panic("PicoAdcInput: GP%u is not an ADC pin (use GP26-GP28)", gpio);
    }
    ensureAdcInitialised();
    adc_gpio_init(gpio_);  // high-impedance, no pulls, digital input disabled
}

void PicoAdcInput::ensureAdcInitialised() {
    // The ADC peripheral is shared by all channels; initialise it only once.
    static bool initialised = false;
    if (!initialised) {
        adc_init();
        initialised = true;
    }
}

uint16_t PicoAdcInput::readRaw() {
    adc_select_input(channel_);
    // Discard the first conversion after switching channels: the sample
    // capacitor may still hold charge from the previous channel, which
    // matters with higher-impedance sources like these sensors.
    (void)adc_read();

    // Oversample: average a burst of conversions to suppress ADC noise.
    // Each conversion takes ~2 us, so this adds well under 1 ms per reading.
    uint32_t sum = 0;
    for (uint i = 0; i < kOversampleCount; ++i) {
        sum += adc_read();
    }
    return roundedAverage(sum, kOversampleCount);
}

float PicoAdcInput::readVoltage() {
    return static_cast<float>(readRaw()) * kReferenceVoltage / kMaxCount;
}
