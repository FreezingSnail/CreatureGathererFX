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
namespace {
// All seven authored stations offer the four common families. The second
// threshold retains the old shore fixture value for wire validation.
constexpr uint8_t kStationGroupMask[STATION_MAX_SITES] = {
    0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F, 0x0F,
};
constexpr uint8_t kStationReady[STATION_MAX_SITES] = {12, 14, 12, 12, 12, 12, 12};
constexpr uint8_t kSpecialLureSite[10] = {2, 5, 3, 2, 6, 3, 1, 3, 2, 6};
}
bool saveSnapshotByteValid(uint8_t offset, uint8_t byte)
{
    if (offset >= 27 && offset < 59) return byte <= item::COUNT_MAX;
    if (offset == 8) {
        if (byte == 0) return true;
        const uint8_t site = byte >> 5;
        const uint8_t lurePlusOne = byte & 0x1F;
        if (site >= STATION_MAX_SITES || lurePlusOne < 1 ||
            lurePlusOne > STATION_LURE_MAX)
            return false;
        const uint8_t lure = static_cast<uint8_t>(lurePlusOne - 1);
        if (lure >= 12) return kSpecialLureSite[lure - 12] == site;
        const uint8_t type = static_cast<uint8_t>(lure / 3);
        return (kStationGroupMask[site] & (1u << type)) != 0;
    }
    if (offset == 9) return byte <= STATION_MAX_READY_STEPS;
    if (offset >= 60 && offset < 63) return byte == 0;
    return true; // offsets 2..7 story flags; offset 63 coins (COIN_MAX = 255)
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
    if (in.stationIdentity == 0) return in.stationProgress == 0;
    const uint8_t site = in.stationIdentity >> 5;
    if (site >= STATION_MAX_SITES) return false;
    return in.stationProgress <= kStationReady[site];
}
bool saveStationHoldValid(const SaveFile &in, const item::Inventory &inv)
{
    if (in.stationIdentity == 0) return true;
    const uint8_t site = in.stationIdentity >> 5;
    const uint8_t lurePlusOne = in.stationIdentity & 0x1F;
    if (site >= STATION_MAX_SITES || lurePlusOne < 1 ||
        lurePlusOne > STATION_LURE_MAX)
        return false;
    const uint8_t lure = static_cast<uint8_t>(lurePlusOne - 1);
    if (lure >= 12) {
        if (kSpecialLureSite[lure - 12] != site) return false;
    } else {
        const uint8_t type = static_cast<uint8_t>(lure / 3);
        if ((kStationGroupMask[site] & (1u << type)) == 0) return false;
    }
    return item::inventoryCount(inv, item::ItemKind::Lure, lure) != 0;
}
#endif
