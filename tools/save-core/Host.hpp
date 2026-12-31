#pragma once
#include <array>
#include <vector>
#include "src/lib/uint24.h"
using __uint24 = uint32_t;
#include "src/fxdata.h"
#include "src/save/SaveFile.hpp"
#include "src/lib/DataTypes.hpp"

using SaveImage = std::array<uint8_t, FX_SAVE_BYTES>;
constexpr size_t CREATURE_ROW_BYTES = sizeof(CreatureData_t);
extern const std::vector<uint8_t> *gPackedData;
bool bootImage(const SaveImage &, SaveFile &);
bool commitImage(SaveFile &);
