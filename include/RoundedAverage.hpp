#pragma once

#include <cstdint>

/**
 * Integer mean of `count` samples whose total is `sum`, rounded to nearest
 * (halves round up). `count` must be non-zero.
 */
constexpr uint16_t roundedAverage(uint32_t sum, uint32_t count) {
    return static_cast<uint16_t>((sum + count / 2) / count);
}
