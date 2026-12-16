#include "Inventory.hpp"

namespace item {
namespace {

Inventory *activeBattleInventory = nullptr;
constexpr uint8_t NO_HELD_LURE = 0xFF;
uint8_t heldLureId = NO_HELD_LURE;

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
    return added;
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
