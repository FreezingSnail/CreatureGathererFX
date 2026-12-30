#include "InventoryMenu.hpp"
#include "CollectionMenu.hpp"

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
#include "../../save/SaveFile.hpp"
#include "../PpGlyph.hpp"
#include "../../common.hpp"

extern Player player;

namespace {
constexpr uint8_t kVisibleRows = 4;
enum ShopFeedback : uint8_t { ShopHint, ShopBought, ShopPoor, ShopFull };
ShopFeedback shopFeedback;
constexpr uint8_t shopStatusWidth = 95; // 18 characters and one leading blank
constexpr uint8_t shopStatusStride = 2 * shopStatusWidth;
static_assert(shopBought - shopHint == shopStatusStride &&
              shopPoor - shopBought == shopStatusStride &&
              shopFull - shopPoor == shopStatusStride, "shop caption frame stride");


#ifdef __AVR__
__attribute__((noinline))
#endif
uint8_t cacheItemRow(InventoryMenu &m, uint8_t row, item::ItemKind kind,
                     uint8_t id) {
    m.rowId[row] = id;
    m.rowKind[row] = static_cast<uint8_t>(kind);
    m.rowName[row] = item::itemNameAddr(kind, id);
    return 0; // raw label addresses need no FX string-table reads
}

// Walk the heal mask once, skipping matches above the visible window.
uint8_t refreshHealRows(InventoryMenu &m) {
    uint8_t skip = m.view.windowStart;
    uint8_t row = 0;
    uint8_t mask = m.healMask;
    for (uint8_t id = 0; mask; mask >>= 1, ++id) {
        if (!(mask & 1)) continue;
        if (skip) { --skip; continue; }
        cacheItemRow(m, row++, item::ItemKind::Consumable, id);
        if (row == kVisibleRows) break;
    }
    return 0;
}

// The world bag page lives outside the 193-byte ModeState union but shares
// its 35 bytes with the mutually exclusive box lure picker rows (A16). The
// open flag stays outside the reused rows.
enum : uint8_t { Closed, BagList, BagZoom };
uint8_t bagPage;
constexpr uint8_t kLureLabels = 22;
constexpr uint24_t kBagArt = lureItemLabels + 30 * 160;
static_assert(kLureLabels + item::CONSUMABLE_COUNT == sizeof(InventoryMenu::bagIds),
              "Bag cache must hold every packed item");
static_assert(menuPages - kBagArt == 46UL * 1024,
              "Regenerate with cgfx-tools supporting illustrated bag pages");
__attribute__((noinline)) uint8_t quantity(const item::Inventory &inv, uint8_t index) {
    return index < kLureLabels
        ? item::inventorySpendableCount(inv, item::ItemKind::Lure, index)
        : inv.consumables[index - kLureLabels];
}

enum BagTab : uint8_t { Items, Lures, Keys };
// Inventory and key flags stay frozen while the bag is open. Positions
// survive a tab change, but a new visit must start with empty history.
struct BagPosition { uint8_t windowStart, cursor; };
BagPosition bagPositions[3];
constexpr auto keyCount = (bagTabs - bagKeys) / (1536UL + 3);
static_assert(keyCount > 0 && keyCount <= sizeof(InventoryMenu::bagIds) &&
              bagTabs - bagKeys == keyCount * (1536UL + 3), "invalid key directory");
constexpr uint24_t keyArt = bagKeys + 3 * keyCount;

// Keep one shared AVR path for opening and changing tabs.
__attribute__((noinline)) void openBagTab(InventoryMenu &m, const item::Inventory &inv, uint8_t tab) {
    m.view = {0, 3, bagPositions[tab].windowStart, bagPositions[tab].cursor};
    m.healMask = tab;
    if (tab == Keys) {
        for (uint8_t i = 0; i < keyCount; ++i) {
            uint8_t flags[3];
            FxRead::bytes(bagKeys + 3 * i, flags, sizeof(flags));
            if (storyBit(flags[0]) && (flags[1] == 255 || storyBit(flags[1])) && !storyBit(flags[2]))
                m.bagIds[m.view.itemCount++] = i;
        }
        FxReadCounter::transitionCurrent();
        return;
    }
    const uint8_t end = tab == Items ? 30 : kLureLabels;
    for (uint8_t i = tab == Items ? kLureLabels : 0; i < end; ++i)
        if (quantity(inv, i)) m.bagIds[m.view.itemCount++] = i;
}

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
    m.view = {0, 3, 0, 0};
    m.healMask = 0;
    for (uint8_t i = 0; i < sizeof(m.bagIds); ++i)
        if (quantity(inv, i)) m.bagIds[m.view.itemCount++] = i;
}

void inventoryMenuOpenHeal(InventoryMenu &m, const item::Inventory &inv) {
    uint8_t reads = 0;
    uint8_t count = 0;
    m.healMask = buildHealMask(inv, reads, count);
    m.view.itemCount = count;
    m.view.rows = kVisibleRows;
    m.view.windowStart = 0;
    m.view.cursor = 0;
    reads = static_cast<uint8_t>(reads + refreshHealRows(m));
    FxReadCounter::transitionExact(reads);
}

__attribute__((noinline)) void inventoryMenuMoveHeal(InventoryMenu &m, const item::Inventory &, int8_t delta) {
    const uint8_t before = m.view.windowStart;
    listViewMove(m.view, delta);
    // Only a scrolled window changes which names are visible.
    const uint8_t reads =
        before != m.view.windowStart ? refreshHealRows(m) : 0;
    FxReadCounter::transitionExact(reads);
}

MenuIntent inventoryMenuSelectHeal(const InventoryMenu &m) {
    if (m.view.itemCount == 0) return {MenuIntentKind::None, 0};
    const uint8_t row = static_cast<uint8_t>(m.view.cursor - m.view.windowStart);
    if (!listViewVisible(m.view, row) || m.rowName[row] == 0)
        return {MenuIntentKind::None, 0};
    return {MenuIntentKind::SelectItem, m.rowId[row]};
}

void inventoryMenuMove(InventoryMenu &m, const item::Inventory &inv, int8_t delta) {
    (void)inv;
    listViewMove(m.view, delta);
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
        drawText(0, 0, shopWallet, 30, 0);
        PpGlyph::number(32, 1, player.coins);
        drawText(0, 56, shopHint + uint16_t(shopFeedback) * shopStatusStride,
                 shopStatusWidth, 0);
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
        drawText(17, y, m.rowName[row], item::ITEM_LABEL_WIDTH,
                 selected ? 1 : 0);
    }
}

void drawInventoryMenu(const InventoryMenu &m, const item::Inventory &inv) {
    drawItemPage(m, inv, false);
}

bool inventoryMenuWorldInput(uint8_t edges, bool worldIdle, const item::Inventory &inv) {
    InventoryMenu &m = worldOverlayRows.bag;
    if (!bagPage) {
        if (!(edges & INVENTORY_MENU_B) || !worldIdle) return false;
        for (auto &pos : bagPositions) pos = {};
        openBagTab(m, inv, Items);
        bagPage = BagList;
    } else if (edges & INVENTORY_MENU_B) {
        --bagPage;
    } else if (edges & (INVENTORY_MENU_LEFT | INVENTORY_MENU_RIGHT)) {
        bagPositions[m.healMask] = {m.view.windowStart, m.view.cursor};
        uint8_t tab = m.healMask + ((edges & INVENTORY_MENU_LEFT) ? 2 : 1);
        if (tab >= 3) tab -= 3;
        openBagTab(m, inv, tab);
        bagPage = BagList;
    } else if (edges & INVENTORY_MENU_A) {
        if (m.view.itemCount) bagPage = BagZoom;
    } else {
        if (edges & INVENTORY_MENU_UP) listViewMove(m.view, -1);
        else if (edges & INVENTORY_MENU_DOWN) listViewMove(m.view, 1);
    }
    return true;
}

bool inventoryMenuWorldOpen() { return bagPage != Closed; }

void inventoryMenuWorldDraw(const item::Inventory &inv) {
    if (!bagPage) return;
    const InventoryMenu &m = worldOverlayRows.bag;
    const bool zoom = bagPage == BagZoom;
    // The final page is the empty list backdrop. Its message is covered
    // by the first populated row. Zoom pages begin after 60 row strips.
    uint8_t i = zoom ? m.view.cursor : m.view.windowStart;
    if (!zoom) drawMenuFrame(bagTabs, m.healMask);
    for (uint8_t y = zoom ? 0 : 1; y < 4 && i < m.view.itemCount; ++y, ++i) {
        const uint8_t index = m.bagIds[i];
        const bool key = m.healMask == Keys;
        const uint8_t count = key ? keyCount : 30;
        const uint8_t strip = zoom ? 2 * count + 4 * index
                                   : index + (i == m.view.cursor ? count : 0);
        FX::readDataBytes((key ? keyArt : kBagArt) + (uint16_t(strip) << 8),
                          Arduboy2Base::sBuffer + (uint16_t(y) << 8),
                          zoom ? 1024 : 256);
        PpGlyph::number(113, zoom ? 2 : y * 16 + 5, key ? 1 : quantity(inv, index));
        if (zoom) break;
    }
}

namespace {
constexpr uint8_t kShopRows = 4;
// Offset-34 healMask byte is unused by the shop page: bit 7 marks the shop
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
    shopFeedback = ShopHint;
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

__attribute__((noinline)) void shopMenuInput(uint8_t edges) {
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
        if (player.coins < price) {
            shopFeedback = ShopPoor;
            return;
        }
        const item::ItemKind kind = static_cast<item::ItemKind>(m.rowKind[row]);
        if (item::inventoryAdd(player.inventory, kind, m.rowId[row], 1) != 1) {
            shopFeedback = ShopFull;
            return;
        }
        shopFeedback = ShopBought;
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
    shopFeedback = ShopHint;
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
