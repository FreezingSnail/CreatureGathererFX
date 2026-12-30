#pragma once

#include <stddef.h>
#include <stdint.h>

#include "../../item/Inventory.hpp"
#include "../../lib/ListView.hpp"
#include "../../lib/uint24.h"
#include "MenuIntent.hpp"

// Shops cache all eight authored rows at entry. Battle healing
// reuses the IDs, and the world bag holds all spendable packed item indices.
struct InventoryMenu {
    ListView view;
    union {
        struct {
            uint8_t rowId[8];
            uint8_t rowKind[8]; // Heal picker caches its open-time quantity here.
            uint8_t rowPrice[8];
        };
        uint8_t bagIds[30];
    };
    // Keep shop state outside bagIds and the field offer overlay.
    // Battle: heal panel base. World: bag tab or open shop ID.
    uint8_t healMask;
};

static_assert(sizeof(InventoryMenu) == 35, "inventory menu cache must remain 35 bytes");
static_assert(offsetof(InventoryMenu, rowId) == 4 && offsetof(InventoryMenu, rowKind) == 12 &&
              offsetof(InventoryMenu, rowPrice) == 20, "shop directory layout");

// Matches one bait pool within a packed FieldSources::fieldChoices row. The picker closes
// before this cache is displayed. The floor becomes the clamped KEEP level.
struct FieldOfferCache {
    uint8_t species[4];
    uint8_t count;
    uint8_t level;
    union { uint8_t maxLevel; uint8_t art; };
};
static_assert(sizeof(FieldOfferCache) == 7 && offsetof(FieldOfferCache, count) == 4 &&
              offsetof(FieldOfferCache, level) == 5 && offsetof(FieldOfferCache, maxLevel) == 6,
              "field choices must match the packed FX layout");

// The world bag, lure picker and shop all own the same row cache while
// open. The field offer takes it over after the picker closes.
union WorldOverlayRows {
    InventoryMenu bag;
    FieldOfferCache field;
};
static_assert(sizeof(WorldOverlayRows) == 35, "shared world overlay must fit the bag page");

// Defined in LureZone.cpp: the host world-test binary links that unit but not
// the menu renderer, so the shared page lives beside the lure picker state.
extern WorldOverlayRows worldOverlayRows;

void inventoryMenuOpen(InventoryMenu &m, const item::Inventory &inv);
void inventoryMenuMove(InventoryMenu &m, const item::Inventory &inv, int8_t delta);
// The bag selection is a visible row. Its packed item index lives at
// bagIds[view.windowStart + index].
// Returns {None, 0} while the bag is empty.
MenuIntent inventoryMenuSelect(const InventoryMenu &m);
void drawInventoryMenu(const InventoryMenu &m, const item::Inventory &inv);

// Battle page: only consumables whose authored effect is Heal are listed, with
// catalog checked at pack time. The opening filter uses resident counts only.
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
// One directory read on open. Scrolling and rendering read no FX metadata. Fresh A buys one unit atomically when
// coins >= price and the bag stack has room; refusals leave wallet/bag intact.
// Fresh B exits. Uses the same up/down/A/B fresh-edge bit encoding.
void shopMenuOpen(uint8_t shopId);
void shopMenuInput(uint8_t edges);
bool shopMenuWorldOpen();
void drawShopMenu();
#if defined(TEST) || defined(FX_READ_COUNTER)
void shopMenuReset();
#endif
