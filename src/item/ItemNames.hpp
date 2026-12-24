#pragma once

#include "ItemIds.hpp"
#include "../lib/uint24.h"

namespace item {

struct ItemName {
    uint24_t part[2];
    uint8_t parts;
};

// Returns the fixed-width image-label address for lure or consumable ids.
// The normal/inverted frames are adjacent; invalid ids return zero parts.
ItemName itemNameAddr(ItemKind kind, uint8_t id);

} // namespace item
