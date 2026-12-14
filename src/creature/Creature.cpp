#include "Creature.hpp"

#include "../lib/DataTypes.hpp"
#include "../lib/ReadData.hpp"
#include "LevelCurve.hpp"

// The one linked level table. `extern` overrides the internal linkage that a
// namespace-scope const would otherwise get; AVR places it in PROGMEM.
#ifdef __AVR__
#define LEVEL_EXP_TABLE PROGMEM
#else
#define LEVEL_EXP_TABLE
#endif
extern constexpr uint16_t LEVEL_EXP[LEVEL_COUNT] LEVEL_EXP_TABLE = {
    0, 1, 8, 27, 64, 125, 216, 343,
    512, 729, 1000, 1331, 1728, 2197, 2744, 3375,
    4096, 4913, 5832, 6859, 8000, 9261, 10648, 12167,
    13824, 15625, 17576, 19683, 21952, 24389, 27000, 29791,
};
#undef LEVEL_EXP_TABLE
static_assert(LEVEL_EXP[31] < 65535, "Maximum cumulative experience must fit in two bytes");

// This will need to load the creature seed from the progmemstore
Creature::Creature() {
    // Deterministic empty state: a default Creature is an empty party slot
    // (BattleSetup derives slot occupancy from level), so reset identity too.
    this->id = 0;
    this->level = 0;
    this->hp = 0;
    this->attackMask = 0;
}

void Creature::clearVacancy() {
    // The vacancy invariant: identity, level, moves and HP zeroed (id 255).
    // Types/status are never read for a vacant slot (occupancy gates every
    // consumer), so they are not part of the invariant.
    this->id = 255;
    this->level = 0;
    this->hp = 0;
    this->attackMask = 0;
}

void Creature::load(CreatureData_t seed) {
    id = static_cast<uint8_t>((seed.id));
    // Legacy species-only callers have no experience. Keep their current
    // maximum-level setup until they load a StoreRecord.
    level = levelFromExp(levelExpThreshold(LEVEL_COUNT - 1));
    loadTypes(seed);
    setStats(seed);
    attackMask = seed.attackMask;
    // loadSprite(seed);
}

void Creature::load(const StoreRecord &record) {
    // A tombstone record (id 255) is a vacancy, never a species: do not
    // resolve it through the creature store.
    if (record.id == 255) {
        clearVacancy();
        return;
    }
    id = record.id;
    level = levelFromExp(record.exp);
    CreatureData_t seed = getCreatureFromStore(id);
    loadTypes(seed);
    setStats(seed);
    attackMask = record.attackMask;
}

void Creature::loadFromOpponentSeed(CreatureSeed seed) {
    id = seed.id;
    CreatureData_t cSeed = getCreatureFromStore(id);
    loadTypes(cSeed);
    level = seed.lvl;
    setStats(cSeed);
    attackMask = seed.attackMask;
    // loadSprite(cSeed);
}

// void Creature::loadSprite(CreatureData_t seed) {
//   this->sprite = creatureSprites[static_cast<uint8_t>((seed.id))];
// }

void Creature::loadTypes(CreatureData_t seed) {
    this->types = DualType((Type) static_cast<uint8_t>((seed.type1)), (Type) static_cast<uint8_t>((seed.type2)));
}

void Creature::setStats(CreatureData_t seed) {
    // need to bulk up lineraly
    this->hp = seedToStat((seed.hpSeed)) + 30;
}

// some ai to find best advantage should move this out of this class though
// going to need this for the opponent ai
uint8_t Creature::getAdvantage(DualType opponent) {
    return 0;
}

uint8_t Creature::seedToStat(uint8_t seed) {
    return 2 * level + (seed * (level / 3));
    // return (2*this->level)*(seed/3);
}
