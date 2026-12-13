#include "doctest/doctest.h"

#include <stdexcept>

#include "FakeAnalogInput.hpp"
#include "MoistureSensor.hpp"

namespace {
// Real calibration from the bench (midpoints of the measured ranges).
constexpr float kDry = 2.729f;
constexpr float kWet = 1.175f;

/** Voltage that this calibration maps to the given moisture %. */
float voltageFor(float pct) {
    return kDry - (pct / 100.0f) * (kDry - kWet);
}
}  // namespace

TEST_CASE("constructor validates calibration") {
    FakeAnalogInput input;

    CHECK_NOTHROW(MoistureSensor("s", input, kDry, kWet, PlantType::MiniRose));
    // Swapped dry/wet
    CHECK_THROWS_AS(MoistureSensor("s", input, kWet, kDry, PlantType::MiniRose),
                    std::runtime_error);
    // Zero range would divide by zero
    CHECK_THROWS_AS(MoistureSensor("s", input, kDry, kDry, PlantType::MiniRose),
                    std::runtime_error);
}

TEST_CASE("constructor stores name and plant profile") {
    FakeAnalogInput input;
    MoistureSensor sensor("pot1", input, kDry, kWet, PlantType::MiniRose);

    CHECK(sensor.name() == "pot1");
    CHECK(&sensor.plant() == &profileFor(PlantType::MiniRose));
}

TEST_CASE("voltage to moisture percent") {
    FakeAnalogInput input;
    const MoistureSensor sensor("s", input, kDry, kWet, PlantType::MiniRose);

    SUBCASE("calibration endpoints") {
        CHECK(sensor.toMoisturePercent(kDry) == doctest::Approx(0.0f));
        CHECK(sensor.toMoisturePercent(kWet) == doctest::Approx(100.0f));
    }
    SUBCASE("midpoint is 50%") {
        CHECK(sensor.toMoisturePercent((kDry + kWet) / 2.0f) ==
              doctest::Approx(50.0f));
    }
    SUBCASE("linear in between") {
        CHECK(sensor.toMoisturePercent(voltageFor(25.0f)) ==
              doctest::Approx(25.0f).epsilon(0.001));
        CHECK(sensor.toMoisturePercent(voltageFor(75.0f)) ==
              doctest::Approx(75.0f).epsilon(0.001));
    }
    SUBCASE("clamped outside the calibrated range") {
        CHECK(sensor.toMoisturePercent(3.3f) == 0.0f);  // drier than air
        CHECK(sensor.toMoisturePercent(0.0f) == 100.0f);  // wetter than water
    }
}

TEST_CASE("read() reports voltage, percent and flag") {
    FakeAnalogInput input(voltageFor(30.0f));
    MoistureSensor sensor("s", input, kDry, kWet, PlantType::MiniRose);

    const MoistureReading r = sensor.read();
    CHECK(r.voltage == doctest::Approx(voltageFor(30.0f)));
    CHECK(r.moisturePct == doctest::Approx(30.0f).epsilon(0.001));
    CHECK(r.needsWater);  // 30% is below the mini rose minimum of 40%
    CHECK(sensor.needsWater() == r.needsWater);
}

TEST_CASE("needs-water hysteresis (mini rose: on < 40%, off > 60%)") {
    FakeAnalogInput input;
    MoistureSensor sensor("s", input, kDry, kWet, PlantType::MiniRose);

    auto readAt = [&](float pct) {
        input.setVoltage(voltageFor(pct));
        return sensor.read().needsWater;
    };

    CHECK_FALSE(sensor.needsWater());  // starts off

    CHECK_FALSE(readAt(50.0f));  // in the band, stays off
    CHECK_FALSE(readAt(41.0f));  // still above the minimum
    CHECK(readAt(39.0f));        // dropped below minimum -> on
    CHECK(readAt(50.0f));        // in the band, stays on
    CHECK(readAt(59.0f));        // still below target, stays on
    CHECK_FALSE(readAt(61.0f));  // rose above target -> off
    CHECK_FALSE(readAt(50.0f));  // in the band, stays off
    CHECK(readAt(0.0f));         // bone dry -> on
    CHECK_FALSE(readAt(100.0f)); // soaked -> off
}

TEST_CASE("sensors keep independent hysteresis state") {
    FakeAnalogInput inputA(voltageFor(30.0f));
    FakeAnalogInput inputB(voltageFor(50.0f));
    MoistureSensor a("a", inputA, kDry, kWet, PlantType::MiniRose);
    MoistureSensor b("b", inputB, kDry, kWet, PlantType::MiniRose);

    CHECK(a.read().needsWater);
    CHECK_FALSE(b.read().needsWater);
}
