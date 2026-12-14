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

// Host fake for the authored consumable kind byte (ids keep their derived
// names through the fake index-table path).
void installItemKinds(const uint8_t kinds[8])
{
    fxDataFake::dataBase = consumable_table;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    for (uint8_t id = 0; id < 8; ++id)
        fxDataFake::dataBytes[static_cast<uint16_t>(id) * 2] = kinds[id];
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

    // Packet .14 guided cue matrix (menu page/row predicates; the frame
    // pixels are proven on device in duel_ui_test). Wrong-page leakage
    // is the first case: B may show only on the pick page, A only on
    // the selected GATHER row, and neither on any other row/page.
    {
        battle::BattleState guided = fullMaskState();
        guided.gatherable = 1;
        guided.guided = 1;
        guided.gather.need = 9; // incomplete track: progress 0 < need 9

        battle::BattleMenu menu;
        menu.beginDuel(guided, true, true, true);
        test.assert(menu.guidedCue(), true, "guided entry carries the cue mark");
        test.assert(menu.cueB(), true, "B cue shows on the choice (pick) page");
        test.assert(menu.cueA(), false, "no A cue on the pick page");
        test.assert(menu.update(0).kind, MenuIntentKind::None,
                    "a steady frame emits no intent on the guided pick page");
        test.assert(menu.cueB(), true, "B cue survives a held/no-edge frame");

        menu.update(MENU_EDGE_B); // pick -> action, GATHER selected
        test.assert(menu.cueB(), false, "B cue hides once the action page opens");
        test.assert(menu.cueA(), true, "A cue marks the selected GATHER row");
        test.assert(menu.update(0).kind, MenuIntentKind::None,
                    "a steady frame emits no intent on the guided action page");
        test.assert(menu.cueA(), true, "A cue survives a held/no-edge frame");

        menu.update(MENU_NAV_DOWN); // GATHER -> ITEMS
        test.assert(menu.cueA(), false, "A cue hides on the ITEMS row");
        menu.update(MENU_NAV_DOWN); // ITEMS -> ESCAPE
        test.assert(menu.cueA(), false, "A cue hides on the ESCAPE row");
        menu.update(MENU_NAV_DOWN); // ESCAPE wraps -> GATHER
        test.assert(menu.cueA(), true, "A cue follows cycling back to GATHER");
        menu.update(MENU_NAV_UP); // GATHER wraps -> ESCAPE
        test.assert(menu.cueA(), false, "A cue hides after wrapping to ESCAPE");
        menu.update(MENU_NAV_UP); // ESCAPE -> ITEMS
        test.assert(menu.cueA(), false, "A cue hides on ITEMS after cycling up");

        // ITEMS page: neither cue, and cancel returns to ITEMS selected.
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "guided ITEMS row still just opens the bag");
        test.assert(menu.cueA(), false, "no A cue on the bag page");
        test.assert(menu.cueB(), false, "no B cue on the bag page");
        menu.update(MENU_EDGE_B); // bag -> action page, ITEMS selected
        test.assert(menu.cueA(), false, "cancel lands on ITEMS with no A cue");
        menu.update(MENU_NAV_DOWN); // ITEMS -> ESCAPE
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::Escape,
                    "guided ESCAPE stays a legal action");

        // Back returns to the choice cue; pick-row cycling keeps it, and
        // an attack commit is untouched by the prompts.
        menu.update(MENU_EDGE_B); // action -> pick
        test.assert(menu.cueB(), true, "B cue returns after backing out");
        test.assert(menu.cueA(), false, "no A cue back on the pick page");
        menu.update(MENU_NAV_RIGHT);
        test.assert(menu.cueB(), true, "B cue follows pick-row cycling");
        menu.update(MENU_NAV_LEFT);
        const MenuIntent attack = menu.update(MENU_EDGE_A);
        test.assert(attack.kind, MenuIntentKind::SelectMove,
                    "guided attack commits are untouched");
        test.assert(attack.index, static_cast<uint8_t>(0),
                    "guided attack keeps its cell slot");
        test.assert(menu.update(0).kind, MenuIntentKind::None,
                    "a held frame after the guided attack emits nothing");

        // Party picker page: neither cue (wrong-page leakage), and
        // cancelling it returns to the choice cue on the SWAP cell.
        menu.update(MENU_NAV_LEFT); // wrap to the SWAP cell
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::None,
                    "guided SWAP opens the bench picker");
        test.assert(menu.cueB(), false, "no B cue on the party page");
        test.assert(menu.cueA(), false, "no A cue on the party page");
        menu.update(MENU_EDGE_B); // cancel the picker
        test.assert(menu.cueB(), true, "B cue returns after the party cancel");

        // Gather commits from the selected row; a following steady
        // frame (the held button) never re-sends it.
        menu.beginDuel(guided, true, true, true);
        menu.update(MENU_EDGE_B);
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::Gather,
                    "guided GATHER commits from the A-marked row");
        test.assert(menu.update(0).kind, MenuIntentKind::None,
                    "a held frame re-sends no guided Gather");

        // Re-entry without the guided mark (later captures, a new
        // battle) resets both cues: beginDuel rewrites the flags.
        menu.beginDuel(guided, true, true, false);
        test.assert(menu.guidedCue(), false, "a later entry drops the cue mark");
        test.assert(menu.cueB(), false, "no B cue on an ordinary gatherable pick page");
        menu.update(MENU_EDGE_B);
        test.assert(menu.cueA(), false, "no A cue on an ordinary GATHER row");
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::Gather,
                    "ordinary GATHER controls are unchanged without prompts");

        // Completed track at Choice entry (a KO-blocked gather round
        // banked the final progress, acquisition blocked by the faint):
        // neither leg prompts, but Gather stays a legal commit.
        battle::BattleState complete = guided;
        complete.gather.progress = complete.gather.need;
        menu.beginDuel(complete, true, true, true);
        test.assert(menu.guidedCue(), false,
                    "a completed track drops the cue mark at entry");
        test.assert(menu.cueB(), false,
                    "no B cue on a completed-track choice page");
        test.assert(menu.cueA(), false,
                    "no A cue on a completed-track pick page");
        menu.update(MENU_EDGE_B);
        test.assert(menu.cueA(), false,
                    "no A cue on the completed-track GATHER row");
        test.assert(menu.update(MENU_EDGE_A).kind, MenuIntentKind::Gather,
                    "Gather still commits on a completed track");

        // Zero-need never carries the mark either.
        battle::BattleState zeroNeed = guided;
        zeroNeed.gather.need = 0;
        zeroNeed.gather.progress = 0;
        menu.beginDuel(zeroNeed, true, true, true);
        test.assert(menu.guidedCue(), false,
                    "a zero-need entry carries no cue mark");

        // A guided mark without a gather row (trainer shape) prompts
        // on neither page even though the menu carries the bit.
        battle::BattleState trainerShape = waitState();
        trainerShape.gather.need = 9;
        menu.beginDuel(trainerShape, false, false, true);
        test.assert(menu.cueB(), false, "no B cue without a GATHER row");
        menu.update(MENU_EDGE_B);
        test.assert(menu.cueA(), false, "no A cue without a GATHER row");
    }

    // The trainer ITEMS page lists only authored Heal consumables and
    // translates the visible row to its semantic consumable id.
    {
        static const uint8_t kinds[8] = {1, 1, 1, 2, 2, 2, 3, 3};
        installItemKinds(kinds);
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
        test.assert(FxReadCounter::count() > 0, true,
                    "opening resolves the filtered bag rows");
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

    // A mixed bag skips non-Heal ids: the visible rows are the semantic ids,
    // never an aliased inventory index.
    {
        static const uint8_t kinds[8] = {2, 1, 3, 1, 2, 3, 2, 3};
        installItemKinds(kinds);
        item::Inventory inv;
        item::inventoryClear(inv);
        item::inventoryAdd(inv, item::ItemKind::Consumable, 0, 1); // Cure
        item::inventoryAdd(inv, item::ItemKind::Consumable, 1, 1); // Heal
        item::inventoryAdd(inv, item::ItemKind::Consumable, 3, 1); // Heal
        item::setBattleInventory(&inv);

        battle::BattleMenu menu;
        menu.beginDuel(waitState(), false, false);
        menu.update(MENU_EDGE_B);
        menu.update(MENU_EDGE_A);
        const MenuIntent first = menu.update(MENU_EDGE_A);
        test.assert(first.kind, MenuIntentKind::SelectItem,
                    "the first visible Heal row selects an item");
        test.assert(first.index, static_cast<uint8_t>(1),
                    "the leading Cure id is skipped, not aliased to row 0");

        menu.update(MENU_EDGE_B); // reopen the bag
        menu.update(MENU_EDGE_A);
        menu.update(MENU_NAV_DOWN);
        const MenuIntent second = menu.update(MENU_EDGE_A);
        test.assert(second.kind, MenuIntentKind::SelectItem,
                    "the second visible row selects an item");
        test.assert(second.index, static_cast<uint8_t>(3),
                    "the skipped Cure id is not aliased into row 1");

        menu.update(MENU_EDGE_B); // a third step clamps: only two rows exist
        menu.update(MENU_EDGE_A);
        menu.update(MENU_NAV_DOWN);
        menu.update(MENU_NAV_DOWN);
        menu.update(MENU_NAV_DOWN);
        const MenuIntent clamped = menu.update(MENU_EDGE_A);
        test.assert(clamped.kind, MenuIntentKind::SelectItem,
                    "the last visible row still selects");
        test.assert(clamped.index, static_cast<uint8_t>(3),
                    "the filtered list ends at the second Heal stack");
    }

    // Scrolling: a fake all-Heal bag of seven stacks moves the four-row window
    // and keeps the visible rows mapped to their ids.
    {
        static const uint8_t kinds[8] = {1, 1, 1, 1, 1, 1, 1, 2};
        installItemKinds(kinds);
        item::Inventory inv;
        item::inventoryClear(inv);
        for (uint8_t id = 0; id < 7; ++id)
            item::inventoryAdd(inv, item::ItemKind::Consumable, id, 1);
        item::setBattleInventory(&inv);

        battle::BattleMenu menu;
        menu.beginDuel(waitState(), false, false);
        menu.update(MENU_EDGE_B);
        menu.update(MENU_EDGE_A);
        for (uint8_t step = 0; step < 4; ++step) menu.update(MENU_NAV_DOWN);
        const MenuIntent scrolled = menu.update(MENU_EDGE_A);
        test.assert(scrolled.kind, MenuIntentKind::SelectItem,
                    "a scrolled row still selects an item");
        test.assert(scrolled.index, static_cast<uint8_t>(4),
                    "the scrolled cursor row keeps its semantic id");
    }

    // Cancel and reopen cost no item; a held edge never reuses activation.
    {
        static const uint8_t kinds[8] = {1, 1, 1, 2, 2, 2, 3, 3};
        installItemKinds(kinds);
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
        static const uint8_t kinds[8] = {1, 1, 1, 1, 1, 1, 1, 1};
        installItemKinds(kinds);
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
