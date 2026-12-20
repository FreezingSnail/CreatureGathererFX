#pragma once
#include <stddef.h>
#include <stdint.h>

constexpr uint8_t SAVE_VERSION = 4;
constexpr uint8_t PARTY_MAX = 3;
// The original 64-byte v3 prefix stays in place. The extra 24 bytes use
// spare space before the first store record at sector offset 112.
constexpr uint8_t SAVE_SNAPSHOT_BYTES = 88;
struct WorldProgress {
    uint8_t defeated[16];
    uint8_t opened[8];
};
WorldProgress &worldProgress();
// Bits 0..127 are trainer rows. Bits 128..191 are chest rows.
constexpr uint8_t CHEST_BIT_BASE = 128;
bool progressBit(uint8_t index, bool mark = false);
// LS1 proof contract: story flags occupy offsets 2..7 (48 bits), the active
// station identity/progress occupy offsets 8/9, and offset 63 is the one-byte
// coin wallet. All later v3 offsets are unchanged.
constexpr uint8_t STORY_FLAG_BYTES = 6;
constexpr uint8_t COIN_MAX = 255;
constexpr uint8_t STATION_MAX_SITES = 2;    // LS1/LS2 fixture sites 0..1
constexpr uint8_t STATION_LURE_MAX = 12;    // supported lure types 0..3
constexpr uint8_t STATION_READY_STEPS = 12; // LS1/LS2 site 0 default ready
constexpr uint8_t STATION_MAX_READY_STEPS = 14; // LS2 fixture site 1 ready

// Byte arrays have explicit wire offsets; location is encoded little-endian.
struct SaveFile {
    uint16_t playerLocation;
    uint8_t flags[STORY_FLAG_BYTES];
    uint8_t stationIdentity;
    uint8_t stationProgress;
    uint8_t partySlots[3];
    uint8_t partyHP[3];
    uint8_t plantStages[8];
    uint8_t plantPairs[2];
    uint8_t plantTicker;
    uint8_t lures[24];
    uint8_t consumables[8];
    uint8_t keyItems[4];
    uint8_t coins;
    WorldProgress progress;
};
static_assert(offsetof(SaveFile, progress) == 64 && 16 + SAVE_SNAPSHOT_BYTES <= 112, "Store layout");
static_assert(sizeof(SaveFile) == SAVE_SNAPSHOT_BYTES, "Snapshot size is fixed");
// Bytes 0..63 keep the v3 wire offsets, so a development save written before
// the trailing reserve was dropped still reads back with identical live fields.
static_assert(offsetof(SaveFile, flags) == 2 && offsetof(SaveFile, stationIdentity) == 8 &&
              offsetof(SaveFile, stationProgress) == 9 && offsetof(SaveFile, partySlots) == 10 &&
              offsetof(SaveFile, partyHP) == 13 && offsetof(SaveFile, plantStages) == 16 &&
              offsetof(SaveFile, plantPairs) == 24 && offsetof(SaveFile, plantTicker) == 26 &&
              offsetof(SaveFile, lures) == 27 && offsetof(SaveFile, consumables) == 51 &&
              offsetof(SaveFile, keyItems) == 59 && offsetof(SaveFile, coins) == 63,
              "v3 snapshot wire offsets are unchanged");
void saveFileEncode(const SaveFile &in, uint8_t offset, uint8_t *out, uint8_t count);
void saveFileDecode(const uint8_t *in, SaveFile &out);
bool saveFileLoad(SaveFile &out);
#ifdef TEST
// Test-only snapshot validators: the shipping image performs no runtime
// validation of snapshot bytes; the host suite owns these checks.
bool saveFileValid(const SaveFile &in);
bool saveSnapshotByteValid(uint8_t offset, uint8_t byte);
bool savePartySlotsValid(const uint8_t slots[3]);
namespace item { struct Inventory; }
bool saveStationHoldValid(const SaveFile &in, const item::Inventory &inv);
#endif
