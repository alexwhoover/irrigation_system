#pragma once

#include <cstdint>
#include <cstdio>
#include <vector>

#include "MoistureSensor.hpp"

/**
 * Formats sensor readings as CSV to a stream (stdout on the Pico, which is
 * routed to USB serial; a temp file in tests).
 *
 * Columns: timestamp_ms, then per sensor:
 *   <name>_V, <name>_pct, <name>_needs_water
 */
class CsvReporter {
public:
    explicit CsvReporter(std::FILE* out) : out_(out) {}

    void printHeader(const std::vector<MoistureSensor>& sensors) const;
    void printRow(uint32_t timestampMs,
                  const std::vector<MoistureReading>& readings) const;

private:
    std::FILE* out_;
};
