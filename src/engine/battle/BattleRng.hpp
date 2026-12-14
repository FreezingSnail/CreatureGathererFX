#pragma once

#include <stdint.h>

// The single production draw arithmetic is shared by the shipping RNG and the
// instrumented test adapter; shipping has no stored-pointer indirection.
#include "../../lib/random.hpp"

namespace battle {

// A bounded draw is supplied by the caller in instrumented builds, keeping
// scripted state out of resident battle state. The callback returns a value in
// [0, bound). Shipping builds compile the bound arithmetic directly instead of
// paying for a stored pointer and an indirect call.
using RngFn = uint8_t (*)(uint8_t bound);
using RngCallback = RngFn;

// The single production formula: one draw for a nonzero bound, no draw for a
// zero bound. Instrumented builds use it behind their injected callback so the
// scripted and shipped draw orders stay identical.
inline __attribute__((always_inline)) uint8_t productionRoll(uint8_t bound)
{
    return bound == 0 ? 0 : randomRoll(0, static_cast<uint8_t>(bound - 1));
}

#if defined(TEST) || defined(FX_READ_COUNTER)
struct Rng {
    RngFn next;

    uint8_t roll(uint8_t bound) const
    {
        return next == nullptr || bound == 0 ? 0 : next(bound);
    }
};

#ifdef __AVR__
static_assert(sizeof(Rng) == 2, "battle RNG seam must remain one AVR pointer");
#endif
#else
struct Rng {
    uint8_t roll(uint8_t bound) const { return productionRoll(bound); }
};

#ifdef __AVR__
static_assert(sizeof(Rng) == 1, "production battle RNG seam carries no state");
#endif
#endif

} // namespace battle
