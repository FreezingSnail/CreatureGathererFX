// CreatureGathererFX-ffm: this TU is the sole battle setup FX-reader boundary.
#include "BattleSetup.hpp"
#include "../../save/SaveFile.hpp"
#include "../../lib/ReadData.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../lib/FxRead.hpp"
#include "../../player/Player.hpp"
#include "DuelKernel.hpp"
#include <string.h>
#include <stddef.h>

extern Player player;

namespace battle {
namespace {

// Resident folded 5-type attack mask of a creature. The mask is authored data
// (CreatureData_t.attackMask), so a bench member's set travels with its record
// and the AI can pick a counter with no FX read during Choice.
uint8_t duelAttackMask(const Creature &creature)
{
    return static_cast<uint8_t>(creature.attackMask & 0x1F);
}

void clearState(BattleState &state)
{
    // One byte-clear covers the combatants, benches, party slots, gathered
    // bytes, cached masks, flags and round facts; then restore the two
    // folded-none combatant types and the absent trainer id sentinel.
    memset(&state, 0, sizeof(state));
    state.active[0].duelTypes = 0xFF;
    state.active[1].duelTypes = 0xFF;
    state.trainerId = 255;
}

uint8_t trainerSpeciesForSlot(uint8_t slot, uint8_t sourceSpecies)
{
#ifdef CGFX_TRAINER_DEMO_EXPANSION
    static const uint8_t expansionSpecies[3] = {33, 56, 63};
    return slot < 3 ? expansionSpecies[slot] : sourceSpecies;
#else
    static_cast<void>(slot);
    return sourceSpecies;
#endif
}

void loadTrainerCreature(Creature &creature, const CreatureSeed &seed,
                        uint8_t partySlot)
{
#ifdef CGFX_TRAINER_DEMO_EXPANSION
    const uint8_t species = trainerSpeciesForSlot(partySlot, seed.id);
    if (species != seed.id) {
        const CreatureData_t data = getCreatureFromStore(species);
        creature.id = data.id;
        creature.level = seed.lvl;
        creature.loadDuelTypes(data);
        creature.setStats(data);
        creature.attackMask = data.attackMask;
    } else {
        creature.loadFromOpponentSeed(seed);
    }
#else
    creature.loadFromOpponentSeed(seed);
#endif
}

const CreatureSeed &trainerSeed(const OpponentSeed &seed, uint8_t index)
{
    switch (index) {
    case 0: return seed.firstCreature;
    case 1: return seed.secondCreature;
    default: return seed.thirdCreature;
    }
}

// Battle indices are dense over occupied members in original party order.
bool initializePlayer(BattleState &state)
{
    const uint8_t playerSide = static_cast<uint8_t>(Side::Player);
    uint8_t count = 0;
    uint8_t benchSlot = 0;
    uint8_t activeBattleIndex = 0;
    bool haveActive = false;
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) {
        if (!player.party[slot].occupied()) continue;
        if (!haveActive && player.creatureHPs[slot] != 0) {
            // First living occupied member leads, wherever its real slot
            // sits; every other occupied member benches in party order.
            haveActive = true;
            activeBattleIndex = count;
            copyCreature(state.active[playerSide], player.party[slot],
                         player.creatureHPs[slot]);
        } else {
            // With three occupied KO slots no lead was selected. Keep the
            // party count for the terminal result without a third bench write.
            if (benchSlot == PARTY_SIZE - 1) {
                ++count;
                break;
            }
            copyCreature(state.bench[playerSide][benchSlot], player.party[slot],
                         player.creatureHPs[slot]);
            ++benchSlot;
        }
        ++count;
    }
    state.partyCount[playerSide] = count;
    state.activeSlot[playerSide] = activeBattleIndex;
    return haveActive;
}

bool validCreatureSeed(const CreatureSeed &seed)
{
    return seed.lvl != 0 && seed.id < Creature::SPECIES_COUNT;
}

uint8_t speciesCreatureReads(const Creature &creature)
{
    static_cast<void>(creature);
    // One species record carries the authored attack mask; no move-table read.
    return 1;
}

// The native fixture models the legacy pointer lookup. Cart rows are dense.
#ifdef __AVR__
constexpr uint8_t trainerReads = 1;
#else
constexpr uint8_t trainerReads = 2;
#endif

uint8_t trainerCreatureReads(const CreatureSeed &seed)
{
    static_cast<void>(seed);
    return 1; // Species record only; the attack mask travels with it.
}

uint8_t fillTrainer(BattleState &state, const OpponentSeed &seed, uint8_t count)
{
    uint8_t reads = 0;
    for (uint8_t slot = 0; slot < count; ++slot) {
        Creature creature;
        const CreatureSeed &authored = trainerSeed(seed, slot);
        loadTrainerCreature(creature, authored, slot);
        reads = static_cast<uint8_t>(reads + trainerCreatureReads(authored));
        copyCreature(slot ? state.bench[1][slot - 1] : state.active[1],
                     creature, creature.hp);
    }
    return reads;
}

} // namespace

void copyCreature(Combatant &destination, const Creature &source, uint8_t hp)
{
    destination.id = source.id;
    destination.duelTypes = source.duelTypes;
    destination.level = source.level;
    destination.hp = hp;
    destination.speed = source.speed;
    destination.maxHp = source.hp;
    destination.attackMask = duelAttackMask(source);
}

void beginWild(BattleState &state, uint8_t creatureId, uint8_t level,
               bool gatherable, uint8_t tierRate)
{
    clearState(state);
    state.gatherable = gatherable;
    state.gather.tierRate = gatherable ? tierRate : 0;
    if (!initializePlayer(state) || creatureId >= Creature::SPECIES_COUNT || level == 0) {
        state.over = true;
        return;
    }

    Creature creature;
    creature.loadSpecies(creatureId, level);
    recordSeen(creatureId);
    copyCreature(state.active[static_cast<uint8_t>(Side::Opponent)],
                 creature, creature.hp);
    FxReadCounter::transitionExact(speciesCreatureReads(creature));
    state.partyCount[static_cast<uint8_t>(Side::Opponent)] = 1;
    state.activeSlot[static_cast<uint8_t>(Side::Opponent)] = 0;
    state.trainer = false;
}

void beginTrainer(BattleState &state, uint8_t opponentId)
{
    clearState(state);
    state.trainer = true;
    state.trainerId = opponentId;
    if (!initializePlayer(state)) {
        state.over = true;
        return;
    }

    const OpponentSeed seed = readOpponentSeed(opponentId);
    uint8_t count = 0;
    while (count < PARTY_SIZE && validCreatureSeed(trainerSeed(seed, count))) {
        ++count;
    }
    if (count == 0) {
        state.over = true;
        return;
    }

    state.partyCount[static_cast<uint8_t>(Side::Opponent)] = count;
    state.activeSlot[static_cast<uint8_t>(Side::Opponent)] = 0;
    const uint8_t reads = fillTrainer(state, seed, count);
    recordSeen(state.active[static_cast<uint8_t>(Side::Opponent)].id);
    FxReadCounter::transitionExact(static_cast<uint8_t>(trainerReads + reads));
}

// Bytewise swap avoids a stack copy of a complete member.
__attribute__((noinline)) static void swapMembers(Combatant &a, Combatant &b)
{
    uint8_t *left = reinterpret_cast<uint8_t *>(&a);
    uint8_t *right = reinterpret_cast<uint8_t *>(&b);
    for (uint8_t n = sizeof(a); n; --n) {
        const uint8_t saved = *left;
        *left++ = *right;
        *right++ = saved;
    }
}

void applySwitch(BattleState &state, uint8_t side, uint8_t target)
{
    // Choices, AI counters and promotions already name a living reserve.
    const uint8_t active = state.activeSlot[side];
    BenchSlot *bench = state.bench[side];
    const uint8_t incoming = target < active ? target : target - 1;
    swapMembers(state.active[side], bench[incoming]);
    // Only switching between the two end slots crosses a third member.
    static_assert(PARTY_SIZE == 3, "at most one intervening reserve");
    if ((active ^ target) == 2) swapMembers(bench[0], bench[1]);
    state.activeSlot[side] = target;
    if (side) recordSeen(state.active[side].id);
}

} // namespace battle
