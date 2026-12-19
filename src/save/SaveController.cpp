#include "SaveController.hpp"

#include <avr/pgmspace.h>
#include <stddef.h>
#include <string.h>

#include "../audio/Audio.hpp"
#include "../common.hpp"
#include "../globals.hpp"
#include "../plants/PlantGamestate.hpp"
#include "Compaction.hpp"
#include "SaveFile.hpp"
#include "../creature/LevelCurve.hpp"
#include "../flags/flag_bit_array.hpp"
#include "../engine/world/LureStation.hpp"

namespace SaveController {
namespace {

// SaveFile.lures[24] + consumables[8] are contiguous and match item::Inventory
// exactly, so one 32-byte copy is the whole snapshot inventory block.
static_assert(offsetof(SaveFile, lures) + sizeof(item::Inventory) ==
                  offsetof(SaveFile, keyItems),
              "snapshot inventory block must be contiguous before keyItems");

SaveFile saveState = {};
static_assert(sizeof(FLAG_BIT_ARRAY) <= sizeof(saveState.flags),
              "SaveFile flags must fit generated game flags");
static_assert(sizeof(saveState) - offsetof(SaveFile, lures) ==
                  sizeof(player.inventory) + sizeof(player.keyItems) +
                      sizeof(player.savePad) + sizeof(player.coins),
              "snapshot bag tail must match Player tail");
static_assert(offsetof(Player, keyItems) ==
                  offsetof(Player, inventory) + sizeof(player.inventory) &&
              offsetof(Player, savePad) ==
                  offsetof(Player, keyItems) + sizeof(player.keyItems) &&
              offsetof(Player, coins) ==
                  offsetof(Player, savePad) + sizeof(player.savePad),
              "Player tail must be contiguous");
GameState_t stateBeforeSaving = GameState_t::WORLD;
bool savingStarted = false;

// SaveFile is a compaction buffer, not a second authoritative game state.
// Snapshot RAM immediately before saveBegin; the current party and other
// RAM-resident fields remain in this snapshot.
void captureLiveSaveState()
{
    if (gameState.state == GameState_t::BATTLE) {
        // BattleState owns current HP while the battle union is active. Copy it
        // back before SaveFile snapshots Player, then leave the session live.
        battleSession().syncPlayerHp();
    }
    // Clear the whole snapshot so the five reserved flag padding bytes are
    // canonical zero; the live fields below overwrite every other byte.
    memset(&saveState, 0, sizeof(saveState));
    saveState.playerLocation = gameState.playerLocation;
    memcpy(saveState.flags, gameState.flags, sizeof(FLAG_BIT_ARRAY));
    LureStation::capture(saveState.stationIdentity, saveState.stationProgress);
    for (uint8_t i = 0; i < 3; ++i) {
        // A live vacancy publishes as an empty slot even if a stale store
        // mapping survived; never rewrite a record under species 255.
        const uint8_t slot = player.party[i].occupied() ? storePartySlot(i) : 255;
        if (slot == 255) {
            saveState.partySlots[i] = 255;
            saveState.partyHP[i] = 0;
            // Publish the vacancy into the compaction party arrays too:
            // PrepareSpare overwrites saveState.partySlots from them, so a
            // stale mapping here would resurrect the record at HP 0 on the
            // next reload and zero its boxed HP in CopyStore.
            storeAssign(i, 255, 0);
            continue;
        }
        const uint8_t hp = player.creatureHPs[i];
        saveState.partySlots[i] = slot;
        saveState.partyHP[i] = hp;
        storeSetPartyHP(i, hp);
        StoreRecord record;
        if (!storeRead(slot, record)) continue;
        bool changed = record.id != player.party[i].id;
        record.id = player.party[i].id;
        if (levelFromExp(record.exp) != player.party[i].level) {
            record.exp = levelExpThreshold(player.party[i].level);
            changed = true;
        }
        {
            const uint8_t mask = static_cast<uint8_t>(player.party[i].attackMask & 0x1F);
            if (record.attackMask != mask) changed = true;
            record.attackMask = mask;
        }
        // HP-only changes belong to the checkpoint snapshot. Avoid consuming
        // journal capacity before commit; the compaction pass mirrors HP into
        // the matching StoreRecord in the same checkpoint publication.
        if (changed) {
            record.hpEncoded = hp + 1;
            storeWrite(slot, record);
        }
    }
    plants.plantStages.serialize(saveState.plantStages);
    for (uint8_t i = 0; i < 2; ++i)
        saveState.plantPairs[i] = plants.plantPairs[i].serialize();
    saveState.plantTicker = plants.ticker;

    // The one Player bag tail (inventory + keyItems + pad + coins) is the
    // snapshot authority and matches SaveFile lures..coins byte for byte.
    memcpy(saveState.lures, &player.inventory, sizeof(player.inventory) +
                                                  sizeof(player.keyItems) +
                                                  sizeof(player.savePad) +
                                                  sizeof(player.coins));
}

} // namespace

void begin(GameState_t returnState)
{
    // Mute and unregister the music timer before the snapshot mutates the
    // journal/store, so no audio FX fetch overlaps a save flash operation.
    audio::pause();
    captureLiveSaveState();
    stateBeforeSaving = returnState;
    savingStarted = true;
    saveBegin();
    gameState.state = GameState_t::SAVING;
}

void advance()
{
    if (!savingStarted) {
        begin(GameState_t::WORLD);
    }

    if (saveStepAdvance(saveState) == SaveStep::Done) {
        savingStarted = false;
        audio::resume();
        gameState.state = stateBeforeSaving;
    }
}

void drawStatus()
{
}

void seedEmptyParty()
{
    storeFresh();
    for (uint8_t i = 0; i < 3; ++i) player.clearSlot(i);
}

void seedParty()
{
    for (uint8_t i = 0; i < 3; ++i) {
        if (!player.party[i].occupied()) {
            // Vacant live slot: publish an empty party slot, never a
            // species-255 record under a stale stable slot.
            player.clearSlot(i);
            storeAssign(i, 255, 0);
            continue;
        }
        StoreRecord record = {};
        record.id = player.party[i].id;
        record.exp = levelExpThreshold(player.party[i].level);
        record.hpEncoded = player.creatureHPs[i] + 1;
        record.attackMask = static_cast<uint8_t>(player.party[i].attackMask & 0x1F);
        storeWrite(i, record);
        storeAssign(i, i, player.creatureHPs[i]);
    }
}
void applyWorldStart(bool restored)
{
    // The old map never set bit 1 (formerly the unused door flag).
    // Keep its party, inventory and story flags, but move old coordinates
    // to Starter Town once. Fresh starts set flag_coast in the start event.
    constexpr uint8_t coastMask = 1u << 1;
    if (!restored || !gameState.getFlag(0, coastMask)) {
        gameState.playerLocation = 78u | (76u << 8);
        if (restored) gameState.setFlag(0, coastMask);
    }
}

bool load()
{
    if (!saveFileLoad(saveState)) return false;
    gameState.playerLocation = saveState.playerLocation;
    memcpy(gameState.flags, saveState.flags, sizeof(FLAG_BIT_ARRAY));
    LureStation::restore(saveState.stationIdentity, saveState.stationProgress);
    for (uint8_t i = 0; i < 3; ++i) {
        StoreRecord record;
        const uint8_t slot = saveState.partySlots[i];
        if (slot == 255 || !storeRead(slot, record)) {
            // Full vacancy invariant: a stale level/moves/HP from the
            // previous live occupant must not survive into the empty slot.
            player.clearSlot(i);
            continue;
        }
        player.party[i].load(record);
        if (!player.party[i].occupied()) {
            // Tombstone record at a live slot: restore as a vacancy.
            player.clearSlot(i);
            continue;
        }
        const uint8_t maxHP = player.party[i].hp;
        player.creatureHPs[i] = saveState.partyHP[i] > maxHP ? maxHP : saveState.partyHP[i];
    }
    plants.plantStages.restore(saveState.plantStages);
    for (uint8_t i = 0; i < 2; ++i)
        plants.plantPairs[i].restore(saveState.plantPairs[i]);
    plants.ticker = saveState.plantTicker;
    // Restore the single Player bag tail from the snapshot and re-point any
    // future battle item use at that same live bag.
    memcpy(&player.inventory, saveState.lures, sizeof(player.inventory) +
                                                   sizeof(player.keyItems) +
                                                   sizeof(player.savePad) +
                                                   sizeof(player.coins));
    item::setBattleInventory(&player.inventory);
    return true;
}
} // namespace SaveController
