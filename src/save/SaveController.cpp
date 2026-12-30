#include "SaveController.hpp"

#include <avr/pgmspace.h>
#include <stddef.h>
#include <string.h>

#include "../audio/Audio.hpp"
#include "../common.hpp"
#include "../globals.hpp"
#include "../engine/menu/CollectionMenu.hpp"
#include "FlashBackend.hpp"
#include "Compaction.hpp"
#include "SaveFile.hpp"
#include "../creature/LevelCurve.hpp"
#include "../flags/flag_bit_array.hpp"
#include "../engine/world/LureStation.hpp"

extern SaveFile saveState;
namespace SaveController {
namespace {

// SaveFile.lures[24] + consumables[8] are contiguous and match item::Inventory
// exactly, so one 32-byte copy is the whole snapshot inventory block.
static_assert(offsetof(SaveFile, lures) + sizeof(item::Inventory) ==
                  offsetof(SaveFile, keyItems),
              "snapshot inventory block must be contiguous before keyItems");

static_assert(sizeof(FLAG_BIT_ARRAY) <= sizeof(saveState.flags),
              "SaveFile flags must fit generated game flags");
static_assert(offsetof(SaveFile, progress) - offsetof(SaveFile, lures) ==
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

// Growth and swaps journal species, XP and moves before publishing the live
// member. At a menu save only party HP and vacancies still need capturing.
void captureLiveSaveState()
{
    saveState.playerLocation = gameState.playerLocation;
    for (uint8_t i = 0; i < 3; ++i) {
        // Clear stale mappings so CopyStore cannot zero a boxed creature's HP.
        if (!player.party[i].occupied() || storePartySlot(i) == 255)
            storeAssign(i, 255, 0);
        else
            storeSetPartyHP(i, player.creatureHPs[i]);
    }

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
    // Stop music FX reads before beginning any flash operations.
    audio::pause();
    captureLiveSaveState();
    stateBeforeSaving = returnState;
    saveBegin();
    gameState.state = GameState_t::SAVING;
}

void advance()
{
    if (saveStepAdvance(saveState) == SaveStep::Done) {
        audio::resume();
        gameState.state = stateBeforeSaving;
    }
}

void drawStatus()
{
    // Only the two transition frames fetch art. Never issue a data read
    // during a pending erase, even if a caller requests a redraw early.
    if (!flash.busy())
        drawMenuFrame(menuPages + 50, gameState.state == GameState_t::SAVING ? 6 : 7);
}

void seedEmptyParty()
{
    memset(saveState.lureBookReserved, 0, sizeof(saveState.lureBookReserved));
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
    if (!restored) {
        // New game only: clear the live/snapshot flags before any script,
        // guild or quest reader can observe a previous session's bytes.
        memset(saveState.flags, 0, sizeof(saveState.flags));
        memset(saveState.lureBookReserved, 0, sizeof(saveState.lureBookReserved));
        memset(&saveState.progress, 0, sizeof(saveState.progress));
        LureStation::reset();
        gameState.playerLocation = saveState.lastHealer = STARTER_HOME;
    }
}

bool load()
{
    if (!saveFileLoad(saveState)) return false;
    gameState.playerLocation = saveState.playerLocation;
    // Flags were decoded straight into saveState.flags by storeBoot, which
    // is the live store; nothing to copy. A failed boot never reaches here
    // and never touches the flag bytes (no checkpoint was decoded).
    LureStation::reset();
    for (uint8_t i = 0; i < 3; ++i) {
        StoreRecord record;
        const uint8_t slot = saveState.partySlots[i];
        if (!storeRead(slot, record) || record.id == 255) {
            // Full vacancy invariant: a stale level/moves/HP from the
            // previous live occupant must not survive into the empty slot.
            player.clearSlot(i);
            continue;
        }
        player.party[i].load(record);
        const uint8_t maxHP = player.party[i].hp;
        player.creatureHPs[i] = saveState.partyHP[i] > maxHP ? maxHP : saveState.partyHP[i];
        storeSetPartyHP(i, player.creatureHPs[i]);
    }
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
