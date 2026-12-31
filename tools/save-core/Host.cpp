#include "Host.hpp"
#include <cstring>
#include "src/lib/ReadData.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"

const std::vector<uint8_t> *gPackedData = nullptr;

bool bootImage(const SaveImage &image, SaveFile &state) {
    flashFakeReset();
    flashFakeSetBytes(0, image.data(), image.size());
    return storeBoot(state);
}

bool commitImage(SaveFile &state) {
    saveBegin();
    for (int i = 0; i < 64 && saveInProgress(); ++i)
        if (saveStepAdvance(state) == SaveStep::Done)
            return true;
    return false;
}

CreatureData_t getCreatureFromStore(uint8_t id) {
    CreatureData_t result{};
    if (gPackedData == nullptr || id >= Creature::SPECIES_COUNT)
        return result;
    const size_t offset = static_cast<size_t>(CreatureData::creatureData) + static_cast<size_t>(id) * CREATURE_ROW_BYTES;
    if (offset + CREATURE_ROW_BYTES > gPackedData->size())
        return result;
    std::memcpy(&result, gPackedData->data() + offset, sizeof result);
    return result;
}

uint8_t readCreatureMask(uint8_t id) {
    if (gPackedData == nullptr || id >= Creature::SPECIES_COUNT)
        return 0;
    const size_t offset = static_cast<size_t>(AttackMasks::attackMask) + id;
    if (offset >= gPackedData->size())
        return 0;
    return (*gPackedData)[offset];
}
