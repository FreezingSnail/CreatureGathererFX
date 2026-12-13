#pragma once

#include <stdint.h>
#include "player/Player.hpp"
extern Player player;

#include "GameState.hpp"
extern GameState gameState;

#include "engine/ModeState.hpp"

#include "plants/PlantGamestate.hpp"
extern PlantGameState plants;

#include "engine/menu/DialogMenu.hpp"
extern DialogMenu dialogMenu;

// Event handlers queue authored say dialog on the ordinary shipping profile
// (World guide/door dispatch), so the queue is always present. There is no
// VM-profile selector left to toggle it.
#define CGFX_DIALOG_QUEUE_ENABLED 1

#include "engine/menu/MenuV2.hpp"
extern MenuV2 menu;

#include "vm/ScriptVM.hpp"
extern ScriptVm vm;

extern uint8_t *buffer;

#ifdef TEST
extern uint8_t sBuffer[1024];
#endif
