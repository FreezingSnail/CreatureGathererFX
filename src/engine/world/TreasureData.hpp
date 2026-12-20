#pragma once
#include <stdint.h>

// Row index is the saved chest bit. Append new chests without reordering.
// Columns are tile X, tile Y and inventory ID (bit 7 selects consumables).
static const uint8_t treasureData[][3] PROGMEM = {
    {23, 123, 128}, // Pump locker - Tonic
    {41, 111, 3}, // East pipe chest - Water lure
    {19, 158, 129}, // Valve chest - Salve
    {32, 167, 9}, // Drain locker - Earth lure
    {18, 215, 4}, // Chain locker - Water lure tier 2
    {17, 221, 130}, // Keeper’s chest - Elixir
    {59, 109, 0}, // Fern chest - Spirit lure
    {84, 125, 129}, // Cap bed chest - Salve
    {67, 148, 6}, // High shelf chest - Wind lure
    {77, 164, 130}, // Underroot chest - Elixir
    {64, 202, 129}, // Bark chest - Salve
    {77, 214, 1}, // Heartwood chest - Spirit lure tier 2
    {119, 122, 130}, // Pilgrim chest - Elixir
    {111, 114, 0}, // Ivory chest - Spirit lure
    {140, 111, 3}, // Crown chest - Water lure
    {150, 124, 135}, // Archive chest - Crystal
    {105, 166, 10}, // Fault chest - Earth lure tier 2
    {117, 165, 130}, // Eclipse chest - Elixir
    {99, 60, 6}, // Driftwood chest - Wind lure
    {115, 186, 3}, // Tide locker - Water lure
    {162, 194, 9}, // Prism chest - Earth lure
    {65, 64, 3}, // Shoal chest - Water lure
    {69, 44, 6}, // Briar chest - Wind lure
    {103, 45, 9}, // Crown cache - Earth lure
    {50, 46, 3}, // Wreck locker - Water lure
    {55, 58, 130}, // Keel chest - Elixir
    {122, 59, 9}, // Basalt chest - Earth lure
    {116, 50, 135}, // Crater cache - Crystal
};
