#pragma once
// Permanent host proof for the compact duel menu pages (CreatureGathererFX-
// d73i.2): pick-row commit, WAIT (Pass), the SWAP bench-picker open/cancel, the
// wild-only action page, trainer suppression, and held-edge ownership.
#ifdef CGFX_DUEL_BATTLE

#include "test.hpp"
#include "src/FXDataFake.hpp"
#include "src/item/Inventory.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/fxdata.h"
#include "../src/engine/battle/BattleMenu.hpp"
#include "../src/engine/battle/BattleState.hpp"
#include "../src/engine/menu/MenuV2.hpp"
#include "../src/engine/menu/InventoryMenu.hpp"
#include <string.h>

namespace duel_menu_test_detail {

battle::BattleState oneAttackState()
{
    battle::BattleState state{};
    state.partyCount[0] = 3;
    state.activeSlot[0] = 0;
    state.bench[0][0].hp = 10;
    state.bench[0][1].hp = 10; // living bench -> the SWAP cell is offered
    // A single spirit attack (fold order bit 0); the pick row's option index 0
    // is this set bit.
    state.active[0].attackMask = 1;
    return state;
}

battle::BattleState waitState()
{
    battle::BattleState state{};
    state.partyCount[0] = 3;
    state.activeSlot[0] = 0;
    state.bench[0][0].hp = 10;
    state.bench[0][1].hp = 10;
    state.active[0].attackMask = 0; // no usable attack -> WAIT
    return state;
}

battle::BattleState fullMaskState()
{
    battle::BattleState state{};
    state.partyCount[0] = 3;
    state.activeSlot[0] = 0;
    state.bench[0][0].hp = 10;
    state.bench[0][1].hp = 10;
    state.active[0].attackMask = 0x1F; // five attack cells, then SWAP
    return state;
}

} // namespace duel_menu_test_detail

inline void DuelMenuSuite(TestSuite &suite)
{
    using namespace duel_menu_test_detail;
    Test test(__func__);
    // A battle bag pointer is a real session invariant; the suite starts with
    // an empty one and the item cases install their own filtered bags.
    item::Inventory suiteBag;
    item::inventoryClear(suiteBag);
    item::setBattleInventory(&suiteBag);

    // A stale index must not land on SWAP or an out-of-bounds cell.
    {
        battle::BattleMenu menu;
        menu.beginDuel(oneAttackState(), false, false, false, 1);
        test.assert(menu.duelCursor(), int8_t(0), "invalid move never recalls SWAP");
        menu.beginDuel(fullMaskState(), false, false, false, 255);
        test.assert(menu.duelCursor(), int8_t(0), "sentinel selects first attack");
    }

    // Pick row: A on an attack cell commits that original move slot.
    {
        battle::BattleMenu menu;
        menu.beginDuel(oneAttackState(), false, false);
        test.assert(menu.initialized(), true, "duel menu initializes the pick row");
        test.assert(menu.duelCursor(), static_cast<int8_t>(0), "cursor starts on the first cell");
        test.assert(menu.update(0).kind, MenuIntentKind::None, "a steady frame emits no intent");
        const MenuIntent intent = menu.update(MENU_EDGE_A);
        test.assert(intent.kind, MenuIntentKind::SelectMove, "A commits the attack cell");
        test.assert(intent.index, static_cast<uint8_t>(0), "the attack maps to its authored slot");
    }

    // SWAP opens the two-row picker; B cancels back to the swap cell.
    {
        battle::BattleMenu menu;
        menu.beginDuel(oneAttackState(), false, false);
        menu.update(MENU_NAV_RIGHT);
        test.assert(menu.duelCursor(), static_cast<int8_t>(1), "cursor reaches the SWAP cell");
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "SWAP opens the picker without an intent");
        test.assert(menu.partyPending(), true, "the picker page is pending");
        test.assert(menu.update(MENU_EDGE_B).kind, MenuIntentKind::None,
                    "B cancels the picker without an intent");
        test.assert(menu.duelCursor(), static_cast<int8_t>(1),
                    "cancel returns to the SWAP cell on the pick row");
    }

    // WAIT cell: an unusable kit offers SWAP + WAIT; A on WAIT emits Pass.
    {
        battle::BattleMenu menu;
        menu.beginDuel(waitState(), false, false);
        menu.update(MENU_NAV_RIGHT);
        test.assert(menu.duelCursor(), static_cast<int8_t>(1), "cursor reaches the WAIT cell");
        const MenuIntent intent = menu.update(MENU_EDGE_A);
        test.assert(intent.kind, MenuIntentKind::Pass, "WAIT commits Pass");
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "a held A does not re-send the WAIT intent");
    }

    // Wild action page: B opens it, A on the first row gathers, B returns.
    {
        battle::BattleMenu menu;
        menu.beginDuel(waitState(), true, true);
        test.assert(menu.update(MENU_EDGE_B).kind, MenuIntentKind::None,
                    "B opens the wild action page without an intent");
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::Gather,
                    "the first action row gathers");
        test.assert(menu.update(MENU_EDGE_B).kind, MenuIntentKind::None,
                    "B leaves the action page");
        test.assert(menu.duelCursor(), static_cast<int8_t>(0),
                    "the pick row is active again after the action page");
    }

    // A trainer still offers the ITEMS page; B opens it, B returns to the row.
    {
        battle::BattleMenu menu;
        menu.beginDuel(waitState(), false, false);
        menu.update(MENU_EDGE_B);
        test.assert(menu.duelCursor(), static_cast<int8_t>(-1),
                    "a trainer opens the ITEMS page on B");
        test.assert(menu.update(MENU_EDGE_B).kind, MenuIntentKind::None,
                    "B leaves the trainer action page");
        test.assert(menu.duelCursor(), static_cast<int8_t>(0),
                    "the pick row is active again after the trainer page");
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "A on the SWAP cell opens the bench picker");
        test.assert(menu.partyPending(), true,
                    "the trainer SWAP cell still opens the bench picker");
    }

    // Six-cell worst case: five attacks then SWAP, in order, with wrap.
    {
        battle::BattleMenu menu;
        menu.beginDuel(fullMaskState(), true, true);
        for (uint8_t option = 0; option < 5; ++option) {
            test.assert(menu.duelCursor(), static_cast<int8_t>(option),
                        "the full mask opens on the first attack cell");
            const MenuIntent intent = menu.update(MENU_EDGE_A);
            test.assert(intent.kind, MenuIntentKind::SelectMove,
                        "each attack cell selects a move");
            test.assert(intent.index, option, "attack cells keep ascending order");
            if (option < 4) menu.update(MENU_NAV_RIGHT);
        }
        menu.beginDuel(fullMaskState(), true, true);
        menu.update(MENU_NAV_LEFT); // wrap backwards onto SWAP (cell 5)
        test.assert(menu.duelCursor(), static_cast<int8_t>(5),
                    "backwards wrap lands on the sixth cell (SWAP)");
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "the SWAP cell opens the picker");
        test.assert(menu.partyPending(), true, "sixth cell is the SWAP picker");
    }

    // A gatherable wild keeps GATHER first on the B page, with ITEMS next and
    // ESCAPE after it.
    {
        battle::BattleMenu menu;
        battle::BattleState gatherable = fullMaskState();
        gatherable.gatherable = 1;
        menu.beginDuel(gatherable, gatherable.gatherable, 1);
        menu.update(MENU_EDGE_B);
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::Gather,
                    "GATHER stays the first action row with a full pick row");

        menu.beginDuel(gatherable, gatherable.gatherable, 1);
        menu.update(MENU_EDGE_B);
        menu.update(MENU_NAV_DOWN); // GATHER -> ITEMS
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "the second action row opens ITEMS without an action");
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "an empty Heal list selects nothing");
        menu.update(MENU_EDGE_B);   // cancel the empty bag
        test.assert(menu.duelCursor(), static_cast<int8_t>(-1),
                    "the cancel returns to the action page");
        menu.update(MENU_NAV_DOWN); // ITEMS -> ESCAPE
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::Escape,
                    "ESCAPE stays after ITEMS on the wild action page");
    }

    // The trainer ITEMS page lists only authored Heal consumables and
    // translates the visible row to its semantic consumable id.
    {
        item::Inventory inv;
        item::inventoryClear(inv);
        item::inventoryAdd(inv, item::ItemKind::Lure, 4, 3); // never selectable
        item::inventoryAdd(inv, item::ItemKind::Consumable, 0, 2);
        item::inventoryAdd(inv, item::ItemKind::Consumable, 3, 1); // Cure
        item::setBattleInventory(&inv);

        battle::BattleMenu menu;
        menu.beginDuel(waitState(), false, false);
        menu.update(MENU_EDGE_B); // trainer action page (ITEMS only)
        FxReadCounter::resetFrame();
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "A on the ITEMS row opens the bag without an action");
        test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                    "opening filters resident counts without metadata");
        test.assert(FxReadCounter::markUpdate(), true,
                    "the bag-open reads are transition-only");
        test.assert(item::inventoryCount(inv, item::ItemKind::Consumable, 0),
                    static_cast<uint8_t>(2), "opening spends no item");
        const uint8_t openReads = FxReadCounter::count();
        menu.draw(); // bag page draws from the cache only
        test.assert(FxReadCounter::count(), openReads,
                    "drawing the bag resolves no metadata");

        const MenuIntent intent = menu.update(MENU_EDGE_A);
        test.assert(intent.kind, MenuIntentKind::SelectItem,
                    "A selects the visible Heal row");
        test.assert(intent.index, static_cast<uint8_t>(0),
                    "the tonic row keeps semantic id 0");
        test.assert(item::inventoryCount(inv, item::ItemKind::Consumable, 0),
                    static_cast<uint8_t>(2), "selection alone spends nothing");
    }

    // Every legal subset of the current heal catalog. The three Cure and
    // two Charge stacks must never alias a visible heal, even in a full bag.
    for (uint8_t mask = 0; mask < 8; ++mask) {
        item::Inventory inv = {};
        for (uint8_t id = 0; id < 8; ++id)
            inv.consumables[id] = id >= 3 || (mask & (1u << id));
        InventoryMenu picker;
        inventoryMenuOpenHeal(picker, inv);
        uint8_t last = 255;
        for (uint8_t id = 0; id < 3; ++id) {
            if (!inv.consumables[id]) continue;
            const MenuIntent picked = inventoryMenuSelectHeal(picker);
            test.assert(picked.kind, MenuIntentKind::SelectItem, "healing row selects an item");
            test.assert(picked.index, id, "filtered heal keeps its authored ID");
            last = id;
            inventoryMenuMoveHeal(picker, inv, 1);
        }
        const MenuIntent clamped = inventoryMenuSelectHeal(picker);
        if (mask) test.assert(clamped.index, last, "last heal clamps");
        else test.assert(clamped.kind, MenuIntentKind::None, "non-heals alone select nothing");
    }

    // Cancel and reopen cost no item; a held edge never reuses activation.
    {
        item::Inventory inv;
        item::inventoryClear(inv);
        item::inventoryAdd(inv, item::ItemKind::Consumable, 0, 1);
        item::setBattleInventory(&inv);

        battle::BattleMenu menu;
        menu.beginDuel(oneAttackState(), false, false);
        menu.update(MENU_EDGE_B); // action page, ITEMS first for a trainer
        menu.update(MENU_EDGE_A); // bag open
        test.assert(menu.update(0).kind, MenuIntentKind::None,
                    "a steady bag frame emits no intent");
        test.assert(menu.update(MENU_EDGE_B).kind, MenuIntentKind::None,
                    "B cancels the bag to the action page");
        test.assert(menu.duelCursor(), static_cast<int8_t>(-1),
                    "the action page still owns the frame after a cancel");
        menu.update(MENU_EDGE_B); // action -> pick
        test.assert(menu.duelCursor(), static_cast<int8_t>(0),
                    "the pick row is back after cancel/reopen");
        menu.update(MENU_EDGE_B); // reopen action
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "the reopening A only opens the bag");
        test.assert(item::inventoryCount(inv, item::ItemKind::Consumable, 0),
                    static_cast<uint8_t>(1), "cancel/reopen consume no item");
        item::setBattleInventory(nullptr);
    }

    // A15: the bag cache lives in the battle arm of ModeState, whose bytes the
    // world arm owns while the world is live. Stale world bytes must never
    // surface: opening the page rebuilds every visible row from the bag.
    {
        memset(&modeState, 0xA5, sizeof(modeState)); // clobbered world overlay
        item::Inventory inv;
        item::inventoryClear(inv);
        item::setBattleInventory(&inv);

        battle::BattleMenu menu;
        menu.beginDuel(waitState(), false, false);
        menu.update(MENU_EDGE_B); // trainer action page (ITEMS only)
        FxReadCounter::resetFrame();
        menu.update(MENU_EDGE_A); // open the empty bag over stale bytes
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "an empty bag selects nothing after a world clobber");
        test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                    "an empty rebuilt bag resolves no names");
        test.assert(FxReadCounter::markUpdate(), true,
                    "the stale-overlay empty open stays steady");
        menu.draw(); // the rebuilt empty cache draws without reads
        test.assert(FxReadCounter::renderExact(0), true,
                    "the empty rebuilt bag draws from the cache");

        item::inventoryAdd(inv, item::ItemKind::Consumable, 0, 2);
        menu.update(MENU_EDGE_B); // cancel to the action page
        menu.update(MENU_EDGE_A); // reopen: rebuilds rows from the bag
        const MenuIntent healed = menu.update(MENU_EDGE_A);
        test.assert(healed.kind, MenuIntentKind::SelectItem,
                    "reopening after a clobber selects the rebuilt row");
        test.assert(healed.index, static_cast<uint8_t>(0),
                    "the rebuilt row keeps its semantic consumable id");
        item::setBattleInventory(nullptr);
    }

    suite.addTest(test);
}

#endif // CGFX_DUEL_BATTLE
