#pragma once
#include <stdint.h>

namespace Ice {
constexpr uint8_t STEP_PIXELS = 2;
constexpr bool continues(bool onIce, bool canEnter) {
    return onIce && canEnter;
}
}
