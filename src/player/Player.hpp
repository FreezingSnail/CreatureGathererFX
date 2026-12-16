#pragma once
#include <stdint.h>

#include "../creature/Creature.hpp"
#include "../lib/DataTypes.hpp"
#include "../item/Inventory.hpp"
#include "../item/KeyItems.hpp"

class Player {
    struct caughtCreature {
        uint8_t id;
        uint8_t level;
    };

  public:
    Creature party[3];
    uint8_t creatureHPs[3];
    // Single Player-owned bag. World deposits, the material picker and the v3
    // snapshot all read this one instance; there is no second inventory.
    item::Inventory inventory;
    item::KeyItems keyItems;
    // Canonical zero extension for SaveFile.keyItems[1..3] so the Player bag
    // tail (inventory + keyItems + pad + coins) is one contiguous 37-byte
    // snapshot block matching SaveFile lures..coins.
    uint8_t savePad[3];
    // One-byte wallet lives only in the v3 snapshot (SaveFile.coins, offset
    // 63); no separate save field. Old v3 saves decode coins = 0.
    uint8_t coins;

    uint8_t walletCoins() const { return coins; }
    void walletSet(uint8_t value) { coins = value; }
    bool walletSpend(uint8_t price) {
        if (coins < price) return false;
        coins = static_cast<uint8_t>(coins - price);
        return true;
    }
    void walletGrant(uint8_t amount) {
        const uint16_t total = static_cast<uint16_t>(coins) + amount;
        coins = total > 255 ? 255 : static_cast<uint8_t>(total);
    }

    // caughtCreature storedCreatures[6];

    Player();
    void basic();
    void loadCreature(uint8_t index, uint8_t creatureIndex);
    void setCreature(uint8_t index, CreatureData_t seed);
    // Restore every occupied party member to its derived maximum HP. Empty
    // slots stay empty and boxed instances are never touched. Returns whether
    // any live HP changed.
    bool healParty();
    // Make one party slot a canonical vacancy (see Creature::clearVacancy)
    // and zero its live HP.
    void clearSlot(uint8_t index);
    // Any occupied member with live HP can enter a battle. Empty and
    // all-fainted parties cannot fight.
    bool canFight() const;
    void restore(const Creature *savedParty, const uint8_t *savedHP);
    void storeCreature(uint8_t slot, uint8_t id, uint8_t level);
};