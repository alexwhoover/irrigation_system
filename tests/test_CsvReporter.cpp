#include "doctest/doctest.h"

#include <cstdio>
#include <string>
#include <vector>

#include "CsvReporter.hpp"
#include "FakeAnalogInput.hpp"

namespace {
/** Run `write` against a temp file and return everything it printed. */
template <typename Fn>
std::string capture(Fn write) {
    std::FILE* f = std::tmpfile();
    REQUIRE(f != nullptr);
    write(f);
    std::rewind(f);
    std::string out;
    char buf[256];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
        out.append(buf, n);
    }
    std::fclose(f);
    return out;
}
}  // namespace

TEST_CASE("header lists three columns per sensor") {
    FakeAnalogInput in0, in1;
    std::vector<MoistureSensor> sensors;
    sensors.emplace_back("sensor0", in0, 2.7f, 1.2f, PlantType::MiniRose);
    sensors.emplace_back("sensor1", in1, 2.7f, 1.2f, PlantType::MiniRose);

    const std::string out = capture([&](std::FILE* f) {
        CsvReporter(f).printHeader(sensors);
    });

    CHECK(out ==
          "timestamp_ms,"
          "sensor0_V,sensor0_pct,sensor0_needs_water,"
          "sensor1_V,sensor1_pct,sensor1_needs_water\n");
}

TEST_CASE("row formats voltage (3 dp), percent (1 dp) and flag (0/1)") {
    const std::vector<MoistureReading> readings = {
        {2.5f, 14.7f, true},
        {1.2f, 98.4f, false},
    };

    const std::string out = capture([&](std::FILE* f) {
        CsvReporter(f).printRow(123456u, readings);
    });

    CHECK(out == "123456,2.500,14.7,1,1.200,98.4,0\n");
}

TEST_CASE("row with no sensors is just the timestamp") {
    const std::string out = capture([&](std::FILE* f) {
        CsvReporter(f).printRow(0u, {});
    });
    CHECK(out == "0\n");
}
