#pragma once

#include "../lib/DataTypes.hpp"
#include "../lib/Type.hpp"
#include "../lib/Stats.hpp"
#include "../save/StoreRecord.hpp"

class Creature {

  public:
    static constexpr uint8_t SPECIES_COUNT = 64;
    uint8_t id;
    // Precomputed folded duel pair from the species record (low nibble
    // primary, high nibble secondary; 15 = absent). Authored types stay in the
    // packed record for lure and world mappings.
    uint8_t duelTypes;
    uint8_t level;

    // Folded 5-bit duel attack set; bit i = duel type i, 0 = WAIT.
    uint8_t attackMask;
    // Maximum HP: 2*level + hpSeed*(level/3) + 30. The duel reads only HP.
    uint8_t hp;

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
    void loadFromOpponentSeed(CreatureSeed seed);

    void setStats(CreatureData_t seed);
    // void loadSprite(CreatureData_t seed);
    // Cache the record's precomputed folded duel pair (A06). The authored
    // types remain packed in the species record; no runtime fold happens.
    void loadDuelTypes(CreatureData_t seed);

    uint8_t getAdvantage(DualType opponent);   // finds best advantage

    uint8_t seedToStat(uint8_t seed);
};
