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
    this->speed = 0;
    this->attackMask = 0;
}

void Creature::clearVacancy() {
    // The vacancy invariant: identity, level, moves and HP zeroed (id 255).
    // Types are never read for a vacant slot (occupancy gates every
    // consumer), so they are not part of the invariant.
    this->id = 255;
    this->level = 0;
    this->hp = 0;
    this->speed = 0;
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
    loadSpecies(record.id, levelFromExp(record.exp));
    attackMask = record.attackMask;
}

// Share the single species read and stat calculation across wild, trainer
// and stored creatures. The latter two override the default attack kit.
void Creature::loadSpecies(uint8_t species, uint8_t atLevel) {
    const CreatureData_t seed = getCreatureFromStore(species);
    id = species;
    level = atLevel;
    loadDuelTypes(seed);
    setStats(seed);
    attackMask = seed.attackMask;
}

void Creature::loadFromOpponentSeed(CreatureSeed seed) {
    loadSpecies(seed.id, seed.lvl);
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
    level = clampLevel(level);
    speed = 16 - seed.hpSeed;
    this->hp = levelHP(seed.hpSeed, level);
}

// some ai to find best advantage should move this out of this class though
// going to need this for the opponent ai
uint8_t Creature::getAdvantage(DualType opponent) {
    return 0;
}

uint8_t Creature::seedToStat(uint8_t seed) {
    return static_cast<uint8_t>(levelHP(seed, level) - 30u);
}
