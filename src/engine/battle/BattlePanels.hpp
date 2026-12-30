#pragma once
#include "../../fxdata.h"

namespace BattlePanels {
// The contiguous raw banks use the same 128x24 aligned read as script pages.
static_assert((wildPanels - dialogPanels) % 384 == 0, "unaligned encounter panels");
constexpr uint16_t Wild = (wildPanels - dialogPanels) / 384;
constexpr uint16_t Hit = Wild + 128;
constexpr uint16_t Recovery = Hit + 22;
} // namespace BattlePanels
