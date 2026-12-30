#pragma once

#include <Arduboy2.h>
#include "../fxdata.h"

// Two padded 80x8 frames per species, in the same order as the Compendium.
// A normal or selected list row needs one raster read and no metadata lookup.
namespace CreatureLabel {
constexpr uint8_t width = 80;
constexpr uint24_t address(uint8_t id) {
    return creatureLabels + static_cast<uint16_t>(id) * (2 * width);
}
static_assert(worldTreasure - creatureLabels == 128UL * width * 2,
              "repack both label frames for all 128 species");
}
