#pragma once

#include <stdint.h>

#include "ItemIds.hpp"

namespace item {

struct Inventory {
    uint8_t lures[LURE_COUNT];
    uint8_t consumables[CONSUMABLE_COUNT];
};

static_assert(sizeof(Inventory) == 32, "inventory count storage is part of the save format");

void inventoryClear(Inventory &inv);
uint8_t inventoryCount(const Inventory &inv, ItemKind kind, uint8_t id);
// One lure reserved by an active lure station stays in the saved total but is
// not spendable anywhere (picker rows, box commit, future fishing take paths).
void setHeldLure(uint8_t lureId);
uint8_t heldLure();
uint8_t inventorySpendableCount(const Inventory &inv, ItemKind kind, uint8_t id);
uint8_t inventoryAdd(Inventory &inv, ItemKind kind, uint8_t id, uint8_t n);
bool inventoryTake(Inventory &inv, ItemKind kind, uint8_t id, uint8_t n);
// Persistent lure book ledger: design IDs 0..13 and route IDs 0..37.
void markLureRoute(uint8_t route);
bool lureRouteUsed(uint8_t route);
bool lureFound(uint8_t design);
// Battle resolution consumes the currently wired inventory. Player inventory
// migration owns installing this pointer; null means the action is refused.
void setBattleInventory(Inventory *inventory);
Inventory *battleInventory();

uint8_t inventoryNonZeroCount(const Inventory &inv);
// O(32), intended for menu open and scrolling, never per frame.
bool inventoryNthNonZero(const Inventory &inv, uint8_t n, ItemKind &kindOut, uint8_t &idOut);

}  // namespace item
