#include "doctest/doctest.h"

#include "RoundedAverage.hpp"

TEST_CASE("roundedAverage") {
    SUBCASE("exact averages") {
        CHECK(roundedAverage(0, 32) == 0);
        CHECK(roundedAverage(2000u * 32u, 32) == 2000);
    }
    SUBCASE("full-scale 12-bit readings do not overflow") {
        CHECK(roundedAverage(4095u * 32u, 32) == 4095);
    }
    SUBCASE("rounds to nearest, halves up") {
        // 32 samples: remainder < 16 rounds down, >= 16 rounds up
        CHECK(roundedAverage(100u * 32u + 15u, 32) == 100);
        CHECK(roundedAverage(100u * 32u + 16u, 32) == 101);
        CHECK(roundedAverage(100u * 32u + 31u, 32) == 101);
    }
    SUBCASE("single sample is unchanged") {
        CHECK(roundedAverage(1234, 1) == 1234);
    }
}
