#include "doctest/doctest.h"

#include <cstring>

#include "PlantProfiles.hpp"

// Range validity (0 <= min < target <= 100) is enforced at compile time by
// static_assert in PlantProfiles.hpp; these tests pin the actual values.

TEST_CASE("mini rose profile") {
    const PlantProfile& p = profileFor(PlantType::MiniRose);

    CHECK(std::strcmp(p.name, "mini_rose") == 0);
    CHECK(p.minMoisturePct == 40.0f);
    CHECK(p.targetMoisturePct == 60.0f);
}

TEST_CASE("dracaena profile") {
    const PlantProfile& p = profileFor(PlantType::Dracaena);

    CHECK(std::strcmp(p.name, "dracaena") == 0);
    CHECK(p.minMoisturePct == 25.0f);
    CHECK(p.targetMoisturePct == 45.0f);
}

TEST_CASE("every plant type maps to a distinct profile") {
    constexpr auto count = static_cast<std::size_t>(PlantType::Count);
    for (std::size_t i = 0; i < count; ++i) {
        for (std::size_t j = i + 1; j < count; ++j) {
            CHECK(&profileFor(static_cast<PlantType>(i)) !=
                  &profileFor(static_cast<PlantType>(j)));
        }
    }
}
