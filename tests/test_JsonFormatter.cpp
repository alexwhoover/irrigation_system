#include "doctest/doctest.h"

#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "FakeAnalogInput.hpp"
#include "JsonFormatter.hpp"

namespace {
constexpr float kDry = 2.7f;
constexpr float kWet = 1.2f;
}  // namespace

TEST_CASE("json payload for two sensors") {
    FakeAnalogInput in0, in1;
    std::vector<MoistureSensor> sensors;
    sensors.emplace_back("sensor0", in0, kDry, kWet, PlantType::MiniRose);
    sensors.emplace_back("sensor1", in1, kDry, kWet, PlantType::MiniRose);
    const std::vector<MoistureReading> readings = {
        {2.42f, 28.0f, true},
        {1.2f, 98.4f, false},
    };

    CHECK(formatReadingsJson(123456u, sensors, readings) ==
          "{\"uptime_ms\":123456,\"sensors\":["
          "{\"sensor\":\"sensor0\",\"plant\":\"mini_rose\",\"v\":2.420,"
          "\"pct\":28.0,\"min_pct\":40.0,\"target_pct\":60.0,\"needs_water\":true},"
          "{\"sensor\":\"sensor1\",\"plant\":\"mini_rose\",\"v\":1.200,"
          "\"pct\":98.4,\"min_pct\":40.0,\"target_pct\":60.0,\"needs_water\":false}"
          "]}");
}

TEST_CASE("thresholds come from the sensor's plant profile") {
    FakeAnalogInput in;
    std::vector<MoistureSensor> sensors;
    sensors.emplace_back("s", in, kDry, kWet, PlantType::MiniRose);
    const PlantProfile& p = profileFor(PlantType::MiniRose);

    char expected[64];
    std::snprintf(expected, sizeof(expected), "\"min_pct\":%.1f,\"target_pct\":%.1f",
                  static_cast<double>(p.minMoisturePct),
                  static_cast<double>(p.targetMoisturePct));

    const std::string json = formatReadingsJson(0u, sensors, {{2.0f, 50.0f, false}});
    CHECK(json.find(expected) != std::string::npos);
}

TEST_CASE("max uptime is printed without overflow") {
    const std::string json = formatReadingsJson(4294967295u, {}, {});
    CHECK(json == "{\"uptime_ms\":4294967295,\"sensors\":[]}");
}

TEST_CASE("sensor names are escaped") {
    FakeAnalogInput in;
    std::vector<MoistureSensor> sensors;
    sensors.emplace_back("a\"b\\c\nd", in, kDry, kWet, PlantType::MiniRose);

    const std::string json = formatReadingsJson(0u, sensors, {{2.0f, 50.0f, false}});
    CHECK(json.find("\"sensor\":\"a\\\"b\\\\c\\u000ad\"") != std::string::npos);
}

TEST_CASE("mismatched sensor and reading counts fail") {
    FakeAnalogInput in;
    std::vector<MoistureSensor> sensors;
    sensors.emplace_back("s", in, kDry, kWet, PlantType::MiniRose);

    CHECK_THROWS_AS(formatReadingsJson(0u, sensors, {}), std::runtime_error);
}
