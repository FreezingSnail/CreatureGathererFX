#pragma once

#include "test.hpp"
#include "src/FXDataFake.hpp"
#include "../src/GameState.hpp"
#include "../src/engine/world/Chunk.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/item/Inventory.hpp"
#include "../src/item/ItemIds.hpp"
#include "../src/player/Player.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/FlashBackend.hpp"
#include "../src/save/Journal.hpp"
#include "../src/save/SaveController.hpp"
#include "../src/lib/ReadData.hpp"
#include "../src/creature/LevelCurve.hpp"
#include <string.h>

extern GameState gameState;
extern Player player;

// Deposit/decay/expiry state machine for the overworld lure zone. The step
// hook integration (decay through onStep, the 10% roll gate, and chunk-change
// clearing) is covered in step_test.hpp; this suite pins the state machine.
void LureZoneStateTest(TestSuite &suite) {
    Test test(__func__);

    LureZone::clear();
    test.assert(LureZone::active(), false, "cleared zone is inert");
    test.assert(LureZone::tableOffset(), static_cast<uint8_t>(LureZone::INERT_OFFSET),
                "inert zone has no lure table offset");
    test.assert(LureZone::zoneChunk(), static_cast<uint16_t>(LureZone::NO_CHUNK),
                "inert zone owns no chunk");

    test.assert(LureZone::lureId(2, 1), static_cast<uint8_t>(6),
                "lure id packs type and tier");
    test.assert(LureZone::lureType(6), static_cast<uint8_t>(2),
                "lure type is the low two bits");
    test.assert(LureZone::lureTier(6), static_cast<uint8_t>(1),
                "lure tier is the high bits");

    test.assert(LureZone::lureChargeOf(0), static_cast<uint8_t>(16),
                "tier-zero charge forwards the item model");
    test.assert(LureZone::lureChargeOf(1), static_cast<uint8_t>(32),
                "tier-one charge forwards the item model");
    test.assert(LureZone::lureChargeOf(2), static_cast<uint8_t>(64),
                "tier-two charge forwards the item model");

    gameState.playerLocation = 0x0209;
    const uint16_t chunk = Chunk::chunkOfLocation(gameState.playerLocation);
    LureZone::deposit(LureZone::lureId(1, 0));
    test.assert(LureZone::active(), true, "deposit activates the zone");
    test.assert(LureZone::tableOffset(), static_cast<uint8_t>(1),
                "active lure exposes its type");
    test.assert(LureZone::charge(), LureZone::lureChargeOf(0),
                "deposit sets the tier charge");
    test.assert(LureZone::zoneChunk(), chunk, "deposit records the current chunk");

    const uint8_t charge = LureZone::charge();
    for (uint8_t step = 0; step < charge; ++step) LureZone::onStep();
    test.assert(LureZone::charge(), static_cast<uint8_t>(0),
                "steps decay the charge to zero");
    test.assert(LureZone::active(), false, "expiry clears the lure id");
    test.assert(LureZone::tableOffset(), static_cast<uint8_t>(LureZone::INERT_OFFSET),
                "expired lure is inert");

    LureZone::deposit(LureZone::lureId(3, 2));
    test.assert(LureZone::charge(), static_cast<uint8_t>(64),
                "tier-two deposit charge is 64 steps");
    test.assert(LureZone::charge(), LureZone::lureChargeOf(2),
                "tier two charge is longer");
    LureZone::clear();
    test.assert(LureZone::active(), false, "clear drops the lure");
    test.assert(LureZone::charge(), static_cast<uint8_t>(0), "clear zeroes the charge");

    LureZone::deposit(LureZone::lureId(0, 0));
    LureZone::deposit(LureZone::LURE_NONE);
    test.assert(LureZone::active(), false, "none deposit clears the zone");

    // Boot intro card: show -> active -> any fresh edge dismisses -> inactive.
    LureZone::dismissIntro();
    test.assert(LureZone::introActive(), false, "intro starts dismissed");
    LureZone::showIntro();
    test.assert(LureZone::introActive(), true, "show activates the intro");
    LureZone::introInput(0);
    test.assert(LureZone::introActive(), true, "no button leaves the intro up");
    LureZone::introInput(LureZone::PICKER_BTN_B);
    test.assert(LureZone::introActive(), false, "a fresh button edge dismisses the intro");

    suite.addTest(test);
}

// Material picker state machine: lure-only filtering, cursor/window movement,
// consume-then-deposit, feedback, and the non-blocking expiry message.
void LurePickerTest(TestSuite &suite) {
    Test test(__func__);
    item::Inventory &inv = LureZone::inventory();
    item::inventoryClear(inv);
    LureZone::closePicker();
    LureZone::clear();
    gameState.playerLocation = 0x0209;

    LureZone::openPicker();
    test.assert(LureZone::pickerOpen(), true, "open sets the picker");
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(0),
                "empty inventory lists nothing");
    test.assert(LureZone::pickerDeposit(), false, "empty picker refuses a deposit");
    test.assert(LureZone::pickerOpen(), true,
                "a refused deposit leaves the picker open");
    test.assert(LureZone::active(), false, "a refused deposit activates no zone");

    item::inventoryAdd(inv, item::ItemKind::Lure, item::lureId(1, 1), 2);
    item::inventoryAdd(inv, item::ItemKind::Lure, item::lureId(2, 2), 1);
    item::inventoryAdd(inv, item::ItemKind::Consumable, 3, 1);
    LureZone::openPicker();
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(2),
                "list filters out consumables");
    uint8_t id;
    uint8_t parts;
    uint24_t name0;
    uint24_t name1;
    test.assert(LureZone::pickerRow(0, id, parts, name0, name1), true,
                "first row resolves a lure name");
    test.assert(id, item::lureId(1, 1), "rows follow ascending lure id");
    test.assert(parts, static_cast<uint8_t>(2), "lure name has tier then type");
    test.assert(name0 != name1, true, "tier and type addresses differ");

    test.assert(LureZone::pickerDeposit(), true, "A consumes the cursor lure");
    test.assert(item::inventoryCount(inv, item::ItemKind::Lure, item::lureId(1, 1)),
                static_cast<uint8_t>(1), "deposit takes exactly one unit");
    test.assert(LureZone::active(), true, "deposit activates the zone");
    test.assert(LureZone::id(), LureZone::lureId(1, 1),
                "zone keeps the deposited type and tier");
    test.assert(LureZone::charge(), static_cast<uint8_t>(32),
                "tier-one picker spend sets the 32-step charge");
    // Packet .10 close-on-success: the spend closes the picker once (no
    // stay-open feedback state); B on the closed picker is a no-op and a
    // second A cannot spend again.
    test.assert(LureZone::pickerOpen(), false, "a successful spend closes the picker");
    test.assert(LureZone::pickerFeedback(), false,
                "close-on-success leaves no feedback state");
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(2),
                "consumed lure remains while a unit is left");
    test.assert(LureZone::pickerInput(LureZone::PICKER_BTN_A), false,
                "A on the closed picker spends nothing");
    test.assert(item::inventoryCount(inv, item::ItemKind::Lure, item::lureId(1, 1)),
                static_cast<uint8_t>(1), "second A on the closed picker is inert");
    test.assert(LureZone::pickerInput(LureZone::PICKER_BTN_B), false,
                "B/cancel spends nothing and dispatches nothing");

    // Reopen for cursor movement; B then closes without spending.
    LureZone::openPicker();
    LureZone::pickerInput(LureZone::PICKER_BTN_DOWN);
    test.assert(LureZone::pickerCursor(), static_cast<uint8_t>(1),
                "down advances the cursor");
    test.assert(LureZone::pickerFeedback(), false, "movement clears feedback");
    LureZone::pickerInput(LureZone::PICKER_BTN_UP);
    test.assert(LureZone::pickerCursor(), static_cast<uint8_t>(0),
                "up returns the cursor");
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.assert(LureZone::pickerOpen(), false, "B closes the picker");

    // Type/tier translation through the picker: a tier-2 lure deposits
    // as zone type 2 with the 64-step charge, spending exactly one.
    item::inventoryClear(inv);
    LureZone::clear();
    item::inventoryAdd(inv, item::ItemKind::Lure, item::lureId(2, 2), 2);
    LureZone::openPicker();
    test.assert(LureZone::pickerInput(LureZone::PICKER_BTN_A), true,
                "A spends the tier-two lure");
    test.assert(LureZone::pickerOpen(), false, "tier-two spend closes the picker");
    test.assert(item::inventoryCount(inv, item::ItemKind::Lure, item::lureId(2, 2)),
                static_cast<uint8_t>(1), "tier-two spend takes exactly one unit");
    test.assert(LureZone::id(), LureZone::lureId(2, 2),
                "zone keeps the tier-two type and tier");
    test.assert(LureZone::tableOffset(), static_cast<uint8_t>(2),
                "tier-two spend targets the type-2 table");
    test.assert(LureZone::charge(), static_cast<uint8_t>(64),
                "tier-two picker spend sets the 64-step charge");
    LureZone::clear();

    // The picker also exposes up to five rows of a larger list.
    item::inventoryClear(inv);
    for (uint8_t i = 0; i < item::LURE_COUNT; ++i)
        item::inventoryAdd(inv, item::ItemKind::Lure, i, 1);
    LureZone::openPicker();
    test.assert(LureZone::pickerCount(), item::LURE_COUNT,
                "full lure inventory lists every id");
    for (uint8_t i = 0; i < item::LURE_COUNT; ++i)
        LureZone::pickerInput(LureZone::PICKER_BTN_DOWN);
    test.assert(LureZone::pickerCursor(), static_cast<uint8_t>(item::LURE_COUNT - 1),
                "cursor stops at the list end");
    test.assert(LureZone::pickerWindow(),
                static_cast<uint8_t>(item::LURE_COUNT - LureZone::PICKER_ROWS),
                "window follows the end cursor");
    test.assert(LureZone::pickerRow(0, id, parts, name0, name1), true,
                "scrolled window resolves its first row");
    test.assert(id, static_cast<uint8_t>(item::LURE_COUNT - LureZone::PICKER_ROWS),
                "scrolled window starts at the expected id");
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    item::inventoryClear(inv);

    // Expiry toast: the message window decays and expiry announces itself.
    LureZone::showMessage(0x12345, 10, 1);
    test.assert(LureZone::messageActive(), true, "message is active after show");
    LureZone::onStep();
    test.assert(LureZone::messageActive(), false, "message expires after its steps");

    LureZone::clear();
    LureZone::deposit(LureZone::lureId(0, 0));
    const uint8_t charge = LureZone::charge();
    for (uint8_t step = 0; step < charge; ++step) LureZone::onStep();
    test.assert(LureZone::active(), false, "lure expires through the step hook");
    test.assert(LureZone::messageActive(), true, "expiry raises a message");

    suite.addTest(test);
}

// P09 box transaction (host matrix): exactly one lure for one stored
// creature, or byte-exact preservation on any refusal. The host FX fake
// serves the generated offer triples/level; readCreatureMask uses the host
// creature fixtures, so expected masks are read back through the same seam.
void BoxCommitTest(TestSuite &suite) {
    Test test(__func__);
    const uint24_t savedBase = fxDataFake::dataBase;
    uint8_t savedBytes[sizeof(fxDataFake::dataBytes)];
    memcpy(savedBytes, fxDataFake::dataBytes, sizeof(savedBytes));
    fxDataFake::dataBase = Rewards::offerSpecies;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    const uint8_t triples[15] = {0, 3, 6, 9, 0, 6, 6, 3, 9, 0, 13, 9, 3, 14, 9};
    memcpy(fxDataFake::dataBytes, triples, sizeof(triples));
    fxDataFake::dataBytes[15] = 3; // Rewards::offerLevel follows the triples.

    auto freshStore = []() {
        flashFakeReset();
        storeFresh();
        player = Player();
        for (uint8_t i = 0; i < 3; ++i) player.clearSlot(i);
        item::inventoryClear(player.inventory);
        LureZone::boxReset();
        LureZone::clear();
        LureZone::closePicker();
    };
    auto bareSave = []() {
        SaveFile state = {};
        state.playerLocation = 0x1234;
        memset(state.partySlots, 255, 3);
        saveBegin();
        for (uint16_t i = 0; i < 256 && saveInProgress(); ++i)
            saveStepAdvance(state);
    };
    auto controllerSave = []() {
        gameState.state = GameState_t::WORLD;
        SaveController::begin(GameState_t::WORLD);
        for (uint16_t i = 0; i < 256 && saveInProgress(); ++i)
            SaveController::advance();
    };
    auto lureCount = [](uint8_t id) {
        return item::inventoryCount(player.inventory, item::ItemKind::Lure, id);
    };
    auto expectRecord = [&](uint8_t slot, uint8_t id, const char *label) {
        StoreRecord rec = {};
        test.assert(storeRead(slot, rec), true, label);
        test.assert(rec.id, id, label);
        return rec;
    };
    auto asU8 = [](LureZone::BoxResult r) { return static_cast<uint8_t>(r); };

    // Each starter identity (0, 3, 6): stored once, installed in party
    // slot 1 at full HP with the authored mask, exact after reload.
    const uint8_t starters[3] = {0, 3, 6};
    const uint8_t giftLure = item::lureId(0, 1); // item 1, per P00 fixture
    for (uint8_t choice = 0; choice < 3; ++choice) {
        freshStore();
        item::inventoryAdd(player.inventory, item::ItemKind::Lure, giftLure, 1);
        uint8_t slot = 77;
        const LureZone::BoxOffer offer{giftLure, LureZone::BOX_GROUP_STARTER,
                                       choice, starters[choice]};
        test.assert(asU8(LureZone::boxCommit(offer, slot)),
                    asU8(LureZone::BoxResult::Stored), "starter commit stores");
        test.assert(slot, static_cast<uint8_t>(0), "starter stable slot 0");
        test.assert(lureCount(giftLure), static_cast<uint8_t>(0),
                    "starter spends exactly one gift lure");
        const uint8_t fullHP = player.party[0].hp;
        StoreRecord rec = expectRecord(0, starters[choice], "starter record");
        test.assert(rec.exp, levelExpThreshold(3), "starter level-3 exp");
        test.assert(rec.attackMask, readCreatureMask(starters[choice]),
                    "starter authored attack mask");
        test.assert(rec.attackMask != 0, true, "starter mask nonzero");
        test.assert(rec.hpEncoded, static_cast<uint8_t>(0), "starter full HP encoding");
        test.assert(storeInstanceHP(rec), fullHP, "starter instance HP is max");
        test.assert(player.party[0].occupied(), true, "starter occupies party 1");
        test.assert(player.party[0].id, starters[choice], "live starter species");
        test.assert(player.party[0].level, static_cast<uint8_t>(3), "live starter level");
        test.assert(player.creatureHPs[0], fullHP, "live starter HP full");
        test.assert(storePartySlot(0), static_cast<uint8_t>(0), "party names slot 0");
        test.assert(storePartyHP(0), fullHP, "party HP assignment full");
        expectRecord(1, 255, "second starter absent");
        expectRecord(2, 255, "third starter absent");
        controllerSave();
        player = Player();
        test.assert(SaveController::load(), true, "starter checkpoint reloads");
        test.assert(lureCount(giftLure), static_cast<uint8_t>(0),
                    "reloaded bag holds no gift lure");
        test.assert(player.party[0].id, starters[choice], "reloaded starter species");
        test.assert(player.party[0].level, static_cast<uint8_t>(3),
                    "reloaded starter level");
        test.assert(player.creatureHPs[0], fullHP, "reloaded starter HP");
        StoreRecord reloaded = expectRecord(0, starters[choice], "reloaded record");
        test.assert(reloaded.exp, levelExpThreshold(3), "reloaded exp exact");
        test.assert(reloaded.attackMask, readCreatureMask(starters[choice]),
                    "reloaded mask exact");
        test.assert(storePartySlot(0), static_cast<uint8_t>(0), "reloaded party slot");
    }

    // Later duplicate: species 6 already owned as starter; a regular water
    // offer stores a second distinct instance and touches no party slot.
    freshStore();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, giftLure, 1);
    uint8_t slot = 77;
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{giftLure, 0, 2, 6}, slot)),
                asU8(LureZone::BoxResult::Stored), "seed owned species 6");
    bareSave();
    const uint8_t waterLure = item::lureId(1, 0);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 1);
    LureZone::boxReset();
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{waterLure, 2, 0, 6}, slot)),
                asU8(LureZone::BoxResult::Stored), "duplicate species stores");
    test.assert(slot, static_cast<uint8_t>(1), "duplicate owns slot 1");
    test.assert(lureCount(waterLure), static_cast<uint8_t>(0),
                "duplicate spends one water lure");
    expectRecord(1, 6, "duplicate record species");
    test.assert(storePartySlot(0), static_cast<uint8_t>(0), "starter party kept");
    test.assert(storePartySlot(1), static_cast<uint8_t>(255),
                "recruit stays boxed");
    bareSave();
    SaveFile loaded = {};
    test.assert(storeBoot(loaded), true, "duplicate checkpoint boots");
    expectRecord(0, 6, "starter survives duplicate save");
    expectRecord(1, 6, "duplicate survives reload");

    // Missing unit at commit: refuse, nothing changes.
    freshStore();
    slot = 77;
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{waterLure, 2, 0, 6}, slot)),
                asU8(LureZone::BoxResult::NoLure), "missing lure refuses");
    test.assert(slot, static_cast<uint8_t>(255), "missing lure no slot");
    test.assert(lureCount(waterLure), static_cast<uint8_t>(0), "bag unchanged");
    test.assert(journalCount(), static_cast<uint16_t>(0), "no journal write");
    expectRecord(0, 255, "store unchanged on missing lure");

    // Stale preview: wrong species snapshot, and lure/group mismatch.
    freshStore();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 1);
    slot = 77;
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{waterLure, 2, 0, 9}, slot)),
                asU8(LureZone::BoxResult::StaleOffer), "stale species refuses");
    test.assert(lureCount(waterLure), static_cast<uint8_t>(1),
                "stale preview spends nothing");
    test.assert(journalCount(), static_cast<uint16_t>(0), "stale writes nothing");
    expectRecord(0, 255, "stale stores no wrong species");
    // No preview snapshot: the species is re-derived from (group, choice)
    // at commit, so the stored creature is always the actual offer.
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{waterLure, 2, 0, LureZone::BOX_NO_SPECIES},
                    slot)),
                asU8(LureZone::BoxResult::Stored), "derived identity stores");
    test.assert(slot, static_cast<uint8_t>(0), "derived identity slot");
    test.assert(lureCount(waterLure), static_cast<uint8_t>(0),
                "derived identity spends named lure");
    expectRecord(0, 6, "derived identity stores actual species");

    // Second confirmation of the same offer refuses; a fresh preview
    // session (boxReset) may commit the second unit as a new instance.
    freshStore();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 2);
    const LureZone::BoxOffer dupOffer{waterLure, 2, 0, 6};
    test.assert(asU8(LureZone::boxCommit(dupOffer, slot)),
                asU8(LureZone::BoxResult::Stored), "first confirmation stores");
    test.assert(slot, static_cast<uint8_t>(0), "first confirmation slot");
    test.assert(asU8(LureZone::boxCommit(dupOffer, slot)),
                asU8(LureZone::BoxResult::AlreadyStored), "second confirmation refuses");
    test.assert(slot, static_cast<uint8_t>(255), "second confirmation no slot");
    test.assert(lureCount(waterLure), static_cast<uint8_t>(1),
                "second confirmation spends nothing");
    expectRecord(1, 255, "exactly one instance stored");
    LureZone::boxReset();
    test.assert(asU8(LureZone::boxCommit(dupOffer, slot)),
                asU8(LureZone::BoxResult::Stored), "new session stores again");
    test.assert(slot, static_cast<uint8_t>(1), "second instance distinct slot");
    test.assert(lureCount(waterLure), static_cast<uint8_t>(0),
                "new session spends second unit");

    // Invalid indices and starter-without-vacancy refusals preserve state.
    freshStore();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 1);
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{waterLure, 5, 0, 6}, slot)),
                asU8(LureZone::BoxResult::InvalidOffer), "bad group refuses");
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{waterLure, 2, 3, 6}, slot)),
                asU8(LureZone::BoxResult::InvalidOffer), "bad choice refuses");
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{24, 2, 0, 6}, slot)),
                asU8(LureZone::BoxResult::InvalidOffer), "bad lure id refuses");
    test.assert(lureCount(waterLure), static_cast<uint8_t>(1),
                "invalid offers spend nothing");
    test.assert(journalCount(), static_cast<uint16_t>(0), "invalid writes nothing");
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, giftLure, 1);
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{giftLure, 0, 0, 0}, slot)),
                asU8(LureZone::BoxResult::Stored), "vacancy baseline starter");
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, giftLure, 1);
    LureZone::boxReset();
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{giftLure, 0, 1, 3}, slot)),
                asU8(LureZone::BoxResult::NoPartyVacancy),
                "starter without vacancy refuses");
    test.assert(lureCount(giftLure), static_cast<uint8_t>(1),
                "no-vacancy starter unspent");
    expectRecord(1, 255, "no-vacancy stores nothing");

    // 16 pending distinct journal entries: JournalBlocked keeps the lure;
    // after SAVE the same offer retries successfully without a reset.
    freshStore();
    StoreRecord filler = {};
    filler.id = 0; filler.exp = 27; filler.attackMask = 2;
    for (uint8_t i = 0; i < 16; ++i)
        test.assert(storeWrite(i, filler), true, "pending filler write");
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 1);
    const uint16_t pendingCount = journalCount();
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{waterLure, 2, 0, 6}, slot)),
                asU8(LureZone::BoxResult::JournalBlocked), "16 pending blocks");
    test.assert(lureCount(waterLure), static_cast<uint8_t>(1),
                "journal-blocked lure restored");
    test.assert(journalCount(), pendingCount, "journal unchanged when blocked");
    expectRecord(16, 255, "blocked commit stores nothing");
    bareSave();
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{waterLure, 2, 0, 6}, slot)),
                asU8(LureZone::BoxResult::Stored), "retry after SAVE stores");
    test.assert(slot, static_cast<uint8_t>(16), "retry takes next stable slot");
    test.assert(lureCount(waterLure), static_cast<uint8_t>(0), "retry spends one");

    // Full storage (128): CollectionFull, bag and records byte-preserved.
    freshStore();
    {
        SaveFile state = {};
        memset(state.partySlots, 255, 3);
        uint8_t s = 255;
        for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
            test.assert(storeAdd(filler, s), true, "fill collection slot");
            if (i % 16 == 15) bareSave();
        }
    }
    StoreRecord before127 = expectRecord(127, 0, "last slot before full commit");
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 1);
    test.assert(asU8(LureZone::boxCommit(
                    LureZone::BoxOffer{waterLure, 2, 0, 6}, slot)),
                asU8(LureZone::BoxResult::CollectionFull), "full storage refuses");
    test.assert(lureCount(waterLure), static_cast<uint8_t>(1),
                "full-storage lure restored");
    StoreRecord after127 = expectRecord(127, 0, "last slot after full commit");
    test.assert(after127.exp, before127.exp, "full refusal keeps exp");
    test.assert(after127.attackMask, before127.attackMask, "full refusal keeps mask");
    test.assert(after127.hpEncoded, before127.hpEncoded, "full refusal keeps HP byte");
    test.assert(journalCount(), static_cast<uint16_t>(0), "full refusal writes nothing");

    // Store-layer refusal reporting and invalid slots.
    {
        StoreRecord tombstone = {};
        tombstone.id = 255;
        uint8_t s = 77;
        test.assert(static_cast<uint8_t>(storeAddDetailed(tombstone, s)),
                    static_cast<uint8_t>(StoreAddResult::InvalidRecord),
                    "tombstone record invalid");
        test.assert(s, static_cast<uint8_t>(255), "invalid record no slot");
        test.assert(static_cast<uint8_t>(storeAddDetailed(filler, s)),
                    static_cast<uint8_t>(StoreAddResult::CollectionFull),
                    "detailed full refusal");
        StoreRecord rec = {};
        test.assert(storeRead(128, rec), false, "slot 128 read refused");
        test.assert(storeWrite(128, filler), false, "slot 128 write refused");
        test.assert(storeRemove(128), false, "slot 128 remove refused");
        test.assert(storeWrite(255, filler), false, "slot 255 write refused");
        test.assert(journalCount(), static_cast<uint16_t>(0),
                    "invalid slots write nothing");
    }

    fxDataFake::dataBase = savedBase;
    memcpy(fxDataFake::dataBytes, savedBytes, sizeof(savedBytes));
    suite.addTest(test);
}

void LureZoneSuite(TestRunner &runner) {
    TestSuite suite("Lure zone state");
    LureZoneStateTest(suite);
    LurePickerTest(suite);
    BoxCommitTest(suite);
    runner.addTestSuite(suite);
}
