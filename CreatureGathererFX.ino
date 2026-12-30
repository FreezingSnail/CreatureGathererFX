#include "src/common.hpp"
#include "src/lib/random.hpp"
#include "src/globals.hpp"

#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/battle/BattleScene.hpp"
#include "src/engine/arena/ArenaDemo.hpp"
#include "src/engine/arena/ArenaShipping.hpp"
#include "src/engine/game/Gamestate.hpp"
#include "src/engine/menu/MenuNav.hpp"
#include "src/engine/menu/MenuV2.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/engine/world/Event.hpp"
#include "src/engine/world/World.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/FieldSource.hpp"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/fxdata.h"
#include "src/audio/Audio.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/Journal.hpp"
#include "src/player/Player.hpp"
#include "src/engine/draw.h"
#include "src/vm/ScriptVm.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/engine/world/RegionCue.hpp"
// The generated authored presets are shared by the demo bootstraps and the
// ordinary new-game start, so the header is always present.
#include "src/engine/battle/BattlePresets.hpp"

#if defined(CGFX_ARENA_DEMO) && (defined(CGFX_TRAINER_DEMO) || defined(CGFX_WILD_DEMO))
#error "CGFX_ARENA_DEMO cannot be combined with another demo bootstrap"
#endif
#ifdef CGFX_BATTLE_PRESENTATION_SPIKE
#include "tst/fxdatatest/battlepresentation_fixture.hpp"
#endif
#if defined(CGFX_SHIPPING_NO_USB)
#include <avr/power.h>
#endif

// #include <HardwareSerial.h>

decltype(arduboy) arduboy;

GameState gameState;
ModeState modeState;
Player player = Player();


#if CGFX_DIALOG_QUEUE_ENABLED
DialogMenu dialogMenu;
#endif
ScriptVm vm;
uint8_t *buffer;
#ifdef CGFX_DUNGEON_DEMO
#include "src/engine/world/DungeonPlay.hpp"
#endif

// Arduboy2's ARDUBOY_NO_USB entry point removes USB attach and serialEventRun,
// but this installed mainNoUSB() omits initVariant(). This shipping entry point
// keeps the core's full startup order and its DOWN-at-bootloader recovery path.
#if defined(CGFX_SHIPPING_NO_USB)
void initVariant() __attribute__((weak));
int main(void) __attribute__((OS_main));
int main(void) {
    UDCON = _BV(DETACH);
    UDIEN = 0;
    UDINT = 0;
    USBCON = _BV(FRZCLK);
    UHWCON = 0;
    power_usb_disable();

    init();
    if (initVariant != nullptr) {
        initVariant();
    }

    bitSet(DOWN_BUTTON_PORT, DOWN_BUTTON_BIT);
    bitClear(DOWN_BUTTON_DDR, DOWN_BUTTON_BIT);
    Arduboy2Core::delayShort(10);
    if (bitRead(DOWN_BUTTON_PORTIN, DOWN_BUTTON_BIT) == 0) {
        Arduboy2Core::exitToBootloader();
    }

    setup();
    for (;;) {
        loop();
    }
}
#endif

#ifdef CGFX_LURE_WEDGE
// Playtest seeding: stock the world inventory so the box picker offers a spread
// of lure types and tiers immediately. Wiped/replaced when Player item
// ownership lands in CreatureGathererFX-jp8.5.13.
static void seedLureWedge() {
    item::Inventory &inv = LureZone::inventory();
    item::inventoryAdd(inv, item::ItemKind::Lure, item::lureId(0, 0), 3);
    item::inventoryAdd(inv, item::ItemKind::Lure, item::lureId(1, 1), 2);
    item::inventoryAdd(inv, item::ItemKind::Lure, item::lureId(2, 2), 1);
    item::inventoryAdd(inv, item::ItemKind::Lure, item::lureId(3, 0), 2);
}
#endif

void setup() {
    // Serial.begin(9600);
    //  arduboy.begin();
    //  arduboy.setFrameRate(45);
    arduboy.boot();
    arduboy.setFrameRate(52);
    rngSeed(static_cast<uint16_t>(Arduboy2Core::generateRandomSeed()));
    //  plants.tick();

    FX::begin(FX_DATA_PAGE, FX_SAVE_PAGE);
    FX::setCursorRange(0, 32767);
#ifdef CGFX_DUNGEON_DEMO
    DungeonDemo::boot();
    return;
#endif
#ifdef CGFX_BATTLE_PRESENTATION_SPIKE
    battle_presentation_fixture::shippingSpike();
#endif
#ifdef CGFX_TRAINER_DEMO
    gameState.playerLocation = static_cast<uint16_t>(3) |
                               (static_cast<uint16_t>(2) << 8);
#if defined(CGFX_TRAINER_DEMO_UTILITY)
    battle::applyPlayerPreset(player, BattlePresets::utility);
    const BattlePresets::Preset preset =
        BattlePresets::copyPreset(BattlePresets::utility);
#elif defined(CGFX_TRAINER_DEMO_EXPANSION)
    battle::applyPlayerPreset(player, BattlePresets::opening);
    const BattlePresets::Preset preset =
        BattlePresets::copyPreset(BattlePresets::opening);
#elif defined(CGFX_TRAINER_DEMO_SWITCH_DRILL)
    battle::applyPlayerPreset(player, BattlePresets::switch_drill);
    const BattlePresets::Preset preset =
        BattlePresets::copyPreset(BattlePresets::switch_drill);
#else
    battle::applyPlayerPreset(player, BattlePresets::opening);
    const BattlePresets::Preset preset =
        BattlePresets::copyPreset(BattlePresets::opening);
#endif
    dialogMenu.clear();
    enterBattle();
    battleSession().beginTrainer(preset.trainerId);
    gameState.state = GameState_t::BATTLE;
#if CGFX_AUDIO
    // This demo bootstrap returns before the ordinary audio start block.
    // Enter the fight with the combat theme already armed.
    arduboy.audio.on();
    audio::begin();
    audio::playTrack(MusicTrack_Combat);
#endif
    return;
#elif defined(CGFX_ARENA_DEMO)
    arena::boot();
    return;
#else
#ifdef CGFX_LURE_WEDGE
    // The lure playtest boots inside the pocket without touching a user save.
    const bool restored = false;
#elif defined(CGFX_WILD_DEMO)
    // This preset starts in the normal overworld and keeps the demo independent
    // of a user's save. Its first step is the opt-in encounter trigger.
    battle::applyPlayerPreset(player, BattlePresets::opening);
    gameState.playerLocation = static_cast<uint16_t>(3) |
                               (static_cast<uint16_t>(2) << 8);
    const bool restored = false;
#else
    const bool restored = SaveController::load();
#endif
    SaveController::applyWorldStart(restored);
    enterBattle();
    exitBattle();

    gameState.state = GameState_t::WORLD;
#ifdef CGFX_LURE_WEDGE
    gameState.playerLocation = static_cast<uint16_t>(12) |
                               (static_cast<uint16_t>(4) << 8);
    player.basic();
    seedLureWedge();
    LureZone::showIntro();
#elif !defined(CGFX_WILD_DEMO)
    if (!restored) {
        // Ordinary new game (P11 boot switch): start alone with zero records
        // and an empty bag. The guide's compiled `give_lure` is the first
        // lure source; the box `picker starter` then stores the chosen
        // starter and installs party slot 1. The one Player bag becomes the
        // battle inventory. A valid restore skips this branch and keeps its
        // own party/store/flags.
        item::setBattleInventory(&player.inventory);
        SaveController::seedEmptyParty();
        // Ordinary fresh seeding only (design §4.2 start): fire the
        // authored `on start` cue once for this new campaign. A valid
        // restore skips this branch, defeat recovery and battle return
        // never call it, so the cue cannot replay on load or return.
        WorldEngine::fireStart();
    }
#endif
#endif

#if CGFX_AUDIO
    // Select the region after the saved or new starting position is settled.
    arduboy.audio.on();
    audio::begin();
#endif

    // buffer = arduboy.sBuffer;
}

namespace {
static_assert(LEFT_BUTTON == MENU_NAV_LEFT && RIGHT_BUTTON == MENU_NAV_RIGHT &&
              UP_BUTTON == MENU_NAV_UP && DOWN_BUTTON == MENU_NAV_DOWN &&
              A_BUTTON == MENU_EDGE_A && B_BUTTON == MENU_EDGE_B,
              "menu edge bits must mirror button masks");
uint8_t battleEdgeButtons() {
    return static_cast<uint8_t>(
        arduboy.currentButtonState & ~arduboy.previousButtonState);
}

} // namespace


void run() {
    switch (gameState.state) {
    case GameState_t::BATTLE:
#ifdef CGFX_ARENA_DEMO
        if (BattleFlow::update(battleEdgeButtons(), arena::finishBattle)) return;
#elif defined(CGFX_ARENA_SHIPPING)
        if (arena::shipping::battleActive()) {
            if (BattleFlow::update(battleEdgeButtons(),
                                   arena::shipping::finishBattle)) return;
        } else if (BattleFlow::update(battleEdgeButtons())) return;
#else
        if (BattleFlow::update(battleEdgeButtons())) return;
#endif
        break;
#if defined(CGFX_ARENA_DEMO)
    case GameState_t::ARENA:
        arena::update(battleEdgeButtons());
        return;
#elif defined(CGFX_ARENA_SHIPPING)
    case GameState_t::ARENA:
        arena::shipping::update(battleEdgeButtons());
        return;
#elif defined(FX_READ_COUNTER) || defined(TEST)
    case GameState_t::ARENA:
        arena::update(battleEdgeButtons());
        return;
#endif
    case GameState_t::WORLD:
        WorldEngine::runMap(worldState());
        regionCue.observe(gameState.playerLocation);
        break;
    case GameState_t::SAVING:
        SaveController::advance();
        return;
    }
}

uint8_t render() {
    uint8_t rowsRead = 0;
    // drawScriptText(1);

    switch (gameState.state) {
#if defined(CGFX_ARENA_DEMO)
    case GameState_t::ARENA:
        arena::draw();
        return 0;
#elif defined(CGFX_ARENA_SHIPPING)
    case GameState_t::ARENA:
        arena::shipping::draw();
        return 0;
#elif defined(FX_READ_COUNTER) || defined(TEST)
    case GameState_t::ARENA:
        arena::draw();
        return 0;
#endif
    case GameState_t::BATTLE: {
        battle::BattleMode &mode = modeState.battle;
        // The duel scene owns the pick row, centre and result footer, all drawn
        // from resident state; the menu paints only its picker/action pages.
        battle::BattleScene::draw(battleSession().state(),
                                  mode.ui.menu.duelCursor(),
                                  battleSession().duelResultTick(),
                                  battleSession().result().flags, battleSession().resultSpecies());
        if (battleSession().state().feedback == 0 && mode.ui.menu.initialized())
            mode.ui.menu.draw();
        break;
    }
    case GameState_t::WORLD:
    {
        // The root menu and its pages fill the screen; draw no world raster or
        // overlay beneath them and report zero metadata reads for this frame.
        if (collectionMenuWorldOpen()) {
            collectionMenuWorldDraw(LureZone::inventory());
            return 0;
        }
        if (WorldEngine::showingOpening() && dialogMenu.peek()) {
            drawMenuFrame(openingScene, 0);
        } else {
            rowsRead = drawMapFast(worldState());
            drawPlayer(worldState());
            regionCue.draw();
            LureZone::drawOverlay();
            LureStation::drawOverlay();
            FieldSource::drawOverlay();
            drawShopMenu();
        }
        break;
    }
    case GameState_t::SAVING:
        SaveController::drawStatus();
        return 0;
    }
    // Battle and world share the dialog queue. drawPopMenu checks peek()
    // before reading a panel, including on the opening frame.
    dialogMenu.drawPopMenu();
    return rowsRead;
}

void loop() {
    if (!arduboy.nextFrame()) return;
#if defined(FX_READ_COUNTER) || defined(DEBUG)
    FxReadCounter::resetFrame();
#endif
    arduboy.pollButtons();
#ifdef CGFX_DUNGEON_DEMO
    DungeonDemo::frame();
    FX::display(CLEAR_BUFFER);
    return;
#endif
    // Reveal alternating strips from opposite edges over sixteen frames.
    // Keep polling so presses during the wipe never reach the action menu.
    extern uint8_t battleCover;
    // Keep polling during the receipt so a press here cannot reach the world.
    static uint8_t receiptFrames;
    if (receiptFrames) {
        --receiptFrames;
        audio::service();
        return;
    }
    const bool advancingSave = gameState.state == GameState_t::SAVING;
    if (!battleCover) run();
    // The opening SAVING render preceded the first erase. The OLED retains
    // that frame without another FX transfer while compaction is active.
    if (advancingSave && gameState.state == GameState_t::SAVING) return;
#if defined(FX_READ_COUNTER) || defined(DEBUG)
    FxReadCounter::markUpdate();
#endif
    uint8_t expectedRenderReads = 0;
    if (advancingSave) {
        // Done includes the final journal erase. FX is now safe to read.
        SaveController::drawStatus();
        receiptFrames = 25; // This frame plus 25 more at 52 Hz.
    } else {
        expectedRenderReads = render();
    }
#if defined(FX_READ_COUNTER) || defined(DEBUG)
    FxReadCounter::renderExact(expectedRenderReads);
    if (!FxReadCounter::framePassed()) {
        for (;;) {}
    }
#endif
    if (battleCover) {
        for (uint8_t *row = arduboy.sBuffer; row < arduboy.sBuffer + 1024; row += 256) {
            memset(row + (128 - battleCover), 0, 2u * battleCover);
        }
        battleCover -= 8;
    }
    FX::display(CLEAR_BUFFER);
#if CGFX_AUDIO
    // Music refill runs after the OLED transaction so its FX fetch never shares
    // SPI with the display, and outside update/render so its reads stay out of
    // the metadata frame budget.
    audio::service();
#endif
}
