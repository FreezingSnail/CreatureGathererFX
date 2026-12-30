#include "InventoryMenu.hpp"
#include "CollectionMenu.hpp"

#include "../ModeState.hpp"
#include "../../item/Inventory.hpp"
#include "../../lib/CreatureLabel.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../lib/Text.hpp"
#include "../../player/Player.hpp"
#include "../../save/SaveFile.hpp"
#include "../PpGlyph.hpp"
#include "../../common.hpp"

extern Player player;

namespace {
enum ShopFeedback : uint8_t { ShopHint, ShopBought, ShopPoor, ShopFull };
ShopFeedback shopFeedback;
constexpr uint8_t kShopOpenBit = 0x80;
constexpr uint24_t shopDirectory = bagTabs + 72UL * 1024;

// The bag and box picker share 35 bytes. The open flag stays outside.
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
// The packer proves that mutually exclusive parcel stages share one live row.
static_assert(keyCount > 0 && keyCount <= sizeof(InventoryMenu::bagIds) + 1 &&
              bagTabs - bagKeys == keyCount * (1536UL + 3), "invalid key directory");
constexpr uint24_t keyArt = bagKeys + 3 * keyCount;

// Keep one shared AVR path for opening and changing tabs.
__attribute__((noinline)) void openBagTab(InventoryMenu &m, const item::Inventory &inv, uint8_t tab) {
    m.view = {0, 3, bagPositions[tab].windowStart, bagPositions[tab].cursor};
    m.healMask = tab;
    if (tab == Keys) {
        m.bagIds[m.view.itemCount++] = 0; // World Map is always available.
        for (uint8_t i = 1; i < keyCount; ++i) {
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

} // namespace

void inventoryMenuOpen(InventoryMenu &m, const item::Inventory &inv) {
    m.view = {0, 3, 0, 0};
    m.healMask = 0;
    for (uint8_t i = 0; i < sizeof(m.bagIds); ++i)
        if (quantity(inv, i)) m.bagIds[m.view.itemCount++] = i;
}

void inventoryMenuOpenHeal(InventoryMenu &m, const item::Inventory &inv) {
    // cgfx-tools verifies that only stacks 0, 1 and 2 heal (16/32/64).
    m.view = {0, 3, 0, 0};
    m.healMask = 8;
    for (uint8_t id = 0; id < 3; ++id) {
        if (!inv.consumables[id]) continue;
        const uint8_t row = m.view.itemCount++;
        m.rowId[row] = id;
        m.rowKind[row] = inv.consumables[id];
        m.healMask += 8u << id;
    }
}

void inventoryMenuMoveHeal(InventoryMenu &m, const item::Inventory &, int8_t delta) {
    listViewMove(m.view, delta);
}

MenuIntent inventoryMenuSelectHeal(const InventoryMenu &m) {
    if (!m.view.itemCount) return {MenuIntentKind::None, 0};
    return {MenuIntentKind::SelectItem, m.rowId[m.view.cursor]};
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

void drawInventoryMenu(const InventoryMenu &m, const item::Inventory &inv) {
    (void)inv;
    const auto &member = battleSession().state().active[0];
    const uint8_t missing = member.maxHp - member.hp;
    drawMenuFrame(bagTabs, m.healMask + 2 * m.view.cursor + !missing);
    if (!m.view.itemCount) return;
    drawText(0, 9, CreatureLabel::address(member.id), CreatureLabel::width, 0);
    PpGlyph::number(85, 11, member.hp);
    PpGlyph::number(106, 11, member.maxHp);
    for (uint8_t i = 0; i < m.view.itemCount; ++i)
        PpGlyph::number(65, 19 + 9 * i, m.rowKind[i]);
    if (!missing) return;
    const uint8_t amount = 16u << m.rowId[m.view.cursor];
    const uint8_t gain = missing < amount ? missing : amount;
    PpGlyph::number(18, 47, member.hp);
    PpGlyph::number(42, 47, member.hp + gain);
    PpGlyph::number(85, 47, gain);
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
    // Empty tabs have dedicated full frames. A ready party can Gather,
    // while the guide at flag_gift still has the first lure for a new player.
    if (!m.view.itemCount) {
        uint8_t frame = 3 + m.healMask;
        if (m.healMask == Lures && storyBit(1)) frame = 7 - player.canFight();
        drawMenuFrame(bagTabs, frame);
        return;
    }
    if (zoom && m.healMask == Keys && !m.view.cursor) {
        drawWorldMap();
        return;
    }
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

void shopMenuOpen(uint8_t shopId) {
    InventoryMenu &m = worldOverlayRows.bag;
    // One packed directory entry installs ListView, IDs, kinds and prices.
    FxRead::bytes(shopDirectory + uint16_t(shopId) * 32, reinterpret_cast<uint8_t *>(&m), 28);
    FxReadCounter::transitionCurrent();
    m.healMask = kShopOpenBit | shopId;
    shopFeedback = ShopHint;
}

__attribute__((noinline)) void shopMenuInput(uint8_t edges) {
    InventoryMenu &m = worldOverlayRows.bag;
    if (edges & INVENTORY_MENU_B) {
        m.healMask = 0;
        return;
    }
    if (edges & INVENTORY_MENU_A) {
        if (m.view.itemCount == 0) return;
        const uint8_t row = m.view.cursor;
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
    if (edges & INVENTORY_MENU_UP)
        listViewMove(m.view, -1);
    else if (edges & INVENTORY_MENU_DOWN)
        listViewMove(m.view, 1);
    else
        return;
    shopFeedback = ShopHint;
}

bool shopMenuWorldOpen() {
    return worldOverlayRows.bag.healMask & kShopOpenBit;
}

#if defined(TEST) || defined(FX_READ_COUNTER)
void shopMenuReset() { worldOverlayRows.bag.healMask = 0; }
#endif

void drawShopMenu() {
    if (!shopMenuWorldOpen()) return;
    const InventoryMenu &m = worldOverlayRows.bag;
    const uint8_t start = m.view.windowStart;
    const uint8_t slot = 3 * start + m.view.cursor; // window * 4 + visible row
    drawMenuFrame(bagTabs, 73 + 80 * (m.healMask & 7) + 4 * slot + shopFeedback);
    PpGlyph::number(82, 2, player.coins);
    for (uint8_t i = start; i < start + 4 && i < m.view.itemCount; ++i) {
        const auto kind = static_cast<item::ItemKind>(m.rowKind[i]);
        PpGlyph::number(71, 13 + (i - start) * 10, item::inventoryCount(player.inventory, kind, m.rowId[i]));
    }
}
