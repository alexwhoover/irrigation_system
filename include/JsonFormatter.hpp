#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "MoistureSensor.hpp"

/**
 * Build the JSON payload published over MQTT for one sampling cycle.
 *
 * This is the contract with the dashboard on the Raspberry Pi; change both
 * sides together. Shape (single line, no whitespace):
 *
 *   {"uptime_ms":123456,"sensors":[
 *     {"sensor":"sensor0","plant":"mini_rose","v":2.420,"pct":28.0,
 *      "min_pct":40.0,"target_pct":60.0,"needs_water":true}, ...]}
 *
 * - uptime_ms: ms since the Pico booted (the Pi timestamps on receipt; a
 *   drop in uptime means the Pico rebooted).
 * - v (3 dp) / pct (1 dp): same precision as the CSV output.
 * - min_pct / target_pct: the plant profile thresholds driving needs_water.
 *
 * `readings[i]` must belong to `sensors[i]`; the sizes must match (checked by assert).
 */
std::string formatReadingsJson(uint32_t uptimeMs,
                               const std::vector<MoistureSensor>& sensors,
                               const std::vector<MoistureReading>& readings);
