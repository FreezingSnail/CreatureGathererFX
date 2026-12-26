#pragma once
#include <stddef.h>
#include <stdint.h>

constexpr uint8_t SAVE_VERSION = 12;
constexpr uint8_t PARTY_MAX = 3;
// The snapshot starts at byte 16 and ends before the store at byte 192.
constexpr uint8_t SAVE_SNAPSHOT_BYTES = 160;
struct WorldProgress {
    uint8_t defeated[16];
    uint8_t opened[8];
    // One legacy byte per original species. Its 0/S/O value retains the v6
    // wire encoding; bit5 and bit7 record seen/ever-owned for ids 64..127.
    // Current possession is derived from the store and never saved here.
    uint8_t species[64];
};
WorldProgress &worldProgress();
uint8_t speciesStatus(uint8_t id);
void recordSeen(uint8_t id);
void recordOwned(uint8_t id);
// Bits 0..127 are trainer rows. Bits 128..191 are chest rows.
constexpr uint8_t CHEST_BIT_BASE = 128;
bool progressBit(uint8_t index, bool mark = false);
constexpr uint8_t STORY_FLAG_BYTES = 16;
constexpr uint8_t COIN_MAX = 255;

// Byte arrays have explicit wire offsets; location is encoded little-endian.
struct SaveFile {
    uint16_t playerLocation;
    uint8_t flags[STORY_FLAG_BYTES];
    uint8_t partySlots[3];
    uint8_t partyHP[3];
    // Reserved block retains the snapshot offsets while planting state is gone.
    uint8_t lureBookReserved[11];
    uint8_t lures[24];
    uint8_t consumables[8];
    uint8_t keyItems[4];
    uint8_t coins;
    WorldProgress progress;
};
static_assert(offsetof(SaveFile, progress) == 72 && 16 + SAVE_SNAPSHOT_BYTES <= 192, "Store layout");
static_assert(sizeof(SaveFile) == SAVE_SNAPSHOT_BYTES, "Snapshot size is fixed");
static_assert(offsetof(SaveFile, flags) == 2 && offsetof(SaveFile, partySlots) == 18 &&
              offsetof(SaveFile, partyHP) == 21 && offsetof(SaveFile, lureBookReserved) == 24 &&
              offsetof(SaveFile, lures) == 35 && offsetof(SaveFile, consumables) == 59 &&
              offsetof(SaveFile, keyItems) == 67 && offsetof(SaveFile, coins) == 71,
              "snapshot wire offsets");
void saveFileEncode(const SaveFile &in, uint8_t offset, uint8_t *out, uint8_t count);
void saveFileDecode(const uint8_t *in, SaveFile &out);
bool saveFileLoad(SaveFile &out);
#ifdef TEST
// Test-only snapshot validators: the shipping image performs no runtime
// validation of snapshot bytes; the host suite owns these checks.
bool saveFileValid(const SaveFile &in);
bool saveSnapshotByteValid(uint8_t offset, uint8_t byte);
bool savePartySlotsValid(const uint8_t slots[3]);
#endif
