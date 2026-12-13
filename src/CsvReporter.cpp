#include "CsvReporter.hpp"

void CsvReporter::printHeader(const std::vector<MoistureSensor>& sensors) const {
    std::fprintf(out_, "timestamp_ms");
    for (const auto& sensor : sensors) {
        const char* n = sensor.name().c_str();
        std::fprintf(out_, ",%s_V,%s_pct,%s_needs_water", n, n, n);
    }
    std::fprintf(out_, "\n");
}

void CsvReporter::printRow(uint32_t timestampMs,
                           const std::vector<MoistureReading>& readings) const {
    std::fprintf(out_, "%lu", static_cast<unsigned long>(timestampMs));
    for (const auto& r : readings) {
        std::fprintf(out_, ",%.3f,%.1f,%d", static_cast<double>(r.voltage),
                     static_cast<double>(r.moisturePct), r.needsWater ? 1 : 0);
    }
    std::fprintf(out_, "\n");
}
