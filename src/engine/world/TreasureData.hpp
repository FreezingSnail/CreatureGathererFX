#pragma once
#include <stdint.h>

// cgfx-tools packs these rows into worldTreasure.bin. The save editor also reads them.
// Row index is the saved chest bit. Append new chests without reordering.
// Columns are tile X, tile Y and inventory ID (bit 7 selects consumables).
static const uint8_t treasureData[][3] PROGMEM = {
    {23, 123, 128}, // Pump locker - Tonic
    {41, 111, 5}, // East pipe chest - Sponge
    {19, 158, 129}, // Valve chest - Salve
    {32, 167, 11}, // Drain locker - Acorn
    {18, 215, 5}, // Chain locker - Sponge
    {17, 221, 130}, // Keeper’s chest - Elixir
    {59, 109, 2}, // Fern chest - Bell
    {84, 125, 129}, // Cap bed chest - Salve
    {67, 148, 8}, // High shelf chest - Dandelion
    {77, 164, 130}, // Underroot chest - Elixir
    {64, 202, 129}, // Bark chest - Salve
    {77, 214, 2}, // Heartwood chest - Bell
    {119, 122, 130}, // Pilgrim chest - Elixir
    {111, 114, 2}, // Ivory chest - Bell
    {140, 111, 5}, // Crown chest - Sponge
    {150, 124, 18}, // Archive chest - Tooth for an excavation or a Scale
    {105, 166, 11}, // Fault chest - Acorn
    {117, 165, 130}, // Eclipse chest - Elixir
    {99, 60, 8}, // Driftwood chest - Dandelion
    {115, 186, 5}, // Tide locker - Sponge
    {162, 194, 11}, // Prism chest - Acorn
    {65, 64, 5}, // Shoal chest - Sponge
    {69, 44, 2}, // Briar chest - Bell
    {103, 45, 5}, // Crown cache - Sponge
    {50, 46, 8}, // Wreck locker - Dandelion
    {55, 58, 130}, // Keel chest - Elixir
    {122, 59, 11}, // Basalt chest - Acorn
    {116, 50, 21}, // Crater cache - Scale for the lake or Grotto box
    {92, 134, 128}, // Clinic - Tonic
    {93, 134, 128}, // Clinic - Tonic
    {108, 134, 129}, // Mill - Salve
    {124, 134, 130}, // Herbalist - Elixir
    {43, 149, 13}, // Tidal pool - Pearl
    {51, 149, 14}, // Inner grove - Honeycomb
    {91, 149, 21}, // Reef Sanctuary - Scale
};
