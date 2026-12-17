#pragma once
#include <stdint.h>
#include "../lib/FxRead.hpp"
#include "../lib/FxReadCounter.hpp"
#if !defined(TEST)
#include "../fxdata.h"
#endif

// Generated per-plot reward lookup (W0-3 Rewards::plotItem/plotCount). Host
// TEST substitutes the two-area fixture table; production and
// FX_READ_COUNTER builds read the packed cart row and declare one transition
// read per lookup.
namespace PlotReward {
constexpr uint8_t PLOT_COUNT = 8;

inline uint8_t item(uint8_t plot) {
#ifdef TEST
    static const uint8_t kItems[PLOT_COUNT] = {1, 4, 255, 255, 255, 255, 255, 255};
    return plot < PLOT_COUNT ? kItems[plot] : 255;
#else
    uint8_t value = 0;
    FxRead::bytes(Rewards::plotItem + plot, &value, 1);
    FxReadCounter::transitionExact(1);
    return value;
#endif
}

inline uint8_t count(uint8_t plot) {
#ifdef TEST
    static const uint8_t kCounts[PLOT_COUNT] = {1, 1, 0, 0, 0, 0, 0, 0};
    return plot < PLOT_COUNT ? kCounts[plot] : 0;
#else
    uint8_t value = 0;
    FxRead::bytes(Rewards::plotCount + plot, &value, 1);
    FxReadCounter::transitionExact(1);
    return value;
#endif
}
} // namespace PlotReward
