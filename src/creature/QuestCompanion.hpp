#pragma once
#include <stdint.h>

// Only species whose ordinary recruitment routes have been retired. The
// authoring validator and the storage menu share this one-time species list.
constexpr bool isQuestCompanion(uint8_t species) {
    return species == 91 || species == 67; // BuoyBud and SugarGlass
}
