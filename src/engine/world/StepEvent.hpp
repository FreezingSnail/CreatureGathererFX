#pragma once

#include <stdint.h>

#include "Encounter.hpp"

void onStepCell(uint8_t cell);
#ifdef TEST
void onStep(uint16_t tile);
#endif

#if defined(TEST) || defined(FX_READ_COUNTER)
namespace StepEventTest {
void setEncounterRng(Encounter::Rng rng);
}
#endif
