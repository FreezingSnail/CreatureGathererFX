#pragma once
#include <stddef.h>
#include <stdint.h>

constexpr uint8_t SAVE_VERSION = 3;
constexpr uint8_t PARTY_MAX = 3;
// A17 development snapshot: the live fields occupy 63 bytes and one reserved
// byte reaches exactly one 64-byte checkpoint transfer. The retired 32 trailing
// reserve bytes are gone; no old-save migration is required because bytes
// 0..63 of the v3 wire format are unchanged.
constexpr uint8_t SAVE_SNAPSHOT_BYTES = 64;

// Byte arrays have explicit wire offsets; location is encoded little-endian.
struct SaveFile {
    uint16_t playerLocation;
    uint8_t flags[8];
    uint8_t partySlots[3];
    uint8_t partyHP[3];
    uint8_t plantStages[8];
    uint8_t plantPairs[2];
    uint8_t plantTicker;
    uint8_t lures[24];
    uint8_t consumables[8];
    uint8_t keyItems[4];
    uint8_t future[1];
};
static_assert(sizeof(SaveFile) == SAVE_SNAPSHOT_BYTES, "Snapshot size is fixed");
// Bytes 0..63 keep the v3 wire offsets, so a development save written before
// the trailing reserve was dropped still reads back with identical live fields.
static_assert(offsetof(SaveFile, flags) == 2 && offsetof(SaveFile, partySlots) == 10 &&
              offsetof(SaveFile, partyHP) == 13 && offsetof(SaveFile, plantStages) == 16 &&
              offsetof(SaveFile, plantPairs) == 24 && offsetof(SaveFile, plantTicker) == 26 &&
              offsetof(SaveFile, lures) == 27 && offsetof(SaveFile, consumables) == 51 &&
              offsetof(SaveFile, keyItems) == 59 && offsetof(SaveFile, future) == 63,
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
#endif
