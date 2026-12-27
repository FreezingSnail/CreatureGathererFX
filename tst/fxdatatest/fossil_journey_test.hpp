#pragma once
// W7-R permanent production-profile (no TEST/FX_READ_COUNTER) journey proof
// for A7 Fossil Grotto on the Open Bay packed cart: clean boot and ordinary
// A1-A6 gate progress, locked Grotto ferry and locked Cliff Walk A7 crossing,
// unlocked entry (137,80)->(134,80), ungated return (135,80)->(138,80), local
// rest/sign, lake fishing and ammonite fossil field
// sources, dry wild-patch battle and production GATHER, captain row 30 at
// (117,72) victory once and cleared repeat with the current completion message,
// box/station 6 placement/reveal, explicit SAVE/reload on the far side,
// defeat recovery to Starter Town (78,76), intact A1-A6 regions/flags, the
// outbound Grotto ferry unlocking only after victory, west pier (112,80) to
// River Forks (52,34), and both offshore ferry round trips across six islands.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "journey_check.hpp"
#include "flag_operand.hpp"
#include "src/GameState.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/draw.h"
#include "src/engine/menu/MenuIntent.hpp"
#include "src/engine/world/Chunk.hpp"
#include "src/engine/world/FieldSource.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/lib/ReadData.hpp"
#include "src/lib/random.hpp"
#include "src/player/Player.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"
#include "trainer_greeting.hpp"
// Reuse the live checkpoint buffer to keep device test stack usage bounded.
extern SaveFile saveState;

extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;
extern uint16_t flag_zzz_tools_rod, flag_zzz_tools_brush;
extern uint16_t flag_shellstone_complete;
extern uint16_t flag_huskfield_complete;
extern uint16_t flag_dewcap_complete;
extern uint16_t flag_market_complete;
extern uint16_t flag_crystal_complete;
extern uint16_t flag_fossil_complete;

extern uint16_t flag_signal_bell;
extern uint16_t flag_heartseed;
extern uint16_t flag_reliquary_complete;

namespace fossil_journey_detail {

constexpr uint16_t at(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(x) |
           (static_cast<uint16_t>(static_cast<uint16_t>(y) << 8));
}
constexpr uint8_t TOOTH = 18;
constexpr uint8_t ITEM5 = 5;
constexpr uint8_t ITEM2 = 2;
constexpr uint16_t MISS_SEED = 1;
constexpr uint16_t HIT_SEED = 2;
constexpr uint8_t STATION6 = 6;

constexpr uint8_t mv(Direction d, uint8_t n) {
    return static_cast<uint8_t>((static_cast<uint8_t>(d) << 4) | (n & 0x0F));
}

// Compact safe/wild travel routes derived from the packed collision map.
const uint8_t R_TRAIL[] PROGMEM = {
    mv(Direction::LEFT, 4), mv(Direction::DOWN, 2), mv(Direction::LEFT, 10),
    mv(Direction::UP, 1), mv(Direction::LEFT, 12), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 4), mv(Direction::UP, 1), mv(Direction::LEFT, 4),
    mv(Direction::UP, 1)};
const uint8_t R_BAY_NEAR[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::DOWN, 2), mv(Direction::LEFT, 5),
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 3), mv(Direction::DOWN, 2),
    mv(Direction::RIGHT, 2)};
const uint8_t R_BAY_OUT[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::UP, 2), mv(Direction::LEFT, 3),
    mv(Direction::UP, 6), mv(Direction::RIGHT, 1), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 1), mv(Direction::UP, 2), mv(Direction::RIGHT, 1),
    mv(Direction::UP, 7), mv(Direction::LEFT, 3), mv(Direction::UP, 1),
    mv(Direction::LEFT, 1), mv(Direction::UP, 6), mv(Direction::LEFT, 2),
    mv(Direction::UP, 15), mv(Direction::UP, 4)};
const uint8_t R_HUSK_FORKS[] PROGMEM = {
    mv(Direction::RIGHT, 8), mv(Direction::UP, 3), mv(Direction::RIGHT, 8),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 1), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 6), mv(Direction::DOWN, 4), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 5), mv(Direction::DOWN, 3),
    mv(Direction::RIGHT, 1), mv(Direction::DOWN, 1)};
const uint8_t R_FORKS_BOSS26[] PROGMEM = {
    mv(Direction::UP, 1), mv(Direction::LEFT, 1), mv(Direction::UP, 3),
    mv(Direction::LEFT, 5), mv(Direction::DOWN, 4), mv(Direction::LEFT, 5),
    mv(Direction::UP, 4), mv(Direction::LEFT, 6), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 4), mv(Direction::LEFT, 8),
    mv(Direction::UP, 4), mv(Direction::LEFT, 2), mv(Direction::UP, 1),
    mv(Direction::LEFT, 2)};
const uint8_t R_BOSS26_FORKS[] PROGMEM = {
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 2),
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 5), mv(Direction::UP, 5),
    mv(Direction::RIGHT, 7), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1),
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 6), mv(Direction::UP, 4),
    mv(Direction::RIGHT, 4), mv(Direction::DOWN, 4), mv(Direction::RIGHT, 3)};
const uint8_t R_DEW_WOODS[] PROGMEM = {
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 11), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 3), mv(Direction::UP, 1), mv(Direction::RIGHT, 1),
    mv(Direction::UP, 3), mv(Direction::RIGHT, 2), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 7), mv(Direction::UP, 1), mv(Direction::RIGHT, 2),
    mv(Direction::UP, 3), mv(Direction::RIGHT, 6), mv(Direction::DOWN, 2),
    mv(Direction::RIGHT, 6), mv(Direction::DOWN, 3), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 2), mv(Direction::RIGHT, 2)};
const uint8_t R_WOODS_BOSS[] PROGMEM = {
    mv(Direction::DOWN, 2), mv(Direction::LEFT, 5), mv(Direction::UP, 3),
    mv(Direction::LEFT, 6), mv(Direction::DOWN, 4), mv(Direction::LEFT, 6),
    mv(Direction::UP, 2), mv(Direction::LEFT, 11), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 1), mv(Direction::LEFT, 1),
    mv(Direction::DOWN, 1), mv(Direction::LEFT, 2), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 4), mv(Direction::UP, 2), mv(Direction::LEFT, 3),
    mv(Direction::UP, 1), mv(Direction::LEFT, 2)};
const uint8_t R_BOSS_WOODS[] PROGMEM = {
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 7), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 3), mv(Direction::UP, 1), mv(Direction::RIGHT, 1),
    mv(Direction::UP, 2), mv(Direction::RIGHT, 9), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 6),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 6), mv(Direction::DOWN, 3),
    mv(Direction::RIGHT, 5), mv(Direction::UP, 2), mv(Direction::RIGHT, 2)};
const uint8_t R_A5_MOSS[] PROGMEM = {
    mv(Direction::RIGHT, 3), mv(Direction::UP, 1), mv(Direction::RIGHT, 9),
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 12), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 4), mv(Direction::RIGHT, 5),
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 5)};
const uint8_t R_MOSS_BOSS[] PROGMEM = {
    mv(Direction::UP, 2), mv(Direction::LEFT, 4), mv(Direction::UP, 2),
    mv(Direction::LEFT, 5), mv(Direction::UP, 3), mv(Direction::LEFT, 9),
    mv(Direction::UP, 4), mv(Direction::LEFT, 15), mv(Direction::LEFT, 1),
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 2)};
const uint8_t R_BOSS_MOSS[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::UP, 3), mv(Direction::RIGHT, 9),
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 12), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 4), mv(Direction::RIGHT, 5),
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 5)};
// A6 entry (150,41) to the Crystal captain face (139,50), then the Cliff Walk
// tunnel to the A6->A7 arrow (137,80).
const uint8_t R_A6_ENTRY_T29[] PROGMEM = {
    mv(Direction::DOWN, 6), mv(Direction::LEFT, 3), mv(Direction::DOWN, 2),
    mv(Direction::LEFT, 7)};
const uint8_t R_C_BOSS_TUNNEL[] PROGMEM = {
    mv(Direction::RIGHT, 5), mv(Direction::DOWN, 5), mv(Direction::RIGHT, 1),
    mv(Direction::DOWN, 2)};
const uint8_t R_C_TUNNEL_CROSS[] PROGMEM = {
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 7), mv(Direction::DOWN, 4),
    mv(Direction::LEFT, 3), mv(Direction::DOWN, 5), mv(Direction::LEFT, 6),
    mv(Direction::DOWN, 8), mv(Direction::RIGHT, 2), mv(Direction::DOWN, 3),
    mv(Direction::LEFT, 9)};
const uint8_t R_C_CROSS_BOSS[] PROGMEM = {
    mv(Direction::RIGHT, 4), mv(Direction::UP, 1), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 7), mv(Direction::LEFT, 2), mv(Direction::UP, 5),
    mv(Direction::RIGHT, 4), mv(Direction::UP, 5), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 3), mv(Direction::LEFT, 6), mv(Direction::UP, 2),
    mv(Direction::LEFT, 1), mv(Direction::UP, 8), mv(Direction::LEFT, 6)};
// A7 Fossil Grotto routes derived from the packed collision map.
const uint8_t R_A7_REST[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::UP, 5)};
const uint8_t R_A7_FISH[] PROGMEM = {
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 2), mv(Direction::LEFT, 1),
    mv(Direction::DOWN, 3), mv(Direction::LEFT, 4)};
const uint8_t R_A7_FOSSIL[] PROGMEM = {
    mv(Direction::LEFT, 5), mv(Direction::UP, 1), mv(Direction::LEFT, 2),
    mv(Direction::UP, 2)};
const uint8_t R_A7_BOSS[] PROGMEM = {
    mv(Direction::LEFT, 1), mv(Direction::UP, 4)};
const uint8_t R_A7_BOX[] PROGMEM = {
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 2), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 3), mv(Direction::DOWN, 2), mv(Direction::RIGHT, 8),
    mv(Direction::UP, 5)};
const uint8_t R_A7_WILD[] PROGMEM = {
    mv(Direction::DOWN, 2), mv(Direction::LEFT, 1), mv(Direction::DOWN, 3),
    mv(Direction::LEFT, 7), mv(Direction::UP, 2)};

// Unique authored interaction coordinates inside the twelve A7 map chunks.
// Any A8 crossing link would compile into an additional stand/face record.
const uint16_t A7_SCRIPTS[16] PROGMEM = {
    at(117, 72), at(130, 74), at(131, 74), at(132, 74),
    at(118, 76), at(125, 79), at(112, 80), at(135, 80),
    at(126, 70), at(113, 73), at(116, 74), at(112, 73), at(114, 74), at(124, 69),
    at(129, 71), at(119, 80)};

void setButtons(uint8_t current, uint8_t previous) {
    arduboy.currentButtonState = current;
    arduboy.previousButtonState = previous;
}

bool worldFrame(uint8_t held, uint8_t edge) {
    setButtons(static_cast<uint8_t>(held | edge), held);
    WorldEngine::runMap(worldState());
    setButtons(0, 0);
    return gameState.state == GameState_t::WORLD;
}

void menuEdge(uint8_t button) { worldFrame(0, button); }
bool pressA() { return worldFrame(0, A_BUTTON); }

uint8_t directionButton(Direction direction) {
    switch (direction) {
    case Direction::LEFT: return LEFT_BUTTON;
    case Direction::RIGHT: return RIGHT_BUTTON;
    case Direction::UP: return UP_BUTTON;
    case Direction::DOWN: return DOWN_BUTTON;
    }
    return 0;
}

void face(Direction direction) {
    WorldEngine::inputFromButtons(worldState(), 0);
    worldState().motion.directionAndFlags = static_cast<uint8_t>(
        (worldState().motion.directionAndFlags & ~0x03) |
        static_cast<uint8_t>(direction));
}

bool walk(Direction direction, uint8_t tiles) {
    for (uint8_t tile = 0; tile < tiles; ++tile) {
        if (gameState.state != GameState_t::WORLD) return false;
        drawMapFast(worldState());
        const uint16_t start = gameState.playerLocation;
        const uint8_t button = directionButton(direction);
        for (uint8_t frame = 0; frame < 16; ++frame) {
            WorldEngine::inputFromButtons(worldState(), button);
            WorldEngine::moveChar(worldState());
            if (gameState.state != GameState_t::WORLD) return false;
        }
        if (gameState.playerLocation == start) return false;
    }
    return true;
}

bool walkRoute(const uint8_t *route, uint8_t count) {
    for (uint8_t i = 0; i < count; ++i) {
        const uint8_t step = pgm_read_byte(route + i);
        rngSeed(MISS_SEED);
        if (!walk(static_cast<Direction>(step >> 4), step & 0x0F))
            return false;
    }
    return true;
}
#define ROUTE(a) a, static_cast<uint8_t>(sizeof(a))

bool enterClub(uint8_t captainX);
bool leaveClub(uint8_t doorX, uint8_t returnY);

bool enterTrainer(uint8_t id, uint8_t species, uint8_t level) {
    const uint8_t x = id == 92 ? 20 : id == 88 ? 36 : id == 38 ? 52 :
                      id == 15 ? 68 : id == 49 ? 84 : id == 10 ? 100 :
                      id == 31 ? 116 : 0;
    return (!x || enterClub(x)) && greetTrainer<pressA>() &&
           battleSession().isActive() &&
           battleSession().state().trainer &&
           battleSession().state().trainerId == id &&
           battleSession().state().active[1].id == species &&
           battleSession().state().active[1].level == level;
}

void winTrainer(uint8_t id, uint8_t level) {
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, id, level});
    worldFrame(0, 0);
}

void eraseSaves() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < 2; ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
}

bool menuSave() {
    menuEdge(B_BUTTON);
    menuEdge(DOWN_BUTTON);
    menuEdge(DOWN_BUTTON);
    menuEdge(DOWN_BUTTON); // Party, Bag, Compendium, Save
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON); // Confirm the checkpoint.
    if (gameState.state != GameState_t::SAVING) return false;
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::SAVING; ++frame) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    return gameState.state == GameState_t::WORLD;
}

bool rebootLoad() {
    LureStation::reset();
    LureStation::close();
    player = Player();
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    dialogMenu.clear();
    LureZone::clear();
    LureZone::closePicker();
    item::setHeldLure(LureStation::LURE_NONE);
    gameState.playerLocation = 0;
    gameState.state = GameState_t::WORLD;
    if (!SaveController::load()) return false;
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    return true;
}

bool dialogTextHasPrefix(const char *prefix) {
    if (!dialogMenu.peek()) return false;
    const uint16_t index = dialogMenu.pageIndex[0];
    uint8_t bytes[2];
    FX::readDataBytes(raw_map_text, bytes, 2);
    const uint16_t count = static_cast<uint16_t>(bytes[0]) |
                           (static_cast<uint16_t>(bytes[1]) << 8);
    if (index >= count) return false;
    FX::readDataBytes(raw_map_text + 2 + static_cast<uint24_t>(2) * index,
                      bytes, 2);
    const uint16_t offset = static_cast<uint16_t>(bytes[0]) |
                            (static_cast<uint16_t>(bytes[1]) << 8);
    const uint24_t lengthAddress =
        raw_map_text + 2 + static_cast<uint24_t>(2) * count + offset;
    FX::readDataBytes(lengthAddress, bytes, 2);
    const uint16_t length = static_cast<uint16_t>(bytes[0]) |
                            (static_cast<uint16_t>(bytes[1]) << 8);
    const uint8_t want = static_cast<uint8_t>(strlen(prefix));
    if (length < want) return false;
    uint8_t buf[18];
    FX::readDataBytes(lengthAddress + 2, buf, want);
    return memcmp(buf, prefix, want) == 0;
}

uint8_t lureCount(uint8_t id) {
    return item::inventoryCount(player.inventory, item::ItemKind::Lure, id);
}

uint8_t occupiedRecords() {
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record = {};
        if (storeRead(slot, record) && record.id != 255) ++count;
    }
    return count;
}

bool allRegions() {
    return gameState.flags[0] == 0xFB && gameState.flags[1] == 0x07 &&
           gameState.flags[2] == 0x30;
}

bool keepFieldOffer(uint8_t lure) {
    return pressA() && LureZone::pickerOpen() && LureZone::pickerCount() == 1 &&
           pressA() && LureStation::page() == LureStation::Page::Reveal &&
           item::heldLure() == lure &&
           pressA() && LureStation::page() == LureStation::Page::Choice &&
           pressA() && LureStation::page() == LureStation::Page::Confirm &&
           pressA() && !LureStation::active() && LureStation::openOverlay() &&
           pressA() && dialogMenu.peek() && pressA() && !dialogMenu.peek();
}

// Production packed FieldSources row membership plus stored-record fields.
bool recordBelongs(uint8_t slot, uint8_t row, uint8_t level) {
    StoreRecord record = {};
    if (!storeRead(slot, record)) return false;
    uint8_t rowBytes[12];
    FX::readDataBytes(FieldSources::fieldSourceTables +
                          static_cast<uint16_t>(row) * 12u,
                      rowBytes, sizeof(rowBytes));
    bool inRow = false;
    for (uint8_t i = 0; i < 10; ++i)
        if (record.id == rowBytes[i]) {
            inRow = true;
            break;
        }
    return inRow && record.exp == levelExpThreshold(level) &&
           record.attackMask == readCreatureMask(record.id) &&
           record.hpEncoded == 0 &&
           (record.reserved[0] | record.reserved[1] |
            record.reserved[2]) == 0;
}

// A8 is undecided: every in-bounds A7 script record must match one of the
// fourteen authored local/link coordinates, so no A8 crossing trigger exists.
bool a7ScriptsOnlyExpected() {
    uint16_t mask = 0;
    for (uint8_t row = 17; row <= 20; ++row) {
        for (uint8_t col = 14; col <= 16; ++col) {
            const uint16_t chunk = static_cast<uint16_t>(row * 32 + col);
            const uint24_t base = Chunk::scriptSlotAddr(scripts, chunk);
            uint8_t offset = 0;
            while (offset < Chunk::SCRIPT_SLOT_BYTES) {
                uint8_t hdr[4];
                FX::readDataBytes(base + offset, hdr, 4);
                if (hdr[0] == 0) break;
                const uint16_t coord = at(hdr[1], hdr[2]);
                bool known = false;
                for (uint8_t i = 0; i < 16; ++i) {
                    if (coord == pgm_read_word(&A7_SCRIPTS[i])) {
                        mask |= static_cast<uint16_t>(1u << i);
                        known = true;
                        break;
                    }
                }
                if (!known) return false;
                offset = static_cast<uint8_t>(offset + 4 + hdr[3]);
            }
        }
    }
    return mask == 0xFFFF;
}

#include "journey_routes.hpp"

inline void test_fossil_journey(FxTest &test) {
    bool ok = true;

    // --- clean boot, ordinary A1-A6 gate flags -----------------------------
    eraseSaves();
    const bool restored = SaveController::load();
    ok = !restored;
    SaveController::applyWorldStart(restored);
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    item::setBattleInventory(&player.inventory);
    SaveController::seedEmptyParty();
    WorldEngine::fireStart();
    ok &= WorldEngine::location() == at(78, 76) &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          !player.party[0].occupied() && dialogMenu.peek();
    JOURNEY_CHECK(ok); // boot
    pressA();

    ok = walk(Direction::RIGHT, 3) && WorldEngine::location() == at(81, 76);
    face(Direction::DOWN);
    ok &= pressA() && dialogMenu.peek() &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 2) == 1 &&
          getFlagById(gameState, flag_gift);
    pressA();
    pressA();
    pressA();
    pressA();
    ok &= !dialogMenu.peek();
    JOURNEY_CHECK(ok); // gift

    ok = walk(Direction::LEFT, 3) && walk(Direction::UP, 2) &&
         WorldEngine::location() == at(78, 74);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !player.party[0].occupied();
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    ok &= !LureZone::pickerOpen() &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          getFlagById(gameState, flag_started) && player.party[0].occupied() &&
          static_cast<uint8_t>(player.party[0].id) == 0 &&
          player.party[0].level == 3 && dialogMenu.peek();
    pressA();
    pressA();
    ok &= !dialogMenu.peek();
    JOURNEY_CHECK(ok); // starter

    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TRAIL)) && WorldEngine::location() == at(44, 74);
    face(Direction::UP);
    ok &= enterTrainer(92, 10, 4);
    winTrainer(92, 8);
    ok &= getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_shellstone_complete);
    pressA();
    ok &= leaveClub(44, 74);
    JOURNEY_CHECK(ok); // t24

    // The cape pier serves Market City only after its captain.
    ok = followJourney(MARKET_LOCK) && gameState.playerLocation == at(83, 80) &&
         !getFlagById(gameState, flag_market_complete) && pressA() &&
         gameState.playerLocation == at(83, 80) && dialogMenu.peek() &&
         pressA() && !dialogMenu.peek() && followJourney(BACK_TO_BAY) &&
         gameState.playerLocation == at(38, 74);
    JOURNEY_CHECK(ok); // Market locked

    // --- A2-A5 ordinary progression: captains 25, 26, 27, 28 ----------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_BAY_NEAR)) &&
         WorldEngine::location() == at(36, 81);
    JOURNEY_CHECK(completeObjective(36, flag_signal_bell, BELL_WALK)); // Signal bell
    face(Direction::DOWN);
    ok &= enterTrainer(88, 43, 8);
    winTrainer(88, 13);
    ok &= getFlagById(gameState, flag_shellstone_complete) &&
          !getFlagById(gameState, flag_huskfield_complete);
    pressA();
    ok &= leaveClub(36, 81);
    ok &= walkRoute(ROUTE(R_BAY_OUT)) &&
          WorldEngine::location() == at(28, 37) &&
          pressA() && WorldEngine::location() == at(28, 34);
    JOURNEY_CHECK(ok); // t25

    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_HUSK_FORKS)) &&
         WorldEngine::location() == at(62, 30);
    rngSeed(MISS_SEED);
    ok &= followJourney(FORKS_LOCK) && gameState.playerLocation == at(52, 35) &&
          !getFlagById(gameState, flag_fossil_complete) && pressA() &&
          dialogMenu.peek() && gameState.playerLocation == at(52, 35) &&
          pressA() && !dialogMenu.peek() && followJourney(FORKS_RETURN) &&
          gameState.playerLocation == at(62, 30);
    JOURNEY_CHECK(ok); // Grotto locked
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_FORKS_BOSS26)) &&
          WorldEngine::location() == at(32, 26);
    face(Direction::LEFT);
    ok &= enterTrainer(38, 9, 10);
    winTrainer(38, 15);
    ok &= getFlagById(gameState, flag_huskfield_complete) &&
          !getFlagById(gameState, flag_dewcap_complete);
    pressA();
    ok &= leaveClub(32, 26);
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_BOSS26_FORKS)) &&
          WorldEngine::location() == at(62, 30) &&
          pressA() && WorldEngine::location() == at(65, 30);
    JOURNEY_CHECK(ok); // t26

    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_DEW_WOODS)) &&
         WorldEngine::location() == at(110, 28);
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_WOODS_BOSS)) &&
          WorldEngine::location() == at(69, 30);
    JOURNEY_CHECK(completeObjective(68, flag_heartseed, HEARTSEED_WALK)); // Heartseed
    face(Direction::LEFT);
    ok &= enterTrainer(15, 35, 12);
    winTrainer(15, 17);
    ok &= getFlagById(gameState, flag_dewcap_complete) &&
          !getFlagById(gameState, flag_market_complete);
    pressA();
    ok &= leaveClub(69, 30);
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_BOSS_WOODS)) &&
          WorldEngine::location() == at(110, 28) &&
          pressA() && WorldEngine::location() == at(113, 28);
    JOURNEY_CHECK(ok); // t27

    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_A5_MOSS)) &&
         WorldEngine::location() == at(150, 38);
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_MOSS_BOSS)) &&
          WorldEngine::location() == at(118, 30);
    face(Direction::RIGHT);
    ok &= enterTrainer(49, 55, 14);
    winTrainer(49, 19);
    ok &= getFlagById(gameState, flag_market_complete) &&
          !getFlagById(gameState, flag_crystal_complete);
    pressA();
    ok &= leaveClub(118, 30);
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_BOSS_MOSS)) &&
          WorldEngine::location() == at(150, 38) &&
          pressA() && WorldEngine::location() == at(150, 41) &&
          !getFlagById(gameState, flag_crystal_complete);
    JOURNEY_CHECK(ok); // t28+A6

    // --- A6 approach to locked Cliff Walk crossing at (137,80) --------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_A6_ENTRY_T29)) &&
         WorldEngine::location() == at(140, 49);
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_C_BOSS_TUNNEL)) &&
          WorldEngine::location() == at(146, 56) &&
          walkRoute(ROUTE(R_C_TUNNEL_CROSS)) &&
          WorldEngine::location() == at(137, 80);
    ok &= pressA() && WorldEngine::location() == at(137, 80) &&
          dialogMenu.peek() && !getFlagById(gameState, flag_crystal_complete);
    pressA();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_C_CROSS_BOSS)) &&
          WorldEngine::location() == at(140, 49);
    JOURNEY_CHECK(ok); // cliff<>

    // --- captain 29 row 29 victory once, then unlocked A7 entry ------------
    face(Direction::RIGHT);
    ok = enterTrainer(10, 49, 18);
    winTrainer(10, 21);
    ok &= getFlagById(gameState, flag_crystal_complete) &&
          WorldEngine::location() == at(100, 10);
    pressA();
    ok &= leaveClub(140, 49);
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_C_BOSS_TUNNEL)) &&
          WorldEngine::location() == at(146, 56) &&
          walkRoute(ROUTE(R_C_TUNNEL_CROSS)) &&
          WorldEngine::location() == at(137, 80) &&
          pressA() && WorldEngine::location() == at(134, 80) &&
          getFlagById(gameState, flag_crystal_complete);
    JOURNEY_CHECK(ok); // t29+A7>>

    // --- ungated return (135,80)->(138,80), sealed A8 boundary --------------
    ok = walk(Direction::RIGHT, 1) &&
         WorldEngine::location() == at(135, 80) &&
         pressA() && WorldEngine::location() == at(138, 80) &&
         !getFlagById(gameState, flag_fossil_complete);
    ok &= walk(Direction::LEFT, 1) &&
          WorldEngine::location() == at(137, 80) &&
          pressA() && WorldEngine::location() == at(134, 80);
    ok &= a7ScriptsOnlyExpected();
    JOURNEY_CHECK(ok); // return+A8

    // --- A7 local rest and clue sign ----------------------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_A7_REST)) &&
         WorldEngine::location() == at(132, 75);
    player.creatureHPs[0] = 1;
    face(Direction::UP);
    ok &= pressA() && player.creatureHPs[0] == player.party[0].hp &&
          dialogMenu.peek();
    pressA();
    ok &= walk(Direction::LEFT, 1) &&
          WorldEngine::location() == at(131, 75);
    face(Direction::UP);
    ok &= pressA() && dialogMenu.peek();
    pressA();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, ITEM5, 2);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, TOOTH, 1);
    JOURNEY_CHECK(ok); // rest/sign and both field baits

    // --- lake fishing (source 2) and ammonite bed (source 3) --------
    // Tool acquisition and refusals are exercised in the packed VM suite.
    setFlagById(gameState, flag_zzz_tools_rod);
    setFlagById(gameState, flag_zzz_tools_brush);
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_A7_FISH)) &&
         WorldEngine::location() == at(125, 80);
    face(Direction::UP);
    ok &= keepFieldOffer(ITEM5) && lureCount(ITEM5) == 1 &&
          lureCount(TOOTH) == 1 && lureCount(ITEM2) == 0 &&
          occupiedRecords() == 2 && recordBelongs(1, 3, 14);
    JOURNEY_CHECK(ok); // lake fish

    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_A7_FOSSIL)) &&
         WorldEngine::location() == at(118, 77);
    face(Direction::UP);
    ok &= keepFieldOffer(TOOTH) && lureCount(ITEM5) == 1 &&
          lureCount(TOOTH) == 0 && lureCount(ITEM2) == 0 &&
          occupiedRecords() == 3 && recordBelongs(2, 5, 14);
    JOURNEY_CHECK(ok); // ammonite

    // --- dry wild patch battle and production GATHER ------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_A7_BOSS)) &&
         WorldEngine::location() == at(117, 73);
    rngSeed(HIT_SEED);
    walk(Direction::RIGHT, 1);
    const battle::BattleState &wild = battleSession().state();
    ok &= gameState.state == GameState_t::BATTLE &&
          WorldEngine::location() == at(118, 73) &&
          battleSession().isActive() && !wild.trainer && wild.gatherable &&
          wild.active[1].id == 59 && wild.active[1].level == 14 &&
          wild.gather.drawItem == ITEM2 && wild.gather.drawChance == 50;
    rngSeed(HIT_SEED);
    ok &= battleSession().submitIntent({MenuIntentKind::Gather, 0}) &&
          battleSession().state().drawn == 1 && lureCount(ITEM2) == 1;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    ok &= walk(Direction::LEFT, 1) &&
          WorldEngine::location() == at(117, 73);
    JOURNEY_CHECK(ok); // wild/gather

    // --- captain row 30 victory once, repeat and current completion message -
    JOURNEY_CHECK(completeObjective(116, flag_reliquary_complete, ORRERY_WALK)); // Orrery
    face(Direction::UP);
    ok = enterTrainer(31, 58, 21);
    winTrainer(31, 23);
    ok &= getFlagById(gameState, flag_fossil_complete) && allRegions() &&
          WorldEngine::location() == at(116, 10) && dialogMenu.peek() &&
          dialogTextHasPrefix("Journey complete");
    pressA();
    ok &= dialogTextHasPrefix("Ships find home.");
    pressA();
    ok &= leaveClub(117, 73);
    // Trail and the six regional captains are now cleared, so
    // the revisit enters the grotto rematch (row 99) instead
    // of the cleared reply; win it, then the cleared reply shows.
    ok &= enterClub(116);
    face(Direction::UP);
    ok &= enterTrainer(99, 59, 23);
    winTrainer(99, 24);
    ok &= WorldEngine::location() == at(116, 10) &&
          getFlagById(gameState, flag_fossil_complete);
    face(Direction::UP);
    ok &= pressA() && WorldEngine::location() == at(116, 10) &&
          dialogMenu.peek() && dialogTextHasPrefix("Grotto cleared") &&
          getFlagById(gameState, flag_fossil_complete);
    pressA();
    ok &= !dialogMenu.peek();
    ok &= leaveClub(117, 73);
    JOURNEY_CHECK(ok); // t30+rep

    // --- station 6 immediate Reveal [44,84,42] ------------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_A7_BOX)) &&
         WorldEngine::location() == at(130, 75);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !LureStation::active();
    menuEdge(DOWN_BUTTON); // Gathered lure 2 sorts before the Water lure 5.
    menuEdge(A_BUTTON);
    ok &= !LureZone::pickerOpen() && LureStation::active() &&
          LureStation::activeSite() == STATION6 &&
          LureStation::activeLure() == ITEM5 &&
          LureStation::boxFrameForSite(STATION6) == 4 &&
          item::heldLure() == ITEM5 && lureCount(ITEM5) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        ITEM5) == 0;
    ok &= WorldEngine::location() == at(130, 75) &&
          static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Reveal);
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok &= static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Reveal) &&
          s0 == 44 && s1 == 84 && s2 == 42 &&
          n0 != 0 && n1 != 0 && n2 != 0;
    menuEdge(B_BUTTON);
    ok &= !LureStation::openOverlay() && !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE && lureCount(ITEM5) == 1;
    JOURNEY_CHECK(ok); // B cancels and returns the lure

    // --- explicit SAVE on the far side and reload ---------------------------
    const uint8_t savedHP = static_cast<uint8_t>(player.party[0].hp - 7);
    player.creatureHPs[0] = savedHP;
    player.coins = 37;
    ok = menuSave();
    SaveFile &snap = saveState;
    uint8_t wire[80] = {};
    ok &= saveFileLoad(snap);
    saveFileEncode(snap, 0, wire, 80);
    ok &= snap.playerLocation == at(130, 75) &&
          snap.flags[0] == 0xFB && snap.flags[1] == 0x07 &&
          snap.coins == 37 &&
          wire[0] == 130 && wire[1] == 75 &&
          wire[2] == 0xFB && wire[3] == 0x07 && wire[4] == 0x30 &&
          wire[24] == 0 && wire[25] == 0 && wire[29] == savedHP &&
          wire[43 + ITEM5] == 1 &&
          wire[43 + ITEM2] == 1 && wire[79] == 37;
    JOURNEY_CHECK(ok); // save
    ok = rebootLoad();
    StoreRecord lead = {};
    ok &= WorldEngine::location() == at(130, 75) && allRegions() &&
          player.party[0].occupied() && player.party[0].id == 0 &&
          player.party[0].level == 3 && player.creatureHPs[0] == savedHP &&
          player.coins == 37 && lureCount(ITEM5) == 1 &&
          lureCount(ITEM2) == 1 && item::heldLure() == LureStation::LURE_NONE &&
          !LureStation::active() &&
          static_cast<uint8_t>(LureStation::phase(STATION6)) ==
              static_cast<uint8_t>(LureStation::Phase::Empty) &&
          LureStation::boxFrameForSite(STATION6) == 4 &&
          occupiedRecords() == 3 &&
          recordBelongs(1, 3, 14) && recordBelongs(2, 5, 14) &&
          storeRead(storePartySlot(0), lead) && lead.id == 0;
    JOURNEY_CHECK(ok); // reload restores inventory with no active visit

    // --- defeat recovery to Starter Town (78,76) ----------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_A7_WILD)) &&
         WorldEngine::location() == at(122, 78);
    rngSeed(HIT_SEED);
    walk(Direction::UP, 1);
    const battle::BattleState &recover = battleSession().state();
    const uint8_t foeId = recover.active[1].id;
    const uint8_t foeLevel = recover.active[1].level;
    ok &= gameState.state == GameState_t::BATTLE &&
          WorldEngine::location() == at(122, 77) &&
          battleSession().isActive() && !recover.trainer &&
          recover.gatherable && foeId == 59 && foeLevel == 14;
    player.creatureHPs[0] = 1;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, foeId, foeLevel});
    worldFrame(0, 0);
    ok &= gameState.state == GameState_t::WORLD &&
          WorldEngine::location() == at(78, 76) && dialogMenu.peek() &&
          player.creatureHPs[0] == player.party[0].hp && allRegions() &&
          player.coins == 37 && lureCount(ITEM5) == 1 &&
          lureCount(ITEM2) == 1 && item::heldLure() == LureStation::LURE_NONE &&
          !LureStation::active() &&
          LureStation::boxFrameForSite(STATION6) == 4 &&
          occupiedRecords() == 3;
    pressA();
    ok &= !dialogMenu.peek();
    JOURNEY_CHECK(ok); // defeat

    // --- intact earlier A1 guide after recovery -----------------------------
    ok = walk(Direction::RIGHT, 3) &&
         WorldEngine::location() == at(81, 76);
    face(Direction::DOWN);
    ok &= pressA() && dialogMenu.peek() &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM2) == 1 &&
          WorldEngine::location() == at(81, 76) &&
          getFlagById(gameState, flag_started);
    pressA();
    pressA();
    pressA();
    ok &= !dialogMenu.peek();
    JOURNEY_CHECK(ok); // A1 intact

    // Visit the western islands, then sail from River Forks to Grotto and back.
    ok = followJourney(GROTTO_REVISIT) && gameState.playerLocation == at(113, 80) &&
         walk(Direction::LEFT, 1) && gameState.playerLocation == at(112, 80) &&
         pressA() && gameState.playerLocation == at(52, 34) && allRegions() &&
         !LureStation::active() &&
         item::heldLure() == LureStation::LURE_NONE;
    JOURNEY_CHECK(ok); // Grotto return

    JOURNEY_CHECK(followJourney(REEF_RETURN) && allRegions());

    test.report(F("test_fossil_journey"));
}

#undef ROUTE

} // namespace fossil_journey_detail
