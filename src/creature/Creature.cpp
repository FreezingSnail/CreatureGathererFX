#include "Creature.hpp"

#include "../lib/DataTypes.hpp"
#include "../lib/ReadData.hpp"
#include "LevelCurve.hpp"

// This will need to load the creature seed from the progmemstore
Creature::Creature() {
    // Deterministic empty state: a default Creature is an empty party slot
    // (BattleSetup derives slot occupancy from level), so reset identity too.
    this->id = 0;
    this->duelTypes = 0xFF; // folded none/none
    this->level = 0;
    this->hp = 0;
    this->attackMask = 0;
}

void Creature::clearVacancy() {
    // The vacancy invariant: identity, level, moves and HP zeroed (id 255).
    // Types are never read for a vacant slot (occupancy gates every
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
    loadDuelTypes(seed);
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
    loadDuelTypes(seed);
    setStats(seed);
    attackMask = record.attackMask;
}

void Creature::loadFromOpponentSeed(CreatureSeed seed) {
    id = seed.id;
    CreatureData_t cSeed = getCreatureFromStore(id);
    loadDuelTypes(cSeed);
    level = seed.lvl;
    setStats(cSeed);
    attackMask = seed.attackMask;
    // loadSprite(cSeed);
}

// void Creature::loadSprite(CreatureData_t seed) {
//   this->sprite = creatureSprites[static_cast<uint8_t>((seed.id))];
// }

void Creature::loadDuelTypes(CreatureData_t seed) {
    // Precomputed at build time (A06); the record keeps the authored pair.
    this->duelTypes = seed.duelTypes;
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
