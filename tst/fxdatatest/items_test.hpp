#pragma once

#include <avr/pgmspace.h>
#include <string.h>

#include "fxtest.hpp"
#include "generated/reward_data.hpp"
#include "src/fxdata.h"
#include "src/item/ItemNames.hpp"
#include "src/lib/FxRead.hpp"

namespace {

static_assert(sizeof(uint24_t) == 3, "FX addresses must stay three bytes");

inline void expect_uint24_bytes(FxTest &test, const uint24_t &actual,
                                const uint24_t &expected,
                                const __FlashStringHelper *label, uint8_t index) {
    uint8_t actualBytes[3];
    uint8_t expectedBytes[3];
    memcpy(actualBytes, &actual, sizeof(actualBytes));
    memcpy(expectedBytes, &expected, sizeof(expectedBytes));
    for (uint8_t byte = 0; byte < sizeof(actualBytes); ++byte) {
        test.expectEqIdx(actualBytes[byte], expectedBytes[byte], label, index);
    }
}

inline void test_consumable_records(FxTest &test) {
    // Literal values from data/consumables.csv; ItemKind values are None=0,
    // Heal=1, Cure=2, and Charge=3.
    static const uint8_t expectedKinds[] PROGMEM = {1, 1, 1, 2, 2, 2, 3, 3};
    static const uint8_t expectedArgs[] PROGMEM = {16, 32, 64, 1, 2, 3, 16, 32};

    uint24_t recordAddress = consumable_table;
    for (uint8_t index = 0; index < 8; ++index) {
        const uint24_t expectedAddress = consumable_table +
            static_cast<uint16_t>(index) * 2;
        expect_uint24_bytes(test, recordAddress, expectedAddress,
                            F("consumable_table record address"), index);

        uint8_t record[2];
        FX::readDataBytes(recordAddress, record, sizeof(record));
        test.expectEqIdx(record[0], pgm_read_byte(expectedKinds + index),
                         F("consumable kind"), index);
        test.expectEqIdx(record[1], pgm_read_byte(expectedArgs + index),
                         F("consumable arg"), index);
        recordAddress += 2;
    }
}

inline void test_item_name_tables(FxTest &test) {
    for (uint8_t id = 0; id < 22; ++id) {
        const item::ItemName name = item::itemNameAddr(item::ItemKind::Lure, id);
        test.expectEq(name.parts, 1, F("lure has one fixed-width label"));
        expect_uint24_bytes(test, name.part[0], lureItemLabels + id * 160,
                            F("lure label row"), id);
        test.expectEq(name.part[1], 0, F("lure second part is empty"));
    }
    for (uint8_t id = 0; id < item::CONSUMABLE_COUNT; ++id) {
        const item::ItemName name = item::itemNameAddr(item::ItemKind::Consumable, id);
        test.expectEq(name.parts, 1, F("consumable has one fixed-width label"));
        expect_uint24_bytes(test, name.part[0], lureItemLabels + (22 + id) * 160,
                            F("consumable label row"), id);
    }
}

inline void test_reward_mapping(FxTest &test) {
    // jp8.11.3: the packed Rewards mapping must match the model fixture. Names
    // are symbolic so a field reorder moves both sides together; the sentinel
    // and item layout prove the ordinary-wild material resolves to one tier-2
    // lure inside the four supported lure-zone groups.
    constexpr uint8_t speciesCount = RewardFixture::speciesCount;
    static_assert(speciesCount > 0, "reward mapping must cover the roster");
    constexpr uint8_t kChunk = 16;
    uint8_t actual[kChunk];
    uint8_t expected[kChunk];

    for (uint8_t base = 0; base < speciesCount; base = static_cast<uint8_t>(base + kChunk)) {
        const uint8_t remaining = static_cast<uint8_t>(speciesCount - base);
        const uint8_t n = remaining < kChunk ? remaining : kChunk;
        FX::readDataBytes(Rewards::materialItem + base, actual, n);
        memcpy_P(expected, RewardFixture::materialItem + base, n);
        for (uint8_t i = 0; i < n; ++i) {
            test.expectEqIdx(actual[i], expected[i], F("reward.materialItem"), i);
            if (actual[i] != 0xFF) {
                test.expectEqIdx(actual[i] < 24, true, F("reward.materialRange"), i);
                test.expectEqIdx(static_cast<uint8_t>(actual[i] / 3) < 4, true,
                                 F("reward.materialType"), i);
                const uint8_t species = base + i;
                const uint8_t tier = species == 40 ? 1 : 2; // Conelet yields Fine Water.
                test.expectEqIdx(static_cast<uint8_t>(actual[i] % 3), tier,
                                 F("reward.materialTier"), species);
            }
        }
        FX::readDataBytes(Rewards::materialCount + base, actual, n);
        memcpy_P(expected, RewardFixture::materialCount + base, n);
        for (uint8_t i = 0; i < n; ++i) {
            test.expectEqIdx(actual[i], expected[i], F("reward.materialCount"), i);
        }
    }

    // Selected heal rewards are valid consumable ids.
    constexpr uint8_t healCount = RewardFixture::healRewardCount;
    static_assert(healCount > 0, "selected heal rewards must not be empty");
    uint8_t healActual[healCount];
    uint8_t healExpected[healCount];
    FX::readDataBytes(Rewards::healItem, healActual, healCount);
    memcpy_P(healExpected, RewardFixture::healItem, healCount);
    for (uint8_t i = 0; i < healCount; ++i) {
        test.expectEqIdx(healActual[i], healExpected[i], F("reward.healItem"), i);
        test.expectEqIdx(healActual[i] < 8, true, F("reward.healRange"), i);
    }
    FX::readDataBytes(Rewards::healCount, healActual, healCount);
    memcpy_P(healExpected, RewardFixture::healCount, healCount);
    for (uint8_t i = 0; i < healCount; ++i) {
        test.expectEqIdx(healActual[i], healExpected[i], F("reward.healCount"), i);
    }
}

} // namespace

inline void test_items(FxTest &test) {
    test_consumable_records(test);
    test_item_name_tables(test);
    test_reward_mapping(test);

    // Common/special IDs and consumables each resolve one raw label address.
    test.expectEq(item::itemNameAddr(item::ItemKind::Lure, 22).parts, 0,
                  F("spare lure ID has no name"));
}
