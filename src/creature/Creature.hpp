#pragma once

#include "../lib/DataTypes.hpp"
#include "../lib/Type.hpp"
#include "../lib/Stats.hpp"
#include "../save/StoreRecord.hpp"

#ifndef CGFX_SPECIES_COUNT
#ifdef __AVR__
#include "../fxdata.h"
#define CGFX_SPECIES_COUNT (battleSprites48Frames / 2)
#else
// Host tests exercise the full supported roster capacity. Production AVR
// builds use the generated packed catalogue count above.
#define CGFX_SPECIES_COUNT 128
#endif
#endif

class Creature {

  public:
    // The packed sprite catalogue is generated in front/back pairs and is
    // authoritative for the active contiguous roster in this data build.
    static constexpr uint8_t SPECIES_COUNT = CGFX_SPECIES_COUNT;
    uint8_t id;
    // Precomputed folded duel pair from the species record (low nibble
    // primary, high nibble secondary; 15 = absent). Authored types stay in the
    // packed record for lure and world mappings.
    uint8_t duelTypes;
    uint8_t level;

    // Folded 5-bit duel attack set; bit i = duel type i, 0 = WAIT.
    uint8_t attackMask;
    // Maximum HP follows the capped, half-growth curve in LevelCurve.hpp.
    uint8_t hp;
    uint8_t speed; // 16 minus the species HP seed, independent of level

    Creature();
    // A party slot is occupied only with a real species and a real level.
    // Species 0 is valid (id 0); 255 is the vacancy/tombstone id and a zero
    // level is the uninitialized sentinel, so both mark an empty slot.
    bool occupied() const { return level != 0 && id != 255; }
    // Canonical empty party slot: id 255, level/moves/HP zeroed. Never let a
    // vacancy keep a stale identity.
    void clearVacancy();
    void load(CreatureData_t seed);
    void load(const StoreRecord &record);
    void loadSpecies(uint8_t species, uint8_t atLevel);
    void loadFromOpponentSeed(CreatureSeed seed);

    void setStats(CreatureData_t seed);
    // void loadSprite(CreatureData_t seed);
    // Cache the record's precomputed folded duel pair (A06). The authored
    // types remain packed in the species record; no runtime fold happens.
    void loadDuelTypes(CreatureData_t seed);

    uint8_t getAdvantage(DualType opponent);   // finds best advantage

    uint8_t seedToStat(uint8_t seed);
};
