#pragma once

#include <stdint.h>

constexpr uint8_t LEVEL_COUNT = 25;
constexpr uint8_t LEVEL_MAX = LEVEL_COUNT - 1;

// Cumulative experience thresholds are level cubed. Clamp old saves and any
// imported levels to the new level-24 ceiling before deriving stats.
static_assert((LEVEL_MAX * LEVEL_MAX * LEVEL_MAX) < 65535,
              "The cumulative level curve must fit in two bytes");

inline uint8_t clampLevel(uint8_t level) {
    return level > LEVEL_MAX ? LEVEL_MAX : level;
}

inline uint16_t levelExpThreshold(uint8_t level) {
    level = clampLevel(level);
    const uint16_t squared = static_cast<uint16_t>(level) * level;
    return static_cast<uint16_t>(squared * level);
}

constexpr uint16_t LEVEL_EXP_CAP = LEVEL_MAX * LEVEL_MAX * LEVEL_MAX;
inline uint16_t clampLevelExp(uint16_t exp) {
    return exp > LEVEL_EXP_CAP ? LEVEL_EXP_CAP : exp;
}

// Preserve the authored HP curve through level 8. Above it, apply half of
// each additional HP point, rounding that incremental growth upward.
inline uint8_t levelHP(uint8_t seed, uint8_t level) {
    if (level <= 8)
        return static_cast<uint8_t>(30u + 2u * level + seed * (level / 3u));
    return static_cast<uint8_t>(level + 38u +
        (seed * (level / 3u + 2u) + 1u) / 2u);
}

inline uint8_t levelFromExp(uint16_t exp) {
    // Only 23 thresholds. Stop at the first one beyond the stored XP.
    for (uint8_t next = 2; next <= LEVEL_MAX; ++next) {
        const uint16_t square = static_cast<uint16_t>(next) * next;
        if (exp < square * next) return next - 1;
    }
    return LEVEL_MAX;
}
