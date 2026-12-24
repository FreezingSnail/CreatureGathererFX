#include "Inventory.hpp"
#include "../save/SaveFile.hpp"
extern SaveFile saveState;

namespace item {
namespace {

Inventory *activeBattleInventory = nullptr;
constexpr uint8_t NO_HELD_LURE = 0xFF;
uint8_t heldLureId = NO_HELD_LURE;
constexpr uint8_t LURE_DESIGN_COUNT = 14;
constexpr uint8_t LURE_ROUTE_COUNT = 38;
constexpr uint8_t ROUTE_BIT_BASE = LURE_DESIGN_COUNT;

bool bookBit(uint8_t bit) {
    if (bit >= sizeof(saveState.lureBookReserved) * 8) return false;
    return saveState.lureBookReserved[bit >> 3] & (1u << (bit & 7));
}

void setBookBit(uint8_t bit) {
    if (bit >= sizeof(saveState.lureBookReserved) * 8) return;
    saveState.lureBookReserved[bit >> 3] |= static_cast<uint8_t>(1u << (bit & 7));
}

uint8_t designForLure(uint8_t id) {
    if (id < 12) return id / LURE_TIER_COUNT;
    if (id < 22) return static_cast<uint8_t>(id - 8);
    return 0xFF;
}

uint8_t *countFor(Inventory &inv, ItemKind kind, uint8_t id) {
    switch (kind) {
        case ItemKind::Lure:
            return id < LURE_COUNT ? &inv.lures[id] : nullptr;
        case ItemKind::Consumable:
            return id < CONSUMABLE_COUNT ? &inv.consumables[id] : nullptr;
        case ItemKind::Key:
            return nullptr;
    }
    return nullptr;
}

const uint8_t *countFor(const Inventory &inv, ItemKind kind, uint8_t id) {
    switch (kind) {
        case ItemKind::Lure:
            return id < LURE_COUNT ? &inv.lures[id] : nullptr;
        case ItemKind::Consumable:
            return id < CONSUMABLE_COUNT ? &inv.consumables[id] : nullptr;
        case ItemKind::Key:
            return nullptr;
    }
    return nullptr;
}

}  // namespace

void setBattleInventory(Inventory *inventory) {
    activeBattleInventory = inventory;
}

Inventory *battleInventory() {
    return activeBattleInventory;
}

void inventoryClear(Inventory &inv) {
    for (uint8_t i = 0; i < LURE_COUNT; ++i) inv.lures[i] = 0;
    for (uint8_t i = 0; i < CONSUMABLE_COUNT; ++i) inv.consumables[i] = 0;
}

uint8_t inventoryCount(const Inventory &inv, ItemKind kind, uint8_t id) {
    const uint8_t *count = countFor(inv, kind, id);
    return count ? *count : 0;
}

void setHeldLure(uint8_t lureId) { heldLureId = lureId; }
uint8_t heldLure() { return heldLureId; }

uint8_t inventorySpendableCount(const Inventory &inv, ItemKind kind, uint8_t id) {
    if (kind == ItemKind::Lure) {
        if (id >= LURE_COUNT) return 0;
        uint8_t count = inv.lures[id];
        if (id == heldLureId && count != 0) --count;
        return count;
    }
    if (kind == ItemKind::Consumable)
        return id < CONSUMABLE_COUNT ? inv.consumables[id] : 0;
    return 0;
}

// Saturates at COUNT_MAX and reports the amount actually stored. The raw total
// includes the held lure, so pickups still stop at the same stack cap.
uint8_t inventoryAdd(Inventory &inv, ItemKind kind, uint8_t id, uint8_t n) {
    uint8_t *count = countFor(inv, kind, id);
    if (!count) return 0;
    const uint8_t room = COUNT_MAX - *count;
    const uint8_t added = n < room ? n : room;
    *count += added;
    if (kind == ItemKind::Lure && added != 0) {
        const uint8_t design = designForLure(id);
        if (design != 0xFF) setBookBit(design);
    }
    return added;
}

void markLureRoute(uint8_t route) {
    if (route < LURE_ROUTE_COUNT) setBookBit(static_cast<uint8_t>(ROUTE_BIT_BASE + route));
}

bool lureRouteUsed(uint8_t route) {
    return route < LURE_ROUTE_COUNT && bookBit(static_cast<uint8_t>(ROUTE_BIT_BASE + route));
}

bool lureFound(uint8_t design) {
    return design < LURE_DESIGN_COUNT && bookBit(design);
}

bool inventoryTake(Inventory &inv, ItemKind kind, uint8_t id, uint8_t n) {
    uint8_t *count = countFor(inv, kind, id);
    if (!count || inventorySpendableCount(inv, kind, id) < n) return false;
    *count -= n;
    return true;
}

uint8_t inventoryNonZeroCount(const Inventory &inv) {
    uint8_t total = 0;
    for (uint8_t i = 0; i < LURE_COUNT; ++i) {
        uint8_t count = inv.lures[i];
        if (i == heldLureId && count != 0) --count;
        total += count != 0;
    }
    for (uint8_t i = 0; i < CONSUMABLE_COUNT; ++i) total += inv.consumables[i] != 0;
    return total;
}

bool inventoryNthNonZero(const Inventory &inv, uint8_t n, ItemKind &kindOut, uint8_t &idOut) {
    // Screen list order: nonzero spendable lures by ascending id, then
    // consumables by ascending id. A held-only stack is omitted everywhere.
    for (uint8_t i = 0; i < LURE_COUNT; ++i) {
        uint8_t count = inv.lures[i];
        if (i == heldLureId && count != 0) --count;
        if (count != 0 && n-- == 0) {
            kindOut = ItemKind::Lure;
            idOut = i;
            return true;
        }
    }
    for (uint8_t i = 0; i < CONSUMABLE_COUNT; ++i) {
        if (inv.consumables[i] && n-- == 0) {
            kindOut = ItemKind::Consumable;
            idOut = i;
            return true;
        }
    }
    return false;
}

}  // namespace item
