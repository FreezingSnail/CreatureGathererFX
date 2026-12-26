#pragma once

#include "ItemIds.hpp"
#include "../lib/uint24.h"

namespace item {

constexpr uint8_t ITEM_LABEL_WIDTH = 80;

// Returns the fixed-width image-label address for lure or consumable ids.
// The normal/inverted frames are adjacent; invalid ids return zero.
uint24_t itemNameAddr(ItemKind kind, uint8_t id);

} // namespace item
