#include "InventoryMenu.hpp"

#include <avr/pgmspace.h>
#include <string.h>

#include "../../item/ConsumableDef.hpp"
#include "../../item/Inventory.hpp"
#include "../../item/ItemNames.hpp"
#include "../../lib/Blit.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../lib/Text.hpp"
#include "../../player/Player.hpp"
#include "../PpGlyph.hpp"
#include "../battle/DuelView.hpp"
#if !defined(TEST) && !defined(FX_READ_COUNTER)
#include "../../fxdata.h"
#endif

extern Player player;

namespace {
constexpr uint8_t kVisibleRows = 4;

// Character counts from data/text/strings.txt. The string parser keeps one
// leading space, so every generated name bitmap is (characters + 1) * 5 wide.
// Kept in program memory: draw never resolves item metadata. Lure part widths
// share the battle footer's authored count tables via duel::lurePartWidth.
const uint8_t consumableWidths[] PROGMEM = {30, 30, 35, 35, 25, 35, 40, 40};
} // namespace

#ifdef __AVR__
__attribute__((noinline))
#endif
uint8_t itemPartWidth(item::ItemKind kind, uint8_t id, uint8_t part) {
    if (kind == item::ItemKind::Lure)
        return duel::lurePartWidth(id, part);
    return pgm_read_byte(consumableWidths + id);
}

namespace {

#ifdef __AVR__
__attribute__((noinline))
#endif
uint8_t cacheItemRow(InventoryMenu &m, uint8_t row, item::ItemKind kind,
                     uint8_t id) {
    const item::ItemName name = item::itemNameAddr(kind, id);
    m.rowId[row] = id;
    m.rowKind[row] = static_cast<uint8_t>(kind);
    m.rowName[row][0] = name.part[0];
    m.rowName[row][1] = name.part[1];
    return name.parts;
}

// Resolve the visible bag/heal rows into the shared cache; returns the name
// table lookups so the caller can declare the transition. Lures keep two
// parts, consumables one.
uint8_t healNthId(uint8_t mask, uint8_t nth) {
    for (uint8_t id = 0; id < item::CONSUMABLE_COUNT; ++id) {
        if ((mask & (1u << id)) == 0) continue;
        if (nth == 0) return id;
        --nth;
    }
    return 0xFF;
}
uint8_t refreshRows(InventoryMenu &m, const item::Inventory &inv, bool heal) {
    uint8_t reads = 0;
    for (uint8_t row = 0; row < kVisibleRows; ++row) {
        // rowParts 0 marks an unused row; visible rows overwrite every field.
        m.rowParts[row] = 0;
        const uint8_t nth = static_cast<uint8_t>(m.view.windowStart + row);
        if (nth >= m.view.itemCount) continue;
        item::ItemKind kind = item::ItemKind::Consumable;
        uint8_t id;
        if (heal) {
            id = healNthId(m.healMask, nth);
            if (id == 0xFF) continue;
        } else {
            if (!item::inventoryNthNonZero(inv, nth, kind, id)) continue;
        }
        const uint8_t parts = cacheItemRow(m, row, kind, id);
        reads = static_cast<uint8_t>(reads + parts);
        m.rowParts[row] = parts;
    }
    return reads;
}

// The world bag page lives outside the 193-byte ModeState union but shares
// its 41 bytes with the mutually exclusive box lure picker rows (A16). The
// open flag stays outside the reused rows.
bool bagOpen = false;

uint8_t buildHealMask(const item::Inventory &inv, uint8_t &reads,
                      uint8_t &count) {
    uint8_t mask = 0;
    reads = 0;
    count = 0;
    for (uint8_t id = 0; id < item::CONSUMABLE_COUNT; ++id) {
        if (inv.consumables[id] == 0) continue;
        ++reads;
        if (item::readConsumableDef(id).kind ==
            static_cast<uint8_t>(item::ConsumableKind::Heal)) {
            mask |= static_cast<uint8_t>(1u << id);
            ++count;
        }
    }
    return mask;
}

} // namespace

// A treasure dialog owns the overlay while open, just like a bag page.
void cacheTreasureRow(uint8_t reward) {
    InventoryMenu &m = worldOverlayRows.bag;
    m.view = {1, 1, 0, 0};
    const auto kind = reward & 128 ? item::ItemKind::Consumable : item::ItemKind::Lure;
    FxReadCounter::transitionExact(cacheItemRow(m, 0, kind, reward & 127));
}

void inventoryMenuOpen(InventoryMenu &m, const item::Inventory &inv) {
    m.view.itemCount = item::inventoryNonZeroCount(inv);
    m.view.rows = kVisibleRows;
    m.view.windowStart = 0;
    m.view.cursor = 0;
    m.healMask = 0;
    FxReadCounter::transitionExact(refreshRows(m, inv, false));
}

void inventoryMenuOpenHeal(InventoryMenu &m, const item::Inventory &inv) {
    uint8_t reads = 0;
    uint8_t count = 0;
    m.healMask = buildHealMask(inv, reads, count);
    m.view.itemCount = count;
    m.view.rows = kVisibleRows;
    m.view.windowStart = 0;
    m.view.cursor = 0;
    reads = static_cast<uint8_t>(reads + refreshRows(m, inv, true));
    FxReadCounter::transitionExact(reads);
}

void inventoryMenuMoveHeal(InventoryMenu &m, const item::Inventory &inv, int8_t delta) {
    const uint8_t before = m.view.windowStart;
    listViewMove(m.view, delta);
    // Only a scrolled window changes which names are visible.
    const uint8_t reads =
        before != m.view.windowStart ? refreshRows(m, inv, true) : 0;
    FxReadCounter::transitionExact(reads);
}

MenuIntent inventoryMenuSelectHeal(const InventoryMenu &m) {
    if (m.view.itemCount == 0) return {MenuIntentKind::None, 0};
    const uint8_t row = static_cast<uint8_t>(m.view.cursor - m.view.windowStart);
    if (!listViewVisible(m.view, row) || m.rowParts[row] == 0)
        return {MenuIntentKind::None, 0};
    return {MenuIntentKind::SelectItem, m.rowId[row]};
}

void inventoryMenuMove(InventoryMenu &m, const item::Inventory &inv, int8_t delta) {
    const uint8_t before = m.view.windowStart;
    listViewMove(m.view, delta);
    // Cursor moves inside the window keep every cached name; only a scroll
    // changes which items the four rows show.
    if (before != m.view.windowStart)
        FxReadCounter::transitionExact(refreshRows(m, inv, false));
}

MenuIntent inventoryMenuSelect(const InventoryMenu &m) {
    if (m.view.itemCount == 0) return {MenuIntentKind::None, 0};
    return {MenuIntentKind::SelectItem,
            static_cast<uint8_t>(m.view.cursor - m.view.windowStart)};
}

#ifdef __AVR__
__attribute__((noinline))
#endif
void drawItemPage(const InventoryMenu &m, const item::Inventory &inv,
                  bool shop) {
    Blit::fillScreen();
    if (shop) {
        drawGlyph(0, 0, 'C', Blit::OVERWRITE);
        PpGlyph::number(8, 1, player.coins);
    }
    uint8_t y = 8;
    for (uint8_t row = 0; row < kVisibleRows; ++row, y += 13) {
        if (static_cast<uint8_t>(m.view.windowStart + row) >= m.view.itemCount)
            continue;
        const item::ItemKind kind = static_cast<item::ItemKind>(m.rowKind[row]);
        const uint8_t id = m.rowId[row];
        PpGlyph::number(
            1, static_cast<uint8_t>(y + 1),
            shop ? m.rowPrice[row]
                 : item::inventorySpendableCount(inv, kind, id));
        // Black page with white text; the selected row is a white name cell
        // carrying the inverted (dark) glyph frame, like the battle action
        // rows. The count/price stays in the black left gutter beside the cell.
        const bool selected =
            static_cast<uint8_t>(m.view.windowStart + row) == m.view.cursor;
        if (selected) Blit::fillRectInBounds(12, y, 116, 8, WHITE);
        drawText(17, y, m.rowName[row][0], itemPartWidth(kind, id, 0),
                 selected ? 1 : 0);
        if (kind == item::ItemKind::Lure)
            drawText(66, y, m.rowName[row][1], itemPartWidth(kind, id, 1),
                     selected ? 1 : 0);
    }
}

void drawInventoryMenu(const InventoryMenu &m, const item::Inventory &inv) {
    drawItemPage(m, inv, false);
}

bool inventoryMenuWorldInput(uint8_t edges, bool worldIdle, const item::Inventory &inv) {
    if (!bagOpen) {
        if ((edges & INVENTORY_MENU_B) == 0 || !worldIdle) return false;
        inventoryMenuOpen(worldOverlayRows.bag, inv);
        bagOpen = true;
        return true;
    }
    if (edges & INVENTORY_MENU_B) {
        bagOpen = false;
        return true;
    }
    if (edges & INVENTORY_MENU_UP) {
        inventoryMenuMove(worldOverlayRows.bag, inv, -1);
    } else if (edges & INVENTORY_MENU_DOWN) {
        inventoryMenuMove(worldOverlayRows.bag, inv, 1);
    }
    // A only marks a selection through inventoryMenuSelect(); the overlay
    // never takes an item.
    return true;
}

bool inventoryMenuWorldOpen() { return bagOpen; }

void inventoryMenuWorldDraw(const item::Inventory &inv) {
    if (bagOpen) drawInventoryMenu(worldOverlayRows.bag, inv);
}

namespace {
constexpr uint8_t kShopRows = 4;
// Offset-40 healMask byte is unused by the shop page: bit 7 marks the shop
// open and bits 0..6 cache the shop's first packed row index.
constexpr uint8_t kShopOpenBit = 0x80;
constexpr uint8_t kShopFirstRowMask = 0x7F;

#if defined(TEST) || defined(FX_READ_COUNTER)
// SS-2 fixture: shop 0 has five rows (scrollable) and shop 1 one row.
// {id, kind(0 consumable/1 lure), item_id, price}
const uint8_t kShopFixtureCount = 6;
const uint8_t kShopFixtureRows[kShopFixtureCount * 4] PROGMEM = {
    0, 0, 0, 10,  // tonic 10
    0, 1, 0, 20,  // crude spirit lure 20
    0, 0, 1, 250, // salve 250
    0, 1, 11, 25, // pure earth lure 25
    0, 0, 7, 5,   // crystal 5
    1, 0, 2, 1,   // elixir 1 (shop 1)
};

void readShopCount(uint8_t &count) {
    FxReadCounter::record();
    count = kShopFixtureCount;
}

void readShopRow(uint8_t row, uint8_t *dst) {
    FxReadCounter::record();
    const uint8_t *source = kShopFixtureRows + static_cast<uint16_t>(row) * 4u;
    for (uint8_t i = 0; i < 4; ++i) dst[i] = pgm_read_byte(source + i);
}
#else
__attribute__((noinline)) void readShopBytes(uint24_t address, uint8_t *dst,
                                             uint8_t length) {
    FxRead::bytes(address, dst, length);
}

void readShopCount(uint8_t &count) { readShopBytes(Shops::count, &count, 1); }

void readShopRow(uint8_t row, uint8_t *dst) {
    readShopBytes(Shops::rows + static_cast<uint16_t>(row) * 4u, dst, 4);
}
#endif

void shopRefresh() {
    InventoryMenu &m = worldOverlayRows.bag;
    for (uint8_t row = 0; row < kShopRows; ++row) {
        const uint8_t index = static_cast<uint8_t>(m.view.windowStart + row);
        if (index >= m.view.itemCount) continue;
        uint8_t entry[4];
        readShopRow(static_cast<uint8_t>(
                        (m.healMask & kShopFirstRowMask) + index),
                    entry);
        const item::ItemKind kind =
            entry[1] ? item::ItemKind::Lure : item::ItemKind::Consumable;
        cacheItemRow(m, row, kind, entry[2]);
        m.rowPrice[row] = entry[3];
    }
}
} // namespace

void shopMenuOpen(uint8_t shopId) {
    uint8_t total = 0;
    readShopCount(total);
    uint8_t first = 0;
    uint8_t count = 0;
    for (uint8_t row = 0; row < total; ++row) {
        uint8_t entry[4];
        readShopRow(row, entry);
        if (entry[0] < shopId) continue;
        if (entry[0] > shopId) break;
        if (count == 0) first = row;
        ++count;
    }
    InventoryMenu &m = worldOverlayRows.bag;
    m.view.itemCount = count;
    m.view.rows = kShopRows;
    m.view.windowStart = 0;
    m.view.cursor = 0;
    m.healMask = static_cast<uint8_t>(kShopOpenBit | first);
    shopRefresh();
    FxReadCounter::transitionCurrent();
}

void shopMenuInput(uint8_t edges) {
    InventoryMenu &m = worldOverlayRows.bag;
    if (edges & INVENTORY_MENU_B) {
        m.healMask = 0;
        return;
    }
    if (edges & INVENTORY_MENU_A) {
        if (m.view.itemCount == 0) return;
        const uint8_t row =
            static_cast<uint8_t>(m.view.cursor - m.view.windowStart);
        const uint8_t price = m.rowPrice[row];
        if (player.coins < price) return;
        const item::ItemKind kind = static_cast<item::ItemKind>(m.rowKind[row]);
        if (item::inventoryAdd(player.inventory, kind, m.rowId[row], 1) != 1)
            return;
        player.coins = static_cast<uint8_t>(player.coins - price);
        return;
    }
    const uint8_t before = m.view.windowStart;
    if (edges & INVENTORY_MENU_UP)
        listViewMove(m.view, -1);
    else if (edges & INVENTORY_MENU_DOWN)
        listViewMove(m.view, 1);
    else
        return;
    if (before != m.view.windowStart) {
        shopRefresh();
        FxReadCounter::transitionCurrent();
    }
}

bool shopMenuWorldOpen() {
    return worldOverlayRows.bag.healMask & kShopOpenBit;
}

#if defined(TEST) || defined(FX_READ_COUNTER)
void shopMenuReset() { worldOverlayRows.bag.healMask = 0; }
#endif

void drawShopMenu() {
    if (shopMenuWorldOpen())
        drawItemPage(worldOverlayRows.bag, player.inventory, true);
}
