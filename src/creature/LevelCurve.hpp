#pragma once

#include <stdint.h>

constexpr uint8_t LEVEL_COUNT = 32;

// Cumulative experience thresholds are level cubed, computed with bounded
// 16-bit arithmetic instead of a linked PROGMEM table (A04). 31*31=961 and
// 961*31=29791 both fit in uint16_t, and the search never asks for a level
// above LEVEL_COUNT-1. Level search and XP rules are unchanged.
static_assert(((LEVEL_COUNT - 1) * (LEVEL_COUNT - 1) * (LEVEL_COUNT - 1)) < 65535,
              "The cumulative level curve must fit in two bytes");

inline uint16_t levelExpThreshold(uint8_t level) {
    const uint16_t squared = static_cast<uint16_t>(level) * level;
    return static_cast<uint16_t>(squared * level);
}

inline uint8_t levelFromExp(uint16_t exp) {
    uint8_t low = 1;
    uint8_t high = LEVEL_COUNT - 1;
    while (low < high) {
        const uint8_t middle = (low + high + 1) / 2;
        if (exp >= levelExpThreshold(middle)) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    return low;
}
