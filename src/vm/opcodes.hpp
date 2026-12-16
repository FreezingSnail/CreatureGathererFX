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
    ClearLure = 9,
    Plant = 10,
    Harvest = 11,
    Heals = 12,
    Xp = 13,
    IfFlag = 14,
    IfNotFlag = 15,
    IfOk = 16,
    IfNotOk = 17,
    IfTrainer = 18,
    IfStage = 19,
    GiveLure = 20,
    PickerStarter = 21,
    PickerRegular = 22,
    Move = 23,
    Field = 24,
    Station = 27,
    IfStation = 28,
};
