#include "SaveFile.hpp"
#include <string.h>
#include "../creature/Creature.hpp"
#include "Compaction.hpp"
#include "../item/ItemIds.hpp"
#include "../item/Inventory.hpp"

// Keep the progress bits live in the snapshot tail to avoid a second RAM copy.
SaveFile saveState = {};
WorldProgress &worldProgress() { return saveState.progress; }

void recordSeen(uint8_t id) {
    if (id >= Creature::SPECIES_COUNT) return;
    if (Creature::SPECIES_COUNT <= 64) {
        uint8_t &entry = worldProgress().species[id];
        if (!entry) entry = 'S';
        return;
    }
    uint8_t &entry = worldProgress().species[id & 63];
    if (!(id & 0x40)) {
        if (!(entry & 0x40)) entry |= 'S';
    } else {
        entry |= 0x20;
    }
}

uint8_t speciesStatus(uint8_t id) {
    if (id >= Creature::SPECIES_COUNT) return 0;
    if (Creature::SPECIES_COUNT <= 64) return worldProgress().species[id];
    const uint8_t entry = worldProgress().species[id & 63];
    if (!(id & 0x40)) return entry & 0x5F;
    return entry & 0x80 ? 'O' : (entry & 0x20 ? 'S' : 0);
}

void recordOwned(uint8_t id) {
    if (id >= Creature::SPECIES_COUNT) return;
    if (Creature::SPECIES_COUNT <= 64) {
        uint8_t &entry = worldProgress().species[id];
        entry = 'O';
        return;
    }
    uint8_t &entry = worldProgress().species[id & 63];
    if (!(id & 0x40)) entry = (entry & 0xA0) | 'O';
    else entry |= 0x80;
}

// Share one shift and address calculation across both field interactions
// and the chest renderer. The callers bound their respective table IDs.
__attribute__((noinline)) bool progressBit(uint8_t index, bool mark) {
    const uint8_t byte = index >> 3;
    uint8_t &bits = reinterpret_cast<uint8_t *>(&saveState.progress)[byte];
    const uint8_t mask = 1u << (index & 7);
    if (mark) bits |= mask;
    return bits & mask;
}

void saveFileEncode(const SaveFile &in, uint8_t offset, uint8_t *out, uint8_t count)
{
    for (uint8_t i = 0; i < count; ++i) {
        const uint8_t at = offset + i;
        out[i] = at < 2 ? static_cast<uint8_t>(in.playerLocation >> (8 * at))
                       : reinterpret_cast<const uint8_t *>(&in)[at];
    }
}
void saveFileDecode(const uint8_t *in, SaveFile &out)
{
    out.playerLocation = static_cast<uint16_t>(in[0]) | (static_cast<uint16_t>(in[1]) << 8);
    memcpy(reinterpret_cast<uint8_t *>(&out) + 2, in + 2, SAVE_SNAPSHOT_BYTES - 2);
}
bool saveFileLoad(SaveFile &out) { return storeBoot(out); }

#ifdef TEST
bool saveSnapshotByteValid(uint8_t offset, uint8_t byte)
{
    if (offset >= offsetof(SaveFile, lures) && offset < offsetof(SaveFile, keyItems)) return byte <= item::COUNT_MAX;
    if (offset > offsetof(SaveFile, keyItems) && offset < offsetof(SaveFile, coins)) return byte == 0;
    return true;
}
bool savePartySlotsValid(const uint8_t slots[3])
{
    for (uint8_t i = 0; i < 3; ++i) {
        if (slots[i] != 255 && slots[i] >= STORE_CAPACITY) return false;
        for (uint8_t j = 0; j < i; ++j)
            if (slots[i] != 255 && slots[i] == slots[j]) return false;
    }
    return true;
}
bool saveFileValid(const SaveFile &in)
{
    if (!savePartySlotsValid(in.partySlots)) return false;
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&in);
    for (uint8_t i = 2; i < SAVE_SNAPSHOT_BYTES; ++i)
        if (!saveSnapshotByteValid(i, bytes[i])) return false;
    return true;
}
#endif
