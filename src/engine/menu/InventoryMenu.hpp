#pragma once

#include <stddef.h>
#include <stdint.h>

#include "../../item/Inventory.hpp"
#include "../../lib/ListView.hpp"
#include "../../lib/uint24.h"
#include "MenuIntent.hpp"

// Shop, treasure and battle healing cache four labels. The world bag
// instead caches every spendable packed item index for its frozen lifetime.
struct InventoryMenu {
    ListView view;
    union {
        struct {
            uint8_t rowId[4];
            uint8_t rowKind[4];
            uint24_t rowName[4][2];
        };
        uint8_t bagIds[30];
    };
    // Heal pages store each row's name-part count; the shop page overlays
    // the same 4 bytes with its cached row prices (1..255). The byte at offset
    // 40 is the bag page's healMask; the shop never reads it.
    union {
        uint8_t rowParts[4];
        uint8_t rowPrice[4];
    };
    // Battle Heal-only page filter: one bit per consumable id. Built on open.
    uint8_t healMask;
};

// AVR layout: 4 ListView + 4 ids + 4 kinds + 24 address bytes + 4 parts + filter.
#ifdef __AVR__
static_assert(sizeof(InventoryMenu) == 41, "inventory menu cache must remain 41 bytes");
#else
static_assert(sizeof(InventoryMenu) == 52, "host uint24_t padding must remain understood");
#endif

// The box lure picker's five-row name cache (35 B on AVR). It is declared
// here, beside the inventory cache, so both owners share one row page.
struct LurePickerRowCache {
    uint8_t id[5];
    uint24_t name[5][2];
};

// Matches one packed FieldSources::fieldChoices row. The picker closes
// before this cache is displayed. The floor becomes the clamped KEEP level.
struct FieldOfferCache {
    uint8_t species[30];
    uint8_t count;
    uint8_t level;
    uint8_t maxLevel;
};
static_assert(sizeof(FieldOfferCache) == 33 && offsetof(FieldOfferCache, count) == 30 &&
              offsetof(FieldOfferCache, level) == 31 && offsetof(FieldOfferCache, maxLevel) == 32,
              "field choices must match the packed FX layout");

// Mutually exclusive world overlays share one page: the root menu's BAG page
// (InventoryMenu, also reused to cache the shop list rows), the shop list page
// and the box lure picker rows. WorldEngine dispatches the picker/shop first
// and returns before the root menu accepts edges, and the root menu owns every
// edge while its BAG page is up, so interaction can never open one over
// another. Both owners rebuild their whole page on open (inventoryMenuOpen /
// openPicker / shopMenuOpen), so inactive bytes are never shown.
// The picker cursor/window/count and the bag/root/page flags stay outside.
union WorldOverlayRows {
    InventoryMenu bag;
    LurePickerRowCache lure;
    FieldOfferCache field;
};
#ifdef __AVR__
static_assert(sizeof(LurePickerRowCache) == 35,
              "lure picker rows must fit the 41-byte shared page");
static_assert(sizeof(WorldOverlayRows) == 41,
              "shared world overlay page must remain the 41-byte bag page");
#else
static_assert(sizeof(LurePickerRowCache) == 48,
              "host uint24_t padding must remain understood");
static_assert(sizeof(WorldOverlayRows) == 52,
              "host shared overlay page tracks InventoryMenu");
#endif
static_assert(offsetof(WorldOverlayRows, bag) == 0,
              "bag page must start the shared row storage");
static_assert(offsetof(WorldOverlayRows, lure) == 0,
              "lure rows must overlay the bag page");

// Defined in LureZone.cpp: the host world-test binary links that unit but not
// the menu renderer, so the shared page lives beside the lure picker state.
extern WorldOverlayRows worldOverlayRows;

uint8_t itemPartWidth(item::ItemKind kind, uint8_t id, uint8_t part);
void cacheTreasureRow(uint8_t reward);
void inventoryMenuOpen(InventoryMenu &m, const item::Inventory &inv);
void inventoryMenuMove(InventoryMenu &m, const item::Inventory &inv, int8_t delta);
// The bag selection is a visible row. Its packed item index lives at
// bagIds[view.windowStart + index].
// Returns {None, 0} while the bag is empty.
MenuIntent inventoryMenuSelect(const InventoryMenu &m);
void drawInventoryMenu(const InventoryMenu &m, const item::Inventory &inv);

// Battle page: only consumables whose authored effect is Heal are listed, with
// non-Heal rows skipped so a mixed bag never aliases a visible row. Open and
// scroll build/resolve the cached rows (transition reads); draw never does.
void inventoryMenuOpenHeal(InventoryMenu &m, const item::Inventory &inv);
void inventoryMenuMoveHeal(InventoryMenu &m, const item::Inventory &inv, int8_t delta);
MenuIntent inventoryMenuSelectHeal(const InventoryMenu &m);

// --- World bag overlay ----------------------------------------------------
// Fresh-edge bits match the world picker's edge encoding (up, down, A, B) so
// WorldEngine passes one sampled edge set to either overlay.
constexpr uint8_t INVENTORY_MENU_UP = 1u << 0;
constexpr uint8_t INVENTORY_MENU_DOWN = 1u << 1;
constexpr uint8_t INVENTORY_MENU_A = 1u << 2;
constexpr uint8_t INVENTORY_MENU_B = 1u << 3;

constexpr uint8_t INVENTORY_MENU_LEFT = 1u << 4;
constexpr uint8_t INVENTORY_MENU_RIGHT = 1u << 5;

// Frozen-world bag page. A fresh B opens only while the world is idle; A
// inspects without taking an item; B backs out one level. Returns true while the overlay
// owns the world frame so the caller must not step or interact.
bool inventoryMenuWorldInput(uint8_t edges, bool worldIdle, const item::Inventory &inv);
bool inventoryMenuWorldOpen();
void inventoryMenuWorldDraw(const item::Inventory &inv);

// --- SS-2 shop list overlay ------------------------------------------------
// Transition-only reads of Shops rows/names on open and window scroll; draw
// and steady input read no FX metadata. Fresh A buys one unit atomically when
// coins >= price and the bag stack has room; refusals leave wallet/bag intact.
// Fresh B exits. Uses the same up/down/A/B fresh-edge bit encoding.
void shopMenuOpen(uint8_t shopId);
void shopMenuInput(uint8_t edges);
bool shopMenuWorldOpen();
void drawShopMenu();
#if defined(TEST) || defined(FX_READ_COUNTER)
void shopMenuReset();
#endif
