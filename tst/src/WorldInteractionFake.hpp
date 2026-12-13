#pragma once

#include "../../src/lib/uint24.h"
#include <stdint.h>

namespace worldInteractionFake {
extern bool pressedA;
extern uint24_t scriptsBase;
extern uint8_t slotBytes[128];
extern uint16_t readCount;
extern uint24_t lastAddress;
extern uint8_t lastLength;
extern uint8_t *lastScript;
extern uint16_t runCount;
extern uint16_t currentTile;
extern uint16_t targetTile;
extern uint8_t runFirstByte;
extern uint8_t pickerButtons;
// Preset EventRequest returned by the fake VM run seam (kind is an
// EventRequestKind value; a/b/c are its operands). World must consume it
// exactly as it consumes a real runLocal result.
extern uint8_t requestKind;
extern uint8_t requestA;
extern uint8_t requestB;
extern uint8_t requestC;

void reset();
}
