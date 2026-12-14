#pragma once

#include <cstddef>

/**
 * Plant types the system knows how to water. Add new plants here AND add a
 * matching row to kPlantProfiles below (same order).
 */
enum class PlantType {
    MiniRose,
    Dracaena,  // incl. Madagascar dragon tree (Dracaena marginata)
    Count  // sentinel: number of plant types, keep last
};

/**
 * Moisture requirements for a plant, in % of the sensor's calibrated range
 * (0% = sensor in air, 100% = sensor in water).
 *
 * Watering uses hysteresis: a plant starts needing water when moisture drops
 * below minMoisturePct, and stops needing it once moisture rises above
 * targetMoisturePct.
 */
struct PlantProfile {
    const char* name;
    float minMoisturePct;
    float targetMoisturePct;
};

// Indexed by PlantType. Values are starting points: tune them by logging
// readings after a normal watering, since wet soil reads well below 100%.
inline constexpr PlantProfile kPlantProfiles[] = {
    /* MiniRose */ {"mini_rose", 40.0f, 60.0f},
    // Drought-tolerant: let the soil dry out partway between waterings.
    /* Dracaena */ {"dracaena", 25.0f, 45.0f},
};

static_assert(sizeof(kPlantProfiles) / sizeof(kPlantProfiles[0]) ==
                  static_cast<std::size_t>(PlantType::Count),
              "kPlantProfiles must have one entry per PlantType");

// Every profile must satisfy 0 <= min < target <= 100, checked at compile time.
constexpr bool allProfilesValid() {
    for (const auto& p : kPlantProfiles) {
        if (!(p.minMoisturePct >= 0.0f && p.minMoisturePct < p.targetMoisturePct &&
              p.targetMoisturePct <= 100.0f)) {
            return false;
        }
    }
    return true;
}

static_assert(allProfilesValid(),
              "Each plant profile needs 0 <= minMoisturePct < targetMoisturePct <= 100");

inline const PlantProfile& profileFor(PlantType type) {
    return kPlantProfiles[static_cast<std::size_t>(type)];
}
