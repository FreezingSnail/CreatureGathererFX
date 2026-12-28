// CreatureGathererFX-ffm: this TU is the sole battle setup FX-reader boundary.
#include "BattleSetup.hpp"
#include "../../save/SaveFile.hpp"
#include "MoveUses.hpp"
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

uint8_t wildNeed(uint8_t level)
{
    const uint16_t raw = static_cast<uint16_t>(8) +
                         static_cast<uint16_t>(level) / 2;
    if (raw < 8) return 8;
    if (raw > 24) return 24;
    return static_cast<uint8_t>(raw);
}

// Battle indices are dense over the occupied members in party order
// (0..count-1); vacancies (empty slots, at any position) never enter the
// battle party, so no phantom member or species-255 lookup can occur. The
// real party slot for a battle index is recovered by the same occupancy
// scan at the two boundaries that touch the persistent roster
// (loadIncoming here, syncPlayerHp in BattleSession).
uint8_t playerSlotForBattleIndex(uint8_t battleIndex)
{
    uint8_t compact = 0;
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) {
        if (!player.party[slot].occupied()) continue;
        if (compact == battleIndex) return slot;
        ++compact;
    }
    return 255;
}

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
            state.bench[playerSide][benchSlot].id = player.party[slot].id;
            state.bench[playerSide][benchSlot].level = player.party[slot].level;
            state.bench[playerSide][benchSlot].hp = player.creatureHPs[slot];
            // Bench attack-type mask, indexed by battle slot.
            state.moveUsesSpent[playerSide][count] =
                duelAttackMask(player.party[slot]);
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

void setWildState(BattleState &state, bool gatherable, uint8_t tierRate,
                  uint8_t level)
{
    state.gatherable = gatherable;
    state.gather.progress = 0;
    state.gather.need = wildNeed(level);
    state.gather.fleeTurns = 6;
    state.gather.tierRate = gatherable ? tierRate : 0;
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
        if (slot == 0) {
            copyCreature(state.active[static_cast<uint8_t>(Side::Opponent)],
                         creature, creature.hp);
            continue;
        }
        const uint8_t benchSlot = static_cast<uint8_t>(slot - 1);
        state.bench[static_cast<uint8_t>(Side::Opponent)][benchSlot].id =
            creature.id;
        state.bench[static_cast<uint8_t>(Side::Opponent)][benchSlot].level =
            creature.level;
        state.bench[static_cast<uint8_t>(Side::Opponent)][benchSlot].hp =
            creature.hp;
        // Bench attack-type mask, indexed by original slot.
        state.moveUsesSpent[static_cast<uint8_t>(Side::Opponent)][slot] =
            duelAttackMask(creature);
    }
    return reads;
}

// Detailed host/legacy results retain the complete transition view.
#ifndef CGFX_BATTLE_COMPACT_RESULT
void captureTransitionBefore(const BattleState &state, ActionResult &out)
{
    for (uint8_t side = 0; side < 2; ++side) {
        out.speciesBefore[side] = state.active[side].id;
        out.maxHpBefore[side] = state.active[side].maxHp;
        out.hpBefore[side] = state.active[side].hp;
        out.hpAfter[side] = state.active[side].hp;
    }
    out.progressBefore = state.gather.progress;
    out.progressAfter = state.gather.progress;
}

void captureTransitionAfter(const BattleState &state, ActionResult &out)
{
    for (uint8_t side = 0; side < 2; ++side) {
        out.hpAfter[side] = state.active[side].hp;
    }
    out.progressAfter = state.gather.progress;
}
#endif

bool loadIncoming(const BattleState &state, Side side, uint8_t originalSlot,
                  const BenchSlot &slot, Combatant &incoming,
                  uint8_t &reads)
{
    reads = 0;
    if (slot.id >= Creature::SPECIES_COUNT || slot.hp == 0) {
        return false;
    }

    // Player battle indices are dense over occupied members; map back to
    // the real party slot (gaps included) before touching the roster.
    const uint8_t playerSlot =
        side == Side::Player ? playerSlotForBattleIndex(originalSlot) : 255;
#ifdef __AVR__
    // The shipping caller is the paused menu's original-slot snapshot. The
    // persistent player roster cannot change before this replacement boundary.
    if (side == Side::Player && playerSlot != 255) {
        copyCreature(incoming, player.party[playerSlot], slot.hp);
        return true;
    }
#else
    // Player records already carry their authored move IDs; reuse that cache
    // when it still names the same original slot. Synthetic/native fixtures
    // fall through to the canonical FX species record.
    if (side == Side::Player && playerSlot != 255 &&
        player.party[playerSlot].id == slot.id &&
        player.party[playerSlot].level == slot.level) {
        copyCreature(incoming, player.party[playerSlot], slot.hp);
        return true;
    }
#endif

    Creature creature;
#if defined(__AVR__) && !defined(CGFX_TRAINER_DEMO_EXPANSION)
    // The resident bench already owns the accepted species and level.
    // Only the original trainer slot's kit can differ from the species kit.
    creature.loadSpecies(slot.id, slot.level);
    reads = 1;
    if (side == Side::Opponent && state.trainer) {
        static_assert(sizeof(OpponentSeed) == 9 && sizeof(CreatureSeed) == 3 &&
                      offsetof(CreatureSeed, attackMask) == 2, "trainer row layout");
        const uint24_t row = opponent_seeds + uint16_t(state.trainerId) * 9;
        creature.attackMask = FxRead::indexed8(row, originalSlot * 3 + 2);
        ++reads;
    }
    copyCreature(incoming, creature, slot.hp);
#else
    if (side == Side::Opponent && state.trainer) {
        const OpponentSeed trainer = readOpponentSeed(state.trainerId);
        const CreatureSeed &authored = trainerSeed(trainer, originalSlot);
#ifndef __AVR__
        // Host fixtures can be synthetic; packaged trainer rows were already
        // validated when the party was counted and loaded.
        if (!validCreatureSeed(authored) ||
            trainerSpeciesForSlot(originalSlot, authored.id) != slot.id ||
            authored.lvl != slot.level) {
            return false;
        }
#endif
        loadTrainerCreature(creature, authored, originalSlot);
        reads = static_cast<uint8_t>(trainerReads + trainerCreatureReads(authored));
        copyCreature(incoming, creature, slot.hp);
        return true;
    }

    creature.loadSpecies(slot.id, slot.level);
    reads = speciesCreatureReads(creature);
    copyCreature(incoming, creature, slot.hp);
#endif
    return true;
}

#ifndef __AVR__
bool validSwitchRequest(const BattleState &state, Side side,
                        uint8_t originalSlot)
{
    const uint8_t sideIndex = static_cast<uint8_t>(side);
    const uint8_t count = state.partyCount[sideIndex];
    return !state.over && count > 0 && count <= PARTY_SIZE &&
           originalSlot < count && originalSlot != state.activeSlot[sideIndex] &&
           state.activeSlot[sideIndex] < count;
}
#endif

} // namespace

void copyCreature(Combatant &destination, const Creature &source, uint8_t hp)
{
    destination.id = source.id;
    destination.duelTypes = source.duelTypes;
    destination.level = source.level;
    destination.hp = hp;
    destination.maxHp = source.hp;
    destination.attackMask = duelAttackMask(source);
}

void beginWild(BattleState &state, uint8_t creatureId, uint8_t level,
               bool gatherable, uint8_t tierRate)
{
    clearState(state);
    setWildState(state, gatherable, tierRate, level);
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

bool applySwitch(BattleState &state, Side side, uint8_t originalSlot,
                 bool forced, ActionResult &out)
{
    resetActionResult(out);
    const uint8_t sideIndex = static_cast<uint8_t>(side);
    out.kind = ResultKind::Switch;
    out.actor = side;
    out.flags = forced ? FORCED_SWITCH : 0;

#ifndef CGFX_BATTLE_COMPACT_RESULT
    // Refused detailed results retain their pre/post transition snapshots.
    if (sideIndex < 2) {
        captureTransitionBefore(state, out);
    }
#endif
#ifndef __AVR__
    if (sideIndex >= 2 || !validSwitchRequest(state, side, originalSlot)) {
        out.flags |= REFUSED;
        return false;
    }
#endif

    const uint8_t activeSlot = state.activeSlot[sideIndex];
    const uint8_t targetBenchSlot = originalSlot < activeSlot
        ? originalSlot : static_cast<uint8_t>(originalSlot - 1);
    const BenchSlot incomingSlot = state.bench[sideIndex][targetBenchSlot];
    if (incomingSlot.hp == 0 || incomingSlot.id >= Creature::SPECIES_COUNT) {
        out.flags |= REFUSED;
#ifndef CGFX_BATTLE_COMPACT_RESULT
        captureTransitionAfter(state, out);
#endif
        return false;
    }

    BenchSlot outgoing;
    outgoing.id = state.active[sideIndex].id;
    outgoing.level = state.active[sideIndex].level;
    outgoing.hp = state.active[sideIndex].hp;
    Combatant incoming;
    uint8_t reads = 0;
    if (!loadIncoming(state, side, originalSlot, incomingSlot, incoming, reads)) {
        out.flags |= REFUSED;
#ifndef CGFX_BATTLE_COMPACT_RESULT
        captureTransitionAfter(state, out);
#endif
        return false;
    }
    FxReadCounter::transitionExact(reads);

    state.active[sideIndex] = incoming;
    if (side == Side::Opponent) recordSeen(incoming.id);
    state.activeSlot[sideIndex] = originalSlot;
    const uint8_t outgoingBenchSlot = activeSlot < originalSlot
        ? activeSlot : static_cast<uint8_t>(activeSlot - 1);
    // At most one member lies between the outgoing and incoming slots.
    static_assert(PARTY_SIZE == 3, "two-member bench");
    if (targetBenchSlot != outgoingBenchSlot)
        state.bench[sideIndex][targetBenchSlot] = state.bench[sideIndex][outgoingBenchSlot];
    state.bench[sideIndex][outgoingBenchSlot] = outgoing;
    const uint8_t usedBenchSlots = static_cast<uint8_t>(state.partyCount[sideIndex] - 1);
    if (usedBenchSlots < PARTY_SIZE - 1)
        state.bench[sideIndex][usedBenchSlots] = {};

    out.index = incoming.id;
#ifndef CGFX_BATTLE_COMPACT_RESULT
    out.hpAfter[sideIndex] = state.active[sideIndex].hp;
#endif
    return true;
}

} // namespace battle
