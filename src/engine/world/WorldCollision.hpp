#pragma once

#include <stdint.h>

#include "TilePropertyWindow.hpp"

namespace WorldCollision {

inline bool canEnter(int16_t x, int16_t y, uint16_t mapWidth, uint16_t mapHeight,
                     const uint8_t *windowStorage) {
    if (static_cast<uint16_t>(x) >= mapWidth ||
        static_cast<uint16_t>(y) >= mapHeight) {
        return false;
    }

    constexpr uint8_t required = TilePropertyWindow::OCCUPIED_BIT | TileProps::PROP_WALKABLE;
    return (TilePropertyWindow(windowStorage).cell(x, y) & required) == required;
}

} // namespace WorldCollision
