#include "JsonFormatter.hpp"

#include <cstdio>

#include "Fail.hpp"

namespace {

/** Append `value` as a quoted JSON string, escaping as required by RFC 8259. */
void appendString(std::string& out, const char* value) {
    out += '"';
    for (const char* p = value; *p != '\0'; ++p) {
        const unsigned char c = static_cast<unsigned char>(*p);
        if (c == '"' || c == '\\') {
            out += '\\';
            out += static_cast<char>(c);
        } else if (c < 0x20) {
            char escaped[8];
            std::snprintf(escaped, sizeof(escaped), "\\u%04x", c);
            out += escaped;
        } else {
            out += static_cast<char>(c);
        }
    }
    out += '"';
}

/** Append a fixed-point number with `decimals` places. */
void appendNumber(std::string& out, float value, int decimals) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.*f", decimals, static_cast<double>(value));
    out += buf;
}

}  // namespace

std::string formatReadingsJson(uint32_t uptimeMs,
                               const std::vector<MoistureSensor>& sensors,
                               const std::vector<MoistureReading>& readings) {
    if (sensors.size() != readings.size()) {
        fail("formatReadingsJson: %u sensors but %u readings",
             static_cast<unsigned>(sensors.size()),
             static_cast<unsigned>(readings.size()));
    }

    std::string out;
    out.reserve(64 + sensors.size() * 128);

    char uptime[16];
    std::snprintf(uptime, sizeof(uptime), "%lu", static_cast<unsigned long>(uptimeMs));
    out += "{\"uptime_ms\":";
    out += uptime;
    out += ",\"sensors\":[";

    for (size_t i = 0; i < sensors.size(); ++i) {
        const MoistureSensor& sensor = sensors[i];
        const MoistureReading& r = readings[i];
        if (i > 0) out += ',';

        out += "{\"sensor\":";
        appendString(out, sensor.name().c_str());
        out += ",\"plant\":";
        appendString(out, sensor.plant().name);
        out += ",\"v\":";
        appendNumber(out, r.voltage, 3);
        out += ",\"pct\":";
        appendNumber(out, r.moisturePct, 1);
        out += ",\"min_pct\":";
        appendNumber(out, sensor.plant().minMoisturePct, 1);
        out += ",\"target_pct\":";
        appendNumber(out, sensor.plant().targetMoisturePct, 1);
        out += ",\"needs_water\":";
        out += r.needsWater ? "true" : "false";
        out += '}';
    }

    out += "]}";
    return out;
}
