#pragma once

#include <string.h>

#include "fxtest.hpp"
#include "frame_budget_test.hpp"
#include "generated/rawread_data.hpp"
#include "src/fxdata.h"
#include "src/lib/ReadData.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/Journal.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"
#include "src/save/StoreRecord.hpp"
#include "src/creature/Creature.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/world/LureZone.hpp"

// Keep snapshot-heavy device cases in separate stack frames. Inlining them
// together can exhaust the ATmega32U4 stack with 176-byte checkpoints.
// Device mirror of the host v15 save suite. It proves the 176-byte snapshot plus
// 128-slot store contract (docs/m1-storage.md) against the real FX save flash
// backend instead of the host fake. The write limiter below swaps counting
// wrappers into the mutable backend so the same interruption offsets that the
// host suite cuts can also be exercised here.
namespace save_fx_test_detail {

// One save's byte-write budget, derived from the published layout so a snapshot
// or capacity change moves the cut boundaries with it: erase 4096 + snapshot +
// 128 records + 14-byte header + 2-byte commit, then the journal erase.
constexpr int32_t SAVE_ERASE_CUT = 4096;
constexpr int32_t SAVE_SNAPSHOT_END_CUT = SAVE_ERASE_CUT + SAVE_SNAPSHOT_BYTES;
constexpr int32_t SAVE_MID_RECORD_CUT = SAVE_SNAPSHOT_END_CUT + 64;
constexpr int32_t SAVE_RECORDS_END_CUT = SAVE_SNAPSHOT_END_CUT + STORE_CAPACITY * STORE_RECORD_BYTES;
constexpr int32_t SAVE_HEADER_END_CUT = SAVE_RECORDS_END_CUT + 14;
constexpr int32_t SAVE_COMMIT_CUT = SAVE_HEADER_END_CUT + 2;
constexpr int32_t SAVE_SEQUENCE_END_CUT = SAVE_COMMIT_CUT + 4096;

int32_t writeLimit = -1;
void (*baseErase)(uint16_t) = nullptr;
void (*baseWrite)(uint32_t, const uint8_t *, uint16_t) = nullptr;

void limitedErase(uint16_t page)
{
    if (writeLimit == 0) return;
    baseErase(page);
    if (writeLimit > 0) writeLimit -= writeLimit >= 4096 ? 4096 : writeLimit;
}

void limitedWrite(uint32_t addr, const uint8_t *data, uint16_t len)
{
    if (writeLimit == 0) return;
    uint16_t count = len;
    if (writeLimit > 0 && static_cast<uint32_t>(writeLimit) < count)
        count = static_cast<uint16_t>(writeLimit);
    baseWrite(addr, data, count);
    if (writeLimit > 0) writeLimit -= count;
}

void cutBegin(int32_t limit)
{
    baseErase = flash.eraseSector;
    baseWrite = flash.writeBytes;
    flash.eraseSector = limitedErase;
    flash.writeBytes = limitedWrite;
    writeLimit = limit;
}

void cutEnd()
{
    flash.eraseSector = baseErase;
    flash.writeBytes = baseWrite;
    writeLimit = -1;
}

// Clear both checkpoint sectors, then reset the store runtime. The journal
// sector is erased by storeFresh; the packed FX data image is never touched.
void eraseSaves()
{
    // Wait after each erase: the FX flash ignores a command issued while the
    // previous erase is still in flight.
    const uint16_t pages[] = {32, 48}; // save_store_a 0x2000, save_store_b 0x3000
    for (uint8_t i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
}

// Test-only fixture: stream one valid checkpoint into the erased spare sector
// with a chosen generation, preserving every body byte. The bare header carries
// no checksum, so only the generation word needs patching.
void copyCheckpointWithGeneration(uint16_t fromBase, uint16_t toBase, uint16_t generation)
{
    constexpr uint16_t STORE_BYTES = 192 + STORE_CAPACITY * 8;
    uint8_t chunk[64];
    for (uint16_t at = 0; at < STORE_BYTES; at += 64) {
        const uint16_t count = static_cast<uint16_t>(
            at + 64 <= STORE_BYTES ? 64 : STORE_BYTES - at);
        flash.readBytes(fromBase + at, chunk, count);
        if (at == 0) {
            chunk[4] = static_cast<uint8_t>(generation);
            chunk[5] = static_cast<uint8_t>(generation >> 8);
        }
        flash.writeBytes(toBase + at, chunk, count);
        FX::waitWhileBusy();
    }
}

// Compare a recovered 176-byte snapshot field-by-field through the production
// wire encoder, in bounded chunks so no second snapshot lives on the stack.
void expectSnapshot(FxTest &test, const SaveFile &want, const SaveFile &got)
{
    for (uint8_t at = 0; at < SAVE_SNAPSHOT_BYTES; at += 32) {
        uint8_t a[32], b[32];
        const uint8_t count = SAVE_SNAPSHOT_BYTES - at < 32 ? SAVE_SNAPSHOT_BYTES - at : 32;
        saveFileEncode(want, at, a, count);
        saveFileEncode(got, at, b, count);
        for (uint8_t i = 0; i < count; ++i)
            test.expectEq(b[i], a[i], F("snapshot byte matches authority"));
    }
}


void fresh() { eraseSaves(); storeFresh(); }

SaveFile snapshot(uint16_t location = 0)
{
    SaveFile state = {};
    state.playerLocation = location;
    memset(state.partySlots, 255, 3);
    return state;
}

StoreRecord creature(uint16_t exp = 27)
{
    StoreRecord record = {};
    record.id = 0;
    record.exp = exp;
    record.attackMask = 2;
    return record;
}

SaveStep save(SaveFile &state)
{
    saveBegin();
    SaveStep result = SaveStep::Idle;
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
        result = saveStepAdvance(state);
        FX::waitWhileBusy();
    }
    return result;
}

uint8_t saveByte(uint24_t address)
{
    uint8_t byte = 0;
    flash.readBytes(address, &byte, 1);
    return byte;
}

JournalRecord journalRecord(uint8_t value, uint16_t slot = 0,
                            LogOp op = LogOp::StoreAdd)
{
    JournalRecord result = {};
    result.seq = 1;
    result.op = static_cast<uint8_t>(op);
    result.slot = slot;
    for (uint8_t i = 0; i < sizeof(result.payload); ++i) {
        result.payload[i] = static_cast<uint8_t>(value + i);
    }
    return result;
}

uint8_t replayedPayload = 0;
void replay(const JournalRecord &record) { replayedPayload = record.payload[0]; }

// NOR-safe in-place corruption: clears the masked bits of one byte. Both AND
// and overwrite flash write models produce the same written value.
void clearByteBits(uint24_t address, uint8_t mask)
{
    uint8_t byte = 0;
    flash.readBytes(address, &byte, 1);
    byte = static_cast<uint8_t>(byte & mask);
    flash.writeBytes(address, &byte, 1);
}

void expectPixel(FxTest &test, int16_t x, int16_t y, uint8_t expected,
                 const __FlashStringHelper *label)
{
    const uint8_t *buffer = arduboy.getBuffer();
    const uint16_t index = static_cast<uint16_t>(x + (y / 8) * WIDTH);
    const uint8_t mask = static_cast<uint8_t>(1 << (y % 8));
    test.expectEq((buffer[index] & mask) != 0, expected, label);
}
} // namespace save_fx_test_detail

// The on-flash 16-byte journal record format and separate log sector are part
// of the save contract even though the snapshot no longer carries a checksum.
inline __attribute__((noinline)) void test_saveJournalLayout(FxTest &test)
{
    using namespace save_fx_test_detail;
    journalErase();
    while (flash.busy()) {}
    JournalRecord added = journalRecord(0x47, 0x0102, LogOp::StoreAdd);
    JournalRecord removed = journalRecord(0x88, 1, LogOp::StoreRemove);
    test.expectEq(journalAppend(added), true, F("journal add appends in log sector"));
    test.expectEq(journalAppend(removed), true, F("journal remove appends in log sector"));
    test.expectEq(saveByte(save_log), added.seq, F("journal stores sequence first"));
    test.expectEq(saveByte(save_log + 1), static_cast<uint8_t>(LogOp::StoreAdd),
                  F("journal stores op"));
    test.expectEq(saveByte(save_log + 2), static_cast<uint8_t>(2), F("journal slot low byte"));
    test.expectEq(saveByte(save_log + 3), static_cast<uint8_t>(1), F("journal slot high byte"));
    for (uint8_t i = 0; i < sizeof(added.payload); ++i) {
        test.expectEq(saveByte(save_log + 4 + i), added.payload[i],
                      F("journal stores full payload"));
    }
    test.expectEq(saveByte(save_log + JOURNAL_RECORD_BYTES), removed.seq,
                  F("journal second record has 16-byte stride"));
    test.expectEq(saveByte(save_log + JOURNAL_RECORD_BYTES + 15), static_cast<uint8_t>(0xa5),
                  F("journal publish marker"));
    test.expectEq(journalCount(), static_cast<uint16_t>(2), F("journal count sector 1"));
    replayedPayload = 0;
    test.expectEq(journalReplay(replay), static_cast<uint16_t>(2),
                  F("journal replays add and remove"));
    test.expectEq(replayedPayload, static_cast<uint8_t>(0x88),
                  F("journal replay reaches final record"));
}

inline __attribute__((noinline)) void test_saveCheckpointCollection(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    SaveFile state = snapshot(0x1234);
    StoreRecord record = creature();
    uint8_t slot = 255;
    test.expectEq(storeAdd(record, slot), true, F("first instance add"));
    test.expectEq(slot, 0, F("first stable slot"));
    test.expectEq(storeAssign(0, slot, 17), true, F("party references instance"));
    record.exp = 125;
    test.expectEq(storeAdd(record, slot), true, F("duplicate species add"));
    test.expectEq(slot, 1, F("duplicate owns separate slot"));
    test.expectEq(storeRead(127, record), true, F("last empty slot readable"));
    test.expectEq(record.id, 255, F("empty is canonical tombstone"));
    test.expectEq(storeRead(128, record), false, F("out of range refused"));
    test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                  F("coherent save completes"));
    test.expectEq(saveByte(save_store_a + 9), static_cast<uint8_t>(0),
                  F("cleanup bit clear after journal verification"));
    SaveFile loaded = snapshot();
    test.expectEq(storeBoot(loaded), true, F("power cycle selects checkpoint"));
    test.expectEq(loaded.playerLocation, 0x1234, F("snapshot location shares checkpoint"));
    test.expectEq(loaded.partySlots[0], 0, F("party stable reference restored"));
    test.expectEq(loaded.partyHP[0], 17, F("assignment HP restored explicitly"));
    test.expectEq(storeRead(1, record), true, F("duplicate restored"));
    test.expectEq(record.exp, 125, F("duplicate experience retained"));
    Creature instance;
    instance.load(record);
    test.expectEq(instance.level, levelFromExp(125), F("derived level restored"));
    test.expectEq(journalCount(), static_cast<uint16_t>(0),
                  F("journal erased after coherent publication"));
    test.expectEq(storeAssign(0, 1, 11), true, F("new occupant carries explicit HP"));
    test.expectEq(storePartyHP(0), 11, F("old occupant HP is replaced"));
    test.expectEq(storeAssign(1, 1, 11), true, F("duplicate reference accepted (tests own validation)"));
    test.expectEq(storeAssign(0, 255, 1), true, F("unassignment accepted (tests own validation)"));
    test.expectEq(storeAssign(0, 1, 255), true, F("above-max HP accepted (tests own validation)"));
    test.expectEq(storeBoot(loaded), true, F("reboot clears the journal and replays nothing"));
    test.expectEq(loaded.partySlots[0], 0, F("unsaved assignment is lost on reboot"));
    test.expectEq(loaded.partyHP[0], 17, F("snapshot HP stays authoritative after reboot"));
    test.expectEq(storeRemove(1), true, F("party slot removal accepted (tests own validation)"));
    test.expectEq(storeRecordAddr(save_store_a, 127), save_store_a + 1208,
                  F("slot127 starts at1216 minus8"));
}

inline __attribute__((noinline)) void test_saveBoxedInstanceHP(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    SaveFile state = snapshot();
    StoreRecord ko = creature(27), duplicate = creature(30);
    ko.hpEncoded = 1; duplicate.hpEncoded = 19;
    uint8_t slot0 = 255, slot1 = 255;
    test.expectEq(storeAdd(ko, slot0), true, F("add KO instance"));
    test.expectEq(storeAdd(duplicate, slot1), true, F("add injured duplicate"));
    test.expectEq(storeInstanceHP(ko), 0, F("encoded one means KO"));
    test.expectEq(storeInstanceHP(duplicate), 18, F("duplicate HP decodes independently"));
    StoreRecord fullRecord = creature();
    Creature full;
    full.load(fullRecord);
    test.expectEq(storeInstanceHP(fullRecord), full.hp, F("zero defaults to full"));
    test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                  F("boxed HP checkpoint completes"));
    test.expectEq(saveByte(save_store_a + 192 + 7), 1, F("KO encoding checkpointed"));
    test.expectEq(saveByte(save_store_a + 200 + 7), 19, F("duplicate encoding checkpointed"));
    SaveFile loaded = snapshot();
    test.expectEq(storeBoot(loaded), true, F("boxed HP checkpoint reboots"));
    StoreRecord restored = {};
    test.expectEq(storeRead(slot0, restored), true, F("KO instance reloads"));
    test.expectEq(storeInstanceHP(restored), 0, F("KO survives checkpoint"));
    test.expectEq(storeRead(slot1, restored), true, F("duplicate reloads"));
    test.expectEq(storeInstanceHP(restored), 18, F("duplicate HP survives checkpoint"));

    test.expectEq(storeAssign(0, slot0, 12), true, F("assign instance with current HP"));
    test.expectEq(static_cast<uint8_t>(save(loaded)), static_cast<uint8_t>(SaveStep::Done),
                  F("assignment snapshot publishes"));
    restored = creature(); // Legacy byte 7 is zero.
    test.expectEq(storeWrite(slot0, restored), true, F("append full-HP record update"));
    test.expectEq(storeBoot(loaded), true, F("reboot clears the journal"));
    test.expectEq(loaded.partyHP[0], 12, F("unsaved record update is lost on reboot"));
    restored.hpEncoded = 8;
    test.expectEq(storeWrite(slot0, restored), true, F("append encoded record update"));
    test.expectEq(storeBoot(loaded), true, F("reboot clears the journal again"));
    test.expectEq(loaded.partyHP[0], 12, F("unsaved HP update is lost on reboot"));
    test.expectEq(storeAssign(0, slot0, 5), true, F("append later party assignment"));
    test.expectEq(storeBoot(loaded), true, F("reboot clears the journal a third time"));
    test.expectEq(loaded.partyHP[0], 12, F("unsaved assignment is lost on reboot"));
}

inline __attribute__((noinline)) void test_saveBoxedHPPublicationCuts(FxTest &test)
{
    using namespace save_fx_test_detail;
    const int32_t cuts[] = {0, SAVE_ERASE_CUT, SAVE_MID_RECORD_CUT, SAVE_HEADER_END_CUT - 8,
                            SAVE_COMMIT_CUT - 1, SAVE_COMMIT_CUT, SAVE_COMMIT_CUT + 10,
                            SAVE_SEQUENCE_END_CUT, SAVE_SEQUENCE_END_CUT + 1};
    for (uint8_t c = 0; c < sizeof(cuts) / sizeof(cuts[0]); ++c) {
        fresh();
        SaveFile state = snapshot();
        StoreRecord member = creature(); member.hpEncoded = 13;
        uint8_t slot = 255;
        test.expectEq(storeAdd(member, slot), true, F("seed HP instance"));
        test.expectEq(storeAssign(0, slot, 12), true, F("seed snapshot HP"));
        test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                      F("baseline HP checkpoint"));
        member.hpEncoded = 8;
        test.expectEq(storeWrite(slot, member), true, F("publish newer HP to journal"));
        cutBegin(cuts[c]); save(state); cutEnd();
        SaveFile loaded = snapshot();
        test.expectEq(storeBoot(loaded), true, F("HP cut reboots"));
        const uint8_t committed = cuts[c] >= SAVE_COMMIT_CUT ? 7 : 12;
        test.expectEq(loaded.partyHP[0], committed, F("party HP follows checkpoint authority"));
        StoreRecord restored = {};
        test.expectEq(storeRead(slot, restored), true, F("cut record readable"));
        test.expectEq(storeInstanceHP(restored), committed, F("record HP follows checkpoint authority"));
        test.expectEq(storeBootFailed(), false, F("HP cut remains recoverable"));
    }

    fresh();
    SaveFile state = snapshot();
    StoreRecord member = creature(); member.hpEncoded = 13;
    uint8_t slot = 255;
    test.expectEq(storeAdd(member, slot), true, F("seed dirty-tail instance"));
    test.expectEq(storeAssign(0, slot, 12), true, F("seed dirty-tail HP"));
    test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                  F("dirty-tail baseline checkpoint"));
    member.hpEncoded = 8;
    cutBegin(15);
    test.expectEq(storeWrite(slot, member), true, F("torn HP write is accepted"));
    cutEnd();
    test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                  F("explicit save folds the torn pending record"));
    SaveFile loaded = snapshot();
    test.expectEq(storeBoot(loaded), true, F("dirty-tail save reboots"));
    test.expectEq(loaded.partyHP[0], 7, F("pending record HP folds into the checkpoint"));
    StoreRecord restored = {};
    test.expectEq(storeRead(slot, restored), true, F("dirty-tail record readable"));
    test.expectEq(storeInstanceHP(restored), 7, F("folded record HP agrees with the pending write"));
}

inline __attribute__((noinline)) void test_saveControllerCaptureHPCuts(FxTest &test)
{
    using namespace save_fx_test_detail;
    const int32_t cuts[] = {SAVE_COMMIT_CUT - 1, SAVE_COMMIT_CUT};
    for (uint8_t c = 0; c < sizeof(cuts) / sizeof(cuts[0]); ++c) {
        fresh();
        SaveFile state = snapshot();
        StoreRecord member = creature(); member.hpEncoded = 13;
        uint8_t slot = 255;
        test.expectEq(storeAdd(member, slot), true, F("seed full-log party instance"));
        test.expectEq(storeAssign(0, slot, 12), true, F("seed full-log snapshot HP"));
        test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                      F("full-log baseline checkpoint"));
        member.hpEncoded = 0;
        for (uint16_t i = 0; i < JOURNAL_CAPACITY; ++i) {
            JournalRecord log = {};
            log.seq = static_cast<uint8_t>(i);
            log.op = static_cast<uint8_t>(LogOp::StoreAdd);
            log.slot = slot;
            storeRecordEncode(member, log.payload);
            uint8_t bytes[JOURNAL_RECORD_BYTES];
            test.expectEq(journalEncode(log, bytes), true, F("encode full-journal record"));
            flash.writeBytes(save_log + i * JOURNAL_RECORD_BYTES, bytes, sizeof(bytes));
            FX::waitWhileBusy();
        }
        test.expectEq(journalCount(), JOURNAL_CAPACITY, F("journal contains all 256 records"));
        player = Player(); player.party[0].load(member); player.creatureHPs[0] = 7;
        cutBegin(cuts[c]);
        SaveController::begin(GameState_t::WORLD);
        test.expectEq(journalCount(), JOURNAL_CAPACITY,
                      F("HP-only capture does not consume full journal capacity"));
        for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
            SaveController::advance();
            FX::waitWhileBusy();
        }
        cutEnd();
        SaveFile loaded = snapshot();
        test.expectEq(storeBoot(loaded), true, F("full-log capture cut reboots"));
        const uint8_t expected = cuts[c] >= SAVE_COMMIT_CUT ? 7 : 12;
        test.expectEq(loaded.partyHP[0], expected, F("capture HP follows checkpoint commit"));
        StoreRecord restored = {};
        test.expectEq(storeRead(slot, restored), true, F("full-log record readable"));
        if (cuts[c] >= SAVE_COMMIT_CUT)
            test.expectEq(restored.hpEncoded, 8, F("committed capture mirrors record HP"));
    }

    const int32_t dirtyCuts[] = {SAVE_COMMIT_CUT - 1, SAVE_COMMIT_CUT};
    for (uint8_t c = 0; c < sizeof(dirtyCuts) / sizeof(dirtyCuts[0]); ++c) {
        fresh();
        SaveFile state = snapshot();
        StoreRecord member = creature(); member.hpEncoded = 13;
        uint8_t slot = 255;
        test.expectEq(storeAdd(member, slot), true, F("seed dirty-tail party instance"));
        test.expectEq(storeAssign(0, slot, 12), true, F("seed dirty-tail HP"));
        test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                      F("dirty-tail baseline checkpoint"));
        member.hpEncoded = 0;
        test.expectEq(storeWrite(slot, member), true, F("publish full-HP prefix"));
        member.hpEncoded = 8; cutBegin(15);
        test.expectEq(storeWrite(slot, member), true, F("torn HP write is accepted"));
        cutEnd();
        player = Player(); player.party[0].load(member); player.creatureHPs[0] = 7;
        cutBegin(dirtyCuts[c]);
        SaveController::begin(GameState_t::WORLD);
        test.expectEq(journalCount(), 1, F("replay scan stops at the torn tail"));
        for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
            SaveController::advance();
            FX::waitWhileBusy();
        }
        cutEnd();
        SaveFile loaded = snapshot();
        test.expectEq(storeBoot(loaded), true, F("dirty-tail capture cut reboots"));
        const uint8_t expected = dirtyCuts[c] >= SAVE_COMMIT_CUT ? 7 : 12;
        test.expectEq(loaded.partyHP[0], expected, F("dirty-tail capture follows commit"));
        StoreRecord restored = {};
        test.expectEq(storeRead(slot, restored), true, F("dirty-tail record readable"));
        if (dirtyCuts[c] >= SAVE_COMMIT_CUT)
            test.expectEq(restored.hpEncoded, 8, F("dirty-tail commit mirrors captured HP"));
    }
}

// jp8.2.7 full-journal: a real 256-record journal over the 16 distinct pending
// slots (the largest legal pending set) still folds into one explicit
// checkpoint, and the captured party HP reaches the matching record byte. Every
// snapshot byte and all 128 records are compared.
inline __attribute__((noinline)) void test_saveFullJournal(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    SaveFile state = snapshot(0x0f0f);
    uint8_t slots[16];
    for (uint8_t i = 0; i < 16; ++i) {
        StoreRecord record = creature(static_cast<uint16_t>(20 + i));
        record.id = i;
        record.attackMask = static_cast<uint8_t>(i & 0x1f);
        record.hpEncoded = static_cast<uint8_t>(i + 2);
        test.expectEq(storeAdd(record, slots[i]), true, F("seed full-journal slot"));
        test.expectEq(slots[i], i, F("full-journal slot is stable"));
    }
    test.expectEq(storeAssign(0, slots[0], 5), true, F("full-journal party assignment"));
    uint8_t updates[16] = {};
    while (!journalFull())
        for (uint8_t i = 0; i < 16 && !journalFull(); ++i) {
            const uint8_t next = static_cast<uint8_t>(updates[i] + 1);
            StoreRecord record = creature(static_cast<uint16_t>(20 + i + next));
            record.id = i;
            record.attackMask = static_cast<uint8_t>((i + next) & 0x1f);
            record.hpEncoded = static_cast<uint8_t>(i + 2 + next);
            test.expectEq(storeWrite(slots[i], record), true, F("fill the journal to capacity"));
            updates[i] = next;
        }
    test.expectEq(journalCount(), JOURNAL_CAPACITY, F("journal holds 256 records"));
    test.expectEq(storeWrite(slots[0], creature()), false, F("full journal refuses another append"));
    storeSetPartyHP(0, 5); // live authority without an append
    test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                  F("explicit save completes at full capacity"));
    test.expectEq(journalCount(), static_cast<uint16_t>(0), F("full journal erased"));
    SaveFile loaded = snapshot();
    test.expectEq(storeBoot(loaded), true, F("full-journal checkpoint boots"));
    expectSnapshot(test, state, loaded);
    test.expectEq(loaded.partyHP[0], 5, F("captured party HP is snapshot authority"));
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        StoreRecord got = {};
        test.expectEq(storeRead(i, got), true, F("full-journal record readable"));
        if (i < 16) {
            test.expectEq(got.id, i, F("record id matches last accepted write"));
            test.expectEq(got.exp, static_cast<uint16_t>(20 + i + updates[i]),
                          F("record exp matches last accepted write"));
            test.expectEq(got.attackMask, static_cast<uint8_t>((i + updates[i]) & 0x1f),
                          F("record mask matches last accepted write"));
            test.expectEq(got.hpEncoded,
                          i == 0 ? static_cast<uint8_t>(6)
                                 : static_cast<uint8_t>(i + 2 + updates[i]),
                          F("record hp matches checkpoint authority"));
        } else {
            test.expectEq(got.id, static_cast<uint8_t>(255), F("unused slot is a tombstone"));
            test.expectEq(got.exp, static_cast<uint16_t>(0), F("tombstone exp zero"));
            test.expectEq(got.attackMask, static_cast<uint8_t>(0), F("tombstone mask zero"));
            test.expectEq(got.hpEncoded, static_cast<uint8_t>(0), F("tombstone hp zero"));
        }
    }
}

// jp8.2.7 endurance: repeated explicit saves roll over generation 0xFFFF -> 0
// (signed 16-bit adjacency) and a refused dirty tail is cleared by the next
// explicit save. The fixture copies a valid checkpoint through the erased spare
// sector with a patched generation; no production hook is added.
inline __attribute__((noinline)) void test_saveEndurance(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    SaveFile state = snapshot(0x0A0A);
    test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                  F("pre-wrap checkpoint"));
    // Publish the valid checkpoint into the blank sector at generation 0xFFFF,
    // then erase the old sector so boot selects the 0xFFFF generation.
    copyCheckpointWithGeneration(save_store_a, save_store_b, 0xffff);
    flash.eraseSector(32);
    while (flash.busy()) {}
    SaveFile loaded = snapshot();
    test.expectEq(storeBoot(loaded), true, F("0xFFFF checkpoint boots"));
    test.expectEq(loaded.playerLocation, 0x0A0A, F("seeded 0xFFFF checkpoint selected"));
    // Wrap save: generation becomes 0, which boot must treat as newer.
    loaded.playerLocation = 0x0B0B;
    test.expectEq(static_cast<uint8_t>(save(loaded)), static_cast<uint8_t>(SaveStep::Done),
                  F("wrap save completes"));
    test.expectEq(saveByte(save_store_a + 4), static_cast<uint8_t>(0), F("generation low byte wraps to 0"));
    test.expectEq(saveByte(save_store_a + 5), static_cast<uint8_t>(0), F("generation high byte wraps to 0"));
    SaveFile after = snapshot();
    test.expectEq(storeBoot(after), true, F("post-wrap boot"));
    test.expectEq(after.playerLocation, 0x0B0B, F("0xFFFF -> 0 selects the wrapped checkpoint"));
    // Repeated saves keep alternating sectors; every boot sees the newest.
    const uint16_t locations[2] = {0x0C0C, 0x0D0D};
    for (uint8_t i = 0; i < 2; ++i) {
        after.playerLocation = locations[i];
        test.expectEq(static_cast<uint8_t>(save(after)), static_cast<uint8_t>(SaveStep::Done),
                      F("continuation save completes"));
        SaveFile next = snapshot();
        test.expectEq(storeBoot(next), true, F("continuation boot"));
        test.expectEq(next.playerLocation, locations[i], F("newest generation selected"));
    }
    // A torn write is accepted and folds into the next explicit save; its
    // payload becomes the published record.
    StoreRecord guard = creature(27);
    guard.id = 4;
    guard.hpEncoded = 9;
    uint8_t slot = 255;
    test.expectEq(storeAdd(guard, slot), true, F("seed dirty-tail record"));
    test.expectEq(static_cast<uint8_t>(save(after)), static_cast<uint8_t>(SaveStep::Done),
                  F("dirty-tail baseline checkpoint"));
    StoreRecord torn = creature(77);
    torn.id = 4;
    torn.hpEncoded = 3;
    cutBegin(15);
    test.expectEq(storeWrite(slot, torn), true, F("torn write is accepted"));
    cutEnd();
    test.expectEq(static_cast<uint8_t>(save(after)), static_cast<uint8_t>(SaveStep::Done),
                  F("explicit save folds the torn record"));
    test.expectEq(journalCount(), static_cast<uint16_t>(0), F("journal erased"));
    SaveFile clean = snapshot();
    test.expectEq(storeBoot(clean), true, F("endurance checkpoint boots"));
    test.expectEq(clean.playerLocation, locations[1], F("endurance location retained"));
    StoreRecord got = {};
    test.expectEq(storeRead(slot, got), true, F("dirty-tail record readable"));
    test.expectEq(got.exp, torn.exp, F("torn payload folds into the checkpoint"));
    test.expectEq(got.hpEncoded, torn.hpEncoded, F("torn HP byte folds into the checkpoint"));
    test.expectEq(storeInstanceHP(got), static_cast<uint8_t>(torn.hpEncoded - 1),
                  F("torn HP value folds into the checkpoint"));
}

// jp8.2.7 HP cut-matrix: a growth/evolution StoreRecord update survives a cut
// on either side of the checkpoint commit without inventing a heal. The real
// authored edge is species 0 -> 1 at level 8; KO stays KO and exp is exact.
inline __attribute__((noinline)) void test_saveEvolutionPublicationCut(FxTest &test)
{
    using namespace save_fx_test_detail;
    const int32_t cuts[] = {SAVE_COMMIT_CUT - 1, SAVE_COMMIT_CUT};
    for (uint8_t c = 0; c < sizeof(cuts) / sizeof(cuts[0]); ++c) {
        fresh();
        SaveFile state = snapshot(0x2020);
        StoreRecord edge = creature(levelExpThreshold(8));
        edge.id = 0;
        edge.attackMask = 2;
        edge.hpEncoded = 1; // KO
        uint8_t slot = 255;
        test.expectEq(storeAdd(edge, slot), true, F("seed evolution candidate"));
        test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                      F("evolution baseline checkpoint"));
        test.expectEq(storeEvolve(slot), true, F("evolution journal update accepted"));
        cutBegin(cuts[c]);
        save(state);
        cutEnd();
        SaveFile loaded = snapshot();
        test.expectEq(storeBoot(loaded), true, F("evolution cut reboots"));
        StoreRecord got = {};
        test.expectEq(storeRead(slot, got), true, F("evolved record readable"));
        test.expectEq(got.id, cuts[c] >= SAVE_COMMIT_CUT ? 1 : 0, F("evolution follows checkpoint authority"));
        test.expectEq(storeInstanceHP(got), 0, F("growth does not heal a KO instance"));
        test.expectEq(got.exp, levelExpThreshold(8), F("growth keeps exact experience"));
        test.expectEq(storeBootFailed(), false, F("evolution cut stays recoverable"));
    }
}

inline __attribute__((noinline)) void test_saveCollectionCapacity(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    SaveFile state = snapshot();
    StoreRecord record = creature();
    uint8_t slot = 255;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        test.expectEq(storeAdd(record, slot), true, F("bounded instance add"));
        test.expectEq(slot, i, F("stable allocation"));
        if (i % 16 == 15) {
            test.expectEq(static_cast<uint8_t>(save(state)),
                          static_cast<uint8_t>(SaveStep::Done), F("explicit batch save"));
        }
    }
    test.expectEq(storeAdd(record, slot), false, F("full128 refuses overwrite"));
    test.expectEq(storeBoot(state), true, F("full checkpoint loads"));
    test.expectEq(storeRead(127, record), true, F("last slot restores"));
    test.expectEq(record.id, 0, F("slot127 occupied"));
    test.expectEq(storeRemove(127), true, F("unreferenced last slot tombstone"));
    test.expectEq(storeAdd(record, slot), true, F("tombstone reused"));
    test.expectEq(slot, 127, F("no slot squeeze"));
}

inline __attribute__((noinline)) void test_saveCheckpointCuts(FxTest &test)
{
    using namespace save_fx_test_detail;
    // Byte-write-budget boundaries of one save with the real device write-limit
    // seam (the erase completes atomically, then the budget is reduced), one per
    // observable publication phase:
    // Cut at the erase and snapshot boundaries, during store streaming,
    // before and after the commit marker, and throughout journal cleanup.
    const int32_t cuts[] = {0, SAVE_ERASE_CUT, SAVE_ERASE_CUT + SAVE_SNAPSHOT_BYTES / 2,
                            SAVE_SNAPSHOT_END_CUT, SAVE_MID_RECORD_CUT, SAVE_RECORDS_END_CUT,
                            SAVE_HEADER_END_CUT - 8, SAVE_HEADER_END_CUT,
                            SAVE_HEADER_END_CUT + 1, SAVE_COMMIT_CUT,
                            SAVE_COMMIT_CUT + 10, SAVE_SEQUENCE_END_CUT,
                            SAVE_SEQUENCE_END_CUT + 1};
    const StoreRecord expected = creature();
    const uint8_t emptyMask = 0;
    for (uint8_t c = 0; c < sizeof(cuts) / sizeof(cuts[0]); ++c) {
        fresh();
        SaveFile state = snapshot(11);
        test.expectEq(static_cast<uint8_t>(save(state)),
                      static_cast<uint8_t>(SaveStep::Done), F("baseline checkpoint"));
        StoreRecord record = creature();
        uint8_t slot = 255;
        test.expectEq(storeAdd(record, slot), true, F("postcheckpoint mutation"));
        state.lastHealer = 0x6213;
        state.flags[29] = 0x80; // Flag 239 publishes with the new snapshot.
        state.playerLocation = 22;
        cutBegin(cuts[c]);
        save(state);
        cutEnd();
        SaveFile loaded = snapshot();
        test.expectEq(storeBoot(loaded), true, F("cut reboots into valid state"));
        const uint16_t expectedLocation = cuts[c] >= SAVE_COMMIT_CUT ? 22 : 11;
        test.expectEq(loaded.playerLocation, expectedLocation,
                      F("commit markers define snapshot authority"));
        state.playerLocation = expectedLocation;
        state.flags[29] = cuts[c] >= SAVE_COMMIT_CUT ? 0x80 : 0;
        state.lastHealer = cuts[c] >= SAVE_COMMIT_CUT ? 0x6213 : 0;
        expectSnapshot(test, state, loaded);
        for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
            StoreRecord got = {};
            test.expectEq(storeRead(i, got), true, F("cut slot readable"));
            const bool added = cuts[c] >= SAVE_COMMIT_CUT && i == slot;
            test.expectEq(got.id, added ? expected.id : static_cast<uint8_t>(255),
                          F("cut record id"));
            test.expectEq(got.exp, added ? expected.exp : static_cast<uint16_t>(0),
                          F("cut record exp"));
            test.expectEq(got.attackMask, added ? expected.attackMask : emptyMask,
                          F("cut record mask"));
        }
        test.expectEq(storeBootFailed(), false, F("cut cleanup completed"));
    }
    fresh();
    SaveFile state = snapshot();
    cutBegin(SAVE_MID_RECORD_CUT);
    save(state);
    cutEnd();
    test.expectEq(storeBoot(state), false, F("interrupted first save resets safely"));
    test.expectEq(storeBootFailed(), false, F("no committed save existed"));
    test.expectEq(static_cast<uint8_t>(save(state)),
                  static_cast<uint8_t>(SaveStep::Done), F("first save retried after reset"));
    // Clear bit 0 of the magic byte: the bare page test is magic + commit, so
    // a corrupt magic is fresh and never fails closed.
    clearByteBits(save_store_a, static_cast<uint8_t>(0xfe));
    test.expectEq(storeBoot(state), false, F("corrupt magic header treated as fresh"));
    test.expectEq(storeBootFailed(), false, F("magic corruption does not fail closed"));
}

inline __attribute__((noinline)) void test_saveJournalPublication(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    StoreRecord record = creature();
    cutBegin(15);
    test.expectEq(storeWrite(0, record), true, F("torn write is accepted without verification"));
    cutEnd();
    test.expectEq(journalCount(), static_cast<uint16_t>(0), F("torn marker stops replay"));
    test.expectEq(storeWrite(0, record), true, F("next append lands past the torn record"));
    SaveFile state = snapshot();
    test.expectEq(static_cast<uint8_t>(save(state)),
                  static_cast<uint8_t>(SaveStep::Done), F("explicit save clears torn tail"));
    for (uint8_t i = 0; i < 16; ++i) {
        test.expectEq(storeWrite(i, record), true, F("pending index bounded write"));
    }
    const uint16_t count = journalCount();
    test.expectEq(storeWrite(16, record), false, F("17th distinct slot refused"));
    test.expectEq(journalCount(), count, F("refusal precedes publication"));
    test.expectEq(storeWrite(0, record), true, F("repeated slot replaces index entry"));

    fresh();
    state = snapshot();
    test.expectEq(static_cast<uint8_t>(save(state)),
                  static_cast<uint8_t>(SaveStep::Done), F("overflow baseline checkpoint"));
    for (uint8_t i = 0; i < 17; ++i) {
        JournalRecord log = {};
        log.op = 2;
        log.slot = i;
        storeRecordEncode(record, log.payload);
        test.expectEq(journalAppend(log), true, F("crafted committed log prefix"));
    }
    test.expectEq(storeBoot(state), true, F("overflow log still boots"));
    test.expectEq(storeBootFailed(), false, F("boot index overflow is capped, not fatal"));
    test.expectEq(journalLength(), static_cast<uint16_t>(0), F("boot erased the crafted journal"));
    StoreRecord out = {};
    test.expectEq(storeRead(0, out), true, F("first crafted slot reads the checkpoint"));
    test.expectEq(out.id, 255, F("unsaved crafted records are lost on reboot"));
    test.expectEq(storeRead(16, out), true, F("17th crafted slot is readable"));
    test.expectEq(out.id, 255, F("capped slot reads the empty checkpoint record"));
}

// Preserve the device-only status renderer coverage: the SAVING/FAILED glyphs
// are internal-flash and must render while save flash is busy.
inline __attribute__((noinline)) void test_savePlayerStore(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    StoreRecord member = creature(126);
    uint8_t slot0 = 255;
    test.expectEq(storeAdd(member, slot0), true, F("seed party instance"));
    StoreRecord dup = creature(130);
    uint8_t slot1 = 255;
    test.expectEq(storeAdd(dup, slot1), true, F("seed duplicate instance"));
    test.expectEq(storeAssign(0, slot0, 17), true, F("party references instance"));
    player = Player();
    player.party[0].load(member);
    player.creatureHPs[0] = 17;
    player.creatureHPs[2] = 33; // stale live HP on an unassigned slot must not persist
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    test.expectEq(gameState.state == GameState_t::WORLD, true, F("initial save completes"));
    SaveFile initialCheckpoint = {};
    test.expectEq(storeBoot(initialCheckpoint), true, F("initial checkpoint boots"));
    test.expectEq(initialCheckpoint.partyHP[2], 0, F("empty HP is zero before load"));
    player = Player();
    test.expectEq(SaveController::load(), true, F("non-threshold checkpoint reloads"));
    StoreRecord stored = {};
    test.expectEq(storeRead(slot0, stored), true, F("stored instance readable"));
    test.expectEq(stored.exp, 126, F("non-threshold XP preserved when level unchanged"));
    stored.exp = levelExpThreshold(6) + 7;
    stored.attackMask = 5;
    test.expectEq(storeWrite(slot0, stored), true, F("journal growth before save"));
    player.party[0].load(stored);
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    test.expectEq(gameState.state == GameState_t::WORLD, true, F("level-change save completes"));
    player = Player();
    test.expectEq(SaveController::load(), true, F("level-change checkpoint reloads"));
    test.expectEq(storeRead(slot0, stored), true, F("leveled instance readable"));
    test.expectEq(stored.exp, levelExpThreshold(6) + 7, F("fractional XP after growth"));
    test.expectEq(player.party[0].level, 6, F("level from XP"));
    test.expectEq(player.party[0].attackMask, 5, F("learned moves"));
    test.expectEq(storeRead(slot1, stored), true, F("duplicate readable"));
    test.expectEq(stored.exp, 130, F("duplicate keeps its exact fractional XP"));
    // Reuse the one 176-byte checkpoint buffer: this suite's painted stack has
    // little room for a second SaveFile under the save call chain.
    test.expectEq(storeBoot(initialCheckpoint), true, F("player/store checkpoint boots"));
    test.expectEq(initialCheckpoint.partySlots[0], slot0, F("party slot restored"));
    test.expectEq(initialCheckpoint.partyHP[0], 17, F("explicit party HP restored"));
    test.expectEq(initialCheckpoint.partySlots[2], 255, F("empty party slot stays 255"));
    test.expectEq(initialCheckpoint.partyHP[2], 0, F("empty party slot stores zero HP"));
    player = Player();
    test.expectEq(SaveController::load(), true, F("shipping load works"));
    test.expectEq(player.party[0].id, member.id, F("party id restored"));
    test.expectEq(player.creatureHPs[0], 17, F("party HP restored"));
    test.expectEq(player.party[2].id, 255, F("empty entry restores id 255"));
    test.expectEq(player.creatureHPs[2], 0, F("empty entry restores HP zero"));
}

// jp8.2.7 integration: the one bag and the party share the 176-byte snapshot, so
// a cut before the commit recovers the previous bag AND party HP together, and
// a committed cut recovers both new values together. No mixed pair.
inline __attribute__((noinline)) void test_saveInventoryParty(FxTest &test)
{
    using namespace save_fx_test_detail;
    const int32_t cuts[] = {SAVE_COMMIT_CUT - 1, SAVE_COMMIT_CUT};
    for (uint8_t c = 0; c < sizeof(cuts) / sizeof(cuts[0]); ++c) {
        fresh();
        player = Player();
        player.basic();
        SaveController::seedParty();
        item::inventoryClear(player.inventory);
        item::keyItemsClear(player.keyItems);
        item::inventoryAdd(player.inventory, item::ItemKind::Lure, item::lureId(0, 1), 2);
        item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 3, 4);
        item::keyItemUnlock(player.keyItems, 2);
        const uint8_t fullHP = player.party[0].hp;
        player.creatureHPs[0] = static_cast<uint8_t>(fullHP - 3);
        player.creatureHPs[1] = 0;
        gameState.state = GameState_t::WORLD;
        SaveController::begin(GameState_t::WORLD);
        for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
            SaveController::advance();
            FX::waitWhileBusy();
        }
        test.expectEq(gameState.state, GameState_t::WORLD,
                      F("baseline pair checkpoint completes"));
        test.expectEq(SaveController::load(), true, F("baseline pair reloads"));
        // Build the newer pair in live RAM only; no store append is needed.
        item::inventoryClear(player.inventory);
        item::keyItemsClear(player.keyItems);
        item::inventoryAdd(player.inventory, item::ItemKind::Lure, item::lureId(1, 2), 7);
        item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 5, 6);
        item::keyItemUnlock(player.keyItems, 6);
        player.creatureHPs[0] = fullHP;
        player.creatureHPs[1] = 3;
        cutBegin(cuts[c]);
        SaveController::begin(GameState_t::WORLD);
        for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
            SaveController::advance();
            FX::waitWhileBusy();
        }
        cutEnd();
        player = Player();
        test.expectEq(SaveController::load(), true, F("pair checkpoint reloads after the cut"));
        const bool committed = cuts[c] >= SAVE_COMMIT_CUT;
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                           item::lureId(committed ? 1 : 0, committed ? 2 : 1)),
                      static_cast<uint8_t>(committed ? 7 : 2),
                      F("bag follows the same publication authority"));
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Consumable,
                                           committed ? 5 : 3),
                      static_cast<uint8_t>(committed ? 6 : 4),
                      F("consumables agree with the bag"));
        test.expectEq(item::keyItemUnlocked(player.keyItems, committed ? 6 : 2), true,
                      F("key bit agrees with the bag"));
        test.expectEq(player.creatureHPs[0],
                      static_cast<uint8_t>(committed ? fullHP : fullHP - 3),
                      F("party HP agrees with the same authority"));
        test.expectEq(player.creatureHPs[1], static_cast<uint8_t>(committed ? 3 : 0),
                      F("second member HP agrees"));
        test.expectEq(storeBootFailed(), false, F("pair cut stays recoverable"));
    }
}

inline __attribute__((noinline)) void test_saveStatusRender(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    SaveFile state = snapshot();
    test.expectEq(static_cast<uint8_t>(save(state)),
                  static_cast<uint8_t>(SaveStep::Done), F("status baseline save"));
    // The bare save path draws no status screen: drawStatus is a no-op.
    Arduboy2Base::clear();
    SaveController::drawStatus();
    expectPixel(test, 34, 27, 0, F("no SAVING glyph is drawn"));
    expectPixel(test, 36, 27, 0, F("no status ink is drawn"));

    FX::eraseSaveBlock(0); // unused save_main block forces a busy save flash
    const bool busyBeforeDraw = flash.busy();
    SaveController::begin(GameState_t::WORLD);
    test.expectEq(busyBeforeDraw, true, F("save flash busy before status draw"));
    test.expectEq(saveInProgress(), true, F("save remains active before status draw"));
    SaveController::drawStatus();
    test.expectEq(flash.busy(), true, F("save flash remains busy after status draw"));
    test.expectEq(saveInProgress(), true, F("save remains active after status draw"));
    expectPixel(test, 34, 27, 0, F("busy save draws no status pixels"));
    expectPixel(test, 36, 27, 0, F("busy save draws no ink pixels"));
    // The packed move table is retired; the save path issues no move-table read.
}

// Worst-case frame-time proof on the shipping save chain. Shipping drives the
// save one SaveController::advance() step per frame: the sector erase stays in
// flight and saveStepAdvance() returns while flash is busy, so this times that
// exact frame (advance + status render + the real FX display). The deliberately
// slowed frame is the permanent negative control for the budget assertion.
inline __attribute__((noinline)) void test_saveFrameBudget(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    gameState.playerLocation = 0x1234;
    StoreRecord record = creature();
    uint8_t slot = 255;
    test.expectEq(storeAdd(record, slot), true, F("frame-budget seed instance"));
    test.expectEq(storeAssign(0, slot, 15), true, F("frame-budget seed assignment"));

    SaveController::begin(GameState_t::WORLD);
    frame_budget_test_detail::FrameBudget budget;

    // Negative control: arm one real frame, verify detection, then restore.
    budget.reset();
    budget.armSlowFrame();
    budget.begin();
    SaveController::advance();
    SaveController::drawStatus();
    FX::display(CLEAR_BUFFER);
    budget.end();
    budget.expectDetectsSlowFrame(
        test, F("negative control: slowed save frame exceeds budget"));

    budget.reset();
    for (uint16_t frame = 0; frame < 256 && saveInProgress(); ++frame) {
        budget.begin();
        SaveController::advance();
        SaveController::drawStatus();
        FX::display(CLEAR_BUFFER);
        budget.end();
    }
    test.expectEq(saveInProgress(), false, F("save frame loop completes"));
    budget.expectWithinBudget(test, F("worst save frame <= 19230 us"));
}

// Manual SAVE from the root menu hands the world back on the frame after the
// commit. The closing journal-sector erase is asynchronous, so Done must not
// be reported until the chip is idle again: the first resumed world frame
// issues map/sprite/text reads, and a command sent into a busy chip is
// refused (Ardens AB_FX_BUSY; P15 GUI manual-save crash). This drives the
// production one-advance-per-frame loop with no harness-side wait between
// steps, unlike save()/saveFlagsRunSave().
inline __attribute__((noinline)) void test_saveResumesOnIdleFlash(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    gameState.playerLocation = 0x1234;
    SaveController::begin(GameState_t::WORLD);
    // One advance per frame, as the sketch's SAVING state runs it; the only
    // pacing is real frame time, never a harness-side wait for the chip.
    for (uint8_t frame = 0;
         frame < 64 && gameState.state == GameState_t::SAVING; ++frame) {
        SaveController::advance();
        delay(17);
    }
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::WORLD),
                  F("manual save returns to the world"));
    test.expectEq(flash.busy(), false, F("save completes only on an idle flash"));
    uint8_t header[2] = {0, 0};
    flash.readBytes(save_store_a, header, sizeof(header));
    test.expectEq(header[0], 0x43, F("first resumed FX read is not refused"));
    test.expectEq(header[1], 0x47, F("resumed FX read carries real data"));
    while (flash.busy()) {}
}

// The bare save sequence never reports a failure: with verification removed,
// every cut either commits (commit marker written) or leaves the previous
// checkpoint authoritative. Input cannot restart or cancel an in-flight save.
// One reusable snapshot keeps this frame small; test_save's painted stack has
// little room for several 176-byte locals on top of the save call chain.
inline __attribute__((noinline)) void test_saveFailureRecovery(FxTest &test)
{
    using namespace save_fx_test_detail;
    SaveFile base = snapshot(0x1111);
    auto drain = []() {
        for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
            SaveController::advance();
            FX::waitWhileBusy();
        }
    };
    auto cutSave = [&](int32_t cut) {
        cutBegin(cut);
        SaveController::begin(GameState_t::WORLD);
        drain();
        cutEnd();
    };

    fresh();
    test.expectEq(static_cast<uint8_t>(save(base)),
                  static_cast<uint8_t>(SaveStep::Done),
                  F("failure-recovery baseline checkpoint"));

    // Cut before publication: the spare erase consumes the budget, no commit is
    // written, the previous checkpoint stays authoritative, and the sequence
    // still completes back into the world.
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 0x2222;
    cutSave(4096);
    test.expectEq(saveInProgress(), false, F("pre-publication cut completes"));
    test.expectEq(gameState.state, GameState_t::WORLD, F("cut save returns to the world"));
    test.expectEq(SaveController::load(), true, F("the pre-cut checkpoint still loads"));
    test.expectEq(gameState.playerLocation, static_cast<uint16_t>(0x1111),
                  F("cut save does not claim persistence"));

    // A clean save publishes the live snapshot.
    gameState.playerLocation = 0x3333;
    SaveController::begin(GameState_t::WORLD);
    drain();
    test.expectEq(SaveController::load(), true, F("clean retry checkpoint loads"));
    test.expectEq(gameState.playerLocation, static_cast<uint16_t>(0x3333),
                  F("clean retry publishes the live location"));

    // Cut after the commit marker: the new checkpoint is authoritative even
    // though the journal cleanup was interrupted; boot finishes the cleanup.
    fresh();
    base.playerLocation = 0x4444;
    test.expectEq(static_cast<uint8_t>(save(base)),
                  static_cast<uint8_t>(SaveStep::Done),
                  F("post-publication baseline checkpoint"));
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 0x5555;
    cutSave(SAVE_COMMIT_CUT + 10);
    test.expectEq(gameState.state, GameState_t::WORLD,
                  F("post-publication cut returns"));
    test.expectEq(SaveController::load(), true,
                  F("post-publication checkpoint loads"));
    test.expectEq(gameState.playerLocation, static_cast<uint16_t>(0x5555),
                  F("checkpoint published before the cut stays authoritative"));

    // Busy frames cannot restart or cancel the in-flight sequence.
    fresh();
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 0x6666;
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frames = 0; saveInProgress() && frames < 256; ++frames) {
        test.expectEq(gameState.state, GameState_t::SAVING,
                      F("busy save owns the state"));
        arduboy.currentButtonState = (frames & 1) == 0 ? A_BUTTON : B_BUTTON;
        arduboy.previousButtonState = 0;
        SaveController::advance();
        FX::waitWhileBusy();
    }
    arduboy.currentButtonState = 0;
    arduboy.previousButtonState = 0;
    test.expectEq(saveInProgress(), false, F("busy input cannot restart or cancel"));
    test.expectEq(gameState.state, GameState_t::WORLD, F("busy save completes"));
    test.expectEq(SaveController::load(), true, F("busy-save checkpoint loads"));
    test.expectEq(gameState.playerLocation, static_cast<uint16_t>(0x6666),
                  F("busy save published the live state"));
}

// P01 device proof: an empty party publishes and reloads as three canonical
// vacancies (id 255, level/moves/HP zero); a stale live identity never
// survives reloading an empty checkpoint.
inline __attribute__((noinline)) void test_saveEmptyParty(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    player = Player();
    player.basic();
    SaveController::seedParty();
    player.creatureHPs[0] = 7;
    SaveController::seedEmptyParty();
    for (uint8_t i = 0; i < 3; ++i) {
        test.expectEq(player.party[i].id, static_cast<uint8_t>(255), F("empty seed id 255"));
        test.expectEq(player.party[i].level, static_cast<uint8_t>(0), F("empty seed level 0"));
        test.expectEq(player.party[i].attackMask, static_cast<uint8_t>(0), F("empty seed moves 0"));
        test.expectEq(player.creatureHPs[i], static_cast<uint8_t>(0), F("empty seed HP 0"));
        test.expectEq(storePartySlot(i), static_cast<uint8_t>(255), F("empty seed slot 255"));
    }
    test.expectEq(player.canFight(), false, F("empty party cannot fight"));
    gameState.state = GameState_t::WORLD;
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    SaveFile checkpoint = {};
    test.expectEq(storeBoot(checkpoint), true, F("empty checkpoint boots"));
    for (uint8_t i = 0; i < 3; ++i) {
        test.expectEq(checkpoint.partySlots[i], static_cast<uint8_t>(255), F("empty checkpoint slot 255"));
        test.expectEq(checkpoint.partyHP[i], static_cast<uint8_t>(0), F("empty checkpoint HP 0"));
    }
    player = Player();
    player.basic();
    player.party[1].level = 31;
    player.creatureHPs[1] = 44;
    test.expectEq(SaveController::load(), true, F("empty checkpoint reloads"));
    for (uint8_t i = 0; i < 3; ++i) {
        test.expectEq(player.party[i].id, static_cast<uint8_t>(255), F("reloaded vacancy id 255"));
        test.expectEq(player.party[i].level, static_cast<uint8_t>(0), F("reloaded vacancy level 0"));
        test.expectEq(player.party[i].attackMask, static_cast<uint8_t>(0), F("reloaded vacancy moves 0"));
        test.expectEq(player.creatureHPs[i], static_cast<uint8_t>(0), F("reloaded vacancy HP 0"));
    }
}

// P09 device proof of the box exchange transaction on the real FX save
// flash: each starter, duplicates, every refusal preserving state, torn and
// cut SAVE publication. The cart serves the P03 offer triples/masks.
inline __attribute__((noinline)) void test_saveBoxCommit(FxTest &test)
{
    using namespace save_fx_test_detail;
    auto asU8 = [](LureZone::BoxResult r) { return static_cast<uint32_t>(static_cast<uint8_t>(r)); };
    auto freshPlayer = []() {
        fresh();
        player = Player();
        for (uint8_t i = 0; i < 3; ++i) player.clearSlot(i);
        item::inventoryClear(player.inventory);
        LureZone::boxReset();
        LureZone::closePicker();
    };
    auto controllerSave = []() {
        gameState.state = GameState_t::WORLD;
        SaveController::begin(GameState_t::WORLD);
        for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
            SaveController::advance();
            FX::waitWhileBusy();
        }
    };
    auto lureCount = [](uint8_t id) {
        return item::inventoryCount(player.inventory, item::ItemKind::Lure, id);
    };
    const uint8_t giftLure = item::lureId(0, 1);
    const uint8_t waterLure = item::lureId(1, 0);
    const uint8_t starters[3] = {0, 3, 6};
    uint8_t slot = 77;

    for (uint8_t choice = 0; choice < 3; ++choice) {
        freshPlayer();
        item::inventoryAdd(player.inventory, item::ItemKind::Lure, giftLure, 1);
        const LureZone::BoxOffer offer{giftLure, 0, choice, starters[choice]};
        test.expectEq(asU8(LureZone::boxCommit(offer, slot)),
                      asU8(LureZone::BoxResult::Stored), F("starter commit stores"));
        test.expectEq(slot, 0, F("starter slot 0"));
        test.expectEq(lureCount(giftLure), 0, F("starter spends one lure"));
        const uint8_t fullHP = player.party[0].hp;
        StoreRecord rec = {};
        test.expectEq(storeRead(0, rec), true, F("starter record readable"));
        test.expectEq(rec.id, starters[choice], F("starter record id"));
        test.expectEq(rec.exp, levelExpThreshold(3), F("starter exp level 3"));
        test.expectEq(rec.attackMask, readCreatureMask(starters[choice]),
                      F("starter mask authored"));
        test.expectEq(rec.attackMask != 0, true, F("starter mask nonzero"));
        test.expectEq(storeInstanceHP(rec), fullHP, F("starter HP full"));
        test.expectEq(player.party[0].id, starters[choice], F("live starter id"));
        test.expectEq(player.party[0].level, 3, F("live starter level"));
        test.expectEq(player.creatureHPs[0], fullHP, F("live starter HP"));
        test.expectEq(storePartySlot(0), 0, F("party slot names record"));
        test.expectEq(storePartyHP(0), fullHP, F("party HP full"));
        StoreRecord other = {};
        test.expectEq(storeRead(1, other) && other.id == 255, true,
                      F("second starter absent"));
        controllerSave();
        player = Player();
        test.expectEq(SaveController::load(), true, F("starter reloads"));
        test.expectEq(lureCount(giftLure), 0, F("reloaded bag spent"));
        test.expectEq(player.party[0].id, starters[choice], F("reloaded starter id"));
        test.expectEq(player.party[0].level, 3, F("reloaded starter level"));
        test.expectEq(player.creatureHPs[0], fullHP, F("reloaded starter HP"));
        test.expectEq(storeRead(0, rec), true, F("reloaded record readable"));
        test.expectEq(rec.id, starters[choice], F("reloaded record id"));
        test.expectEq(rec.exp, levelExpThreshold(3), F("reloaded record exp"));
        test.expectEq(rec.attackMask, readCreatureMask(starters[choice]),
                      F("reloaded record mask"));
        test.expectEq(storePartySlot(0), 0, F("reloaded party slot"));
    }

    // The regular water preview now offers [0, 3, 6]. Choose its last
    // row to duplicate the owned starter while keeping the stale check.
    const LureZone::BoxOffer dup{waterLure, 2, 2, 6};
    freshPlayer();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, giftLure, 1);
    test.expectEq(asU8(LureZone::boxCommit({giftLure, 0, 2, 6}, slot)),
                  asU8(LureZone::BoxResult::Stored), F("seed owned species 6"));
    SaveFile state = snapshot();
    test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                  F("duplicate baseline checkpoint"));
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 1);
    LureZone::boxReset();
    test.expectEq(asU8(LureZone::boxCommit(dup, slot)),
                  asU8(LureZone::BoxResult::Stored), F("duplicate stores"));
    test.expectEq(slot, 1, F("duplicate distinct slot"));
    test.expectEq(lureCount(waterLure), 0, F("duplicate spends one"));
    test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                  F("duplicate checkpoint"));
    // Use the controller's existing buffer for boot probes. Three local
    // snapshots would consume 456 bytes before any nested save calls.
    extern SaveFile saveState;
    SaveFile &loaded = saveState;
    test.expectEq(storeBoot(loaded), true, F("duplicate boots"));
    StoreRecord rec = {};
    test.expectEq(storeRead(1, rec) && rec.id == 6, true, F("duplicate reloads"));
    test.expectEq(loaded.partySlots[1], 255, F("duplicate stayed boxed"));

    // Missing unit, stale preview, invalid indices: nothing changes.
    freshPlayer();
    test.expectEq(asU8(LureZone::boxCommit(dup, slot)),
                  asU8(LureZone::BoxResult::NoLure), F("missing lure refuses"));
    test.expectEq(slot, 255, F("missing lure no slot"));
    test.expectEq(journalCount(), 0, F("missing lure writes nothing"));
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 1);
    test.expectEq(asU8(LureZone::boxCommit({waterLure, 2, 2, 9}, slot)),
                  asU8(LureZone::BoxResult::StaleOffer), F("stale species refuses"));
    test.expectEq(asU8(LureZone::boxCommit({waterLure, 5, 0, 6}, slot)),
                  asU8(LureZone::BoxResult::InvalidOffer), F("bad group refuses"));
    test.expectEq(asU8(LureZone::boxCommit({waterLure, 2, 3, 6}, slot)),
                  asU8(LureZone::BoxResult::InvalidOffer), F("bad choice refuses"));
    test.expectEq(lureCount(waterLure), 1, F("refusals spend nothing"));
    test.expectEq(journalCount(), 0, F("refusals write nothing"));
    test.expectEq(storeRead(0, rec) && rec.id == 255, true, F("refusals store nothing"));

    // Double confirmation: second identical commit refuses until a new
    // preview session (boxReset) commits the second unit distinctly.
    freshPlayer();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 2);
    test.expectEq(asU8(LureZone::boxCommit(dup, slot)),
                  asU8(LureZone::BoxResult::Stored), F("first confirm stores"));
    test.expectEq(asU8(LureZone::boxCommit(dup, slot)),
                  asU8(LureZone::BoxResult::AlreadyStored), F("second confirm refuses"));
    test.expectEq(lureCount(waterLure), 1, F("second confirm unspent"));
    test.expectEq(storeRead(1, rec) && rec.id == 255, true, F("stored exactly once"));
    LureZone::boxReset();
    test.expectEq(asU8(LureZone::boxCommit(dup, slot)),
                  asU8(LureZone::BoxResult::Stored), F("new session stores"));
    test.expectEq(slot, 1, F("new session distinct slot"));

    // 16 pending distinct entries block with the lure restored; SAVE clears
    // the pressure and the same offer then retries without a reset.
    freshPlayer();
    for (uint8_t i = 0; i < 16; ++i)
        test.expectEq(storeWrite(i, creature()), true, F("pending filler"));
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 1);
    const uint16_t pendingBefore = journalCount();
    test.expectEq(asU8(LureZone::boxCommit(dup, slot)),
                  asU8(LureZone::BoxResult::JournalBlocked), F("16 pending blocks"));
    test.expectEq(lureCount(waterLure), 1, F("blocked lure restored"));
    test.expectEq(journalCount(), pendingBefore, F("blocked journal unchanged"));
    test.expectEq(storeRead(16, rec) && rec.id == 255, true, F("blocked stores nothing"));
    test.expectEq(static_cast<uint8_t>(save(state)), static_cast<uint8_t>(SaveStep::Done),
                  F("SAVE clears pending pressure"));
    test.expectEq(asU8(LureZone::boxCommit(dup, slot)),
                  asU8(LureZone::BoxResult::Stored), F("retry after SAVE stores"));
    test.expectEq(slot, 16, F("retry stable slot"));

    // Full storage and invalid slots refuse byte-exact.
    freshPlayer();
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        test.expectEq(storeAdd(creature(), slot), true, F("fill slot"));
        if (i % 16 == 15)
            test.expectEq(static_cast<uint8_t>(save(state)),
                          static_cast<uint8_t>(SaveStep::Done), F("fill batch save"));
    }
    test.expectEq(storeRead(127, rec), true, F("last slot readable"));
    const uint16_t exp127 = rec.exp;
    const uint8_t hp127 = rec.hpEncoded;
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, waterLure, 1);
    test.expectEq(asU8(LureZone::boxCommit(dup, slot)),
                  asU8(LureZone::BoxResult::CollectionFull), F("full storage refuses"));
    test.expectEq(lureCount(waterLure), 1, F("full lure restored"));
    test.expectEq(storeRead(127, rec) && rec.exp == exp127 && rec.hpEncoded == hp127,
                  true, F("full refusal preserves record"));
    test.expectEq(journalCount(), 0, F("full refusal writes nothing"));
    test.expectEq(storeRead(128, rec), false, F("slot 128 read refused"));
    test.expectEq(storeWrite(128, creature()), false, F("slot 128 write refused"));
    test.expectEq(storeRemove(128), false, F("slot 128 remove refused"));
    StoreRecord tombstone = {};
    tombstone.id = 255;
    test.expectEq(static_cast<uint32_t>(static_cast<uint8_t>(storeAddDetailed(tombstone, slot))),
                  static_cast<uint32_t>(static_cast<uint8_t>(StoreAddResult::InvalidRecord)),
                  F("tombstone record invalid"));
    test.expectEq(slot, 255, F("invalid record no slot"));

    // Torn commit: the journal append is cut at 15 bytes, so boot finds the
    // previous checkpoint whole (lure unspent, no record, no party member).
    freshPlayer();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, giftLure, 1);
    controllerSave();
    cutBegin(15);
    test.expectEq(asU8(LureZone::boxCommit({giftLure, 0, 0, 0}, slot)),
                  asU8(LureZone::BoxResult::Stored), F("torn commit returns in RAM"));
    cutEnd();
    SaveFile &bootState = saveState;
    test.expectEq(storeBoot(bootState), true, F("torn commit checkpoint boots"));
    test.expectEq(bootState.partySlots[0], 255, F("torn commit publishes no member"));
    test.expectEq(storeRead(0, rec) && rec.id == 255, true, F("torn commit stores nothing"));
    player = Player();
    test.expectEq(SaveController::load(), true, F("torn checkpoint reloads"));
    test.expectEq(lureCount(giftLure), 1, F("torn exchange wholly unspent"));
    test.expectEq(player.party[0].occupied(), false, F("torn exchange no phantom"));

    // SAVE cut after a committed exchange: pre-commit recovers the old
    // whole checkpoint, post-commit recovers the new whole checkpoint.
    const int32_t cuts[] = {SAVE_COMMIT_CUT - 1, SAVE_COMMIT_CUT};
    for (uint8_t c = 0; c < 2; ++c) {
        freshPlayer();
        item::inventoryAdd(player.inventory, item::ItemKind::Lure, giftLure, 1);
        controllerSave();
        test.expectEq(asU8(LureZone::boxCommit({giftLure, 0, 1, 3}, slot)),
                      asU8(LureZone::BoxResult::Stored), F("cut commit stores"));
        const uint8_t committedHP = player.party[0].hp;
        cutBegin(cuts[c]);
        controllerSave();
        cutEnd();
        player = Player();
        test.expectEq(SaveController::load(), true, F("cut checkpoint reloads"));
        const bool committed = cuts[c] >= SAVE_COMMIT_CUT;
        test.expectEq(lureCount(giftLure), committed ? 0 : 1,
                      F("bag follows checkpoint commit"));
        test.expectEq(player.party[0].occupied(), committed, F("party follows commit"));
        if (committed) {
            test.expectEq(player.party[0].id, 3, F("committed starter species"));
            test.expectEq(player.creatureHPs[0], committedHP, F("committed starter HP"));
            test.expectEq(storeRead(0, rec) && rec.id == 3, true,
                          F("committed record present"));
        } else {
            test.expectEq(storeRead(0, rec) && rec.id == 255, true,
                          F("pre-commit record absent"));
        }
        test.expectEq(storeBootFailed(), false, F("cut stays recoverable"));
    }
}

inline void test_save(FxTest &test)
{
    test_saveJournalLayout(test);
    test_saveCheckpointCollection(test);
    test_saveBoxedInstanceHP(test);
    test_saveCollectionCapacity(test);
    test_saveJournalPublication(test);
    test_savePlayerStore(test);
    test_saveEmptyParty(test);
    test_saveStatusRender(test);
    test_saveInventoryParty(test);
    test_saveFrameBudget(test);
    test_saveResumesOnIdleFlash(test);
    test_saveFailureRecovery(test);
}

// Interrupted-write "cut" proofs, split into a co-located sketch
// (CreatureGathererFX-5j1n) because each performs full checkpoint verify/erase
// cycles and the combined suite sat at the flash floor. The durable-state cases
// stay in test_save.
// Keep snapshot buffers in separate stack frames on the ATmega32U4.
inline __attribute__((noinline)) void test_save_cuts(FxTest &test)
{
    test_saveBoxedHPPublicationCuts(test);
    test_saveControllerCaptureHPCuts(test);
    test_saveCheckpointCuts(test);
    test_saveFullJournal(test);
    test_saveEndurance(test);
    test_saveEvolutionPublicationCut(test);
}
