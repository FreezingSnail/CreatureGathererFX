#pragma once
#include <stdint.h>
// Auto-generated – DO NOT EDIT

enum class EventOpcode : uint8_t {
    End = 0,
    Say = 1,
    SetFlag = 2,
    ClearFlag = 3,
    Stop = 4,
    Warp = 5,
    Heal = 6,
    Picker = 7,
    Train = 8,
    Wild = 9,
    ClearLure = 10,
    Plant = 11,
    Harvest = 12,
    Material = 13,
    Heals = 14,
    Xp = 15,
    IfFlag = 16,
    IfNotFlag = 17,
    IfOk = 18,
    IfNotOk = 19,
    IfTrainer = 20,
    IfStage = 21,
    IfGuided = 22,
};
