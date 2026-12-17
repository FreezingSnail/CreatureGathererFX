#include "PlantStage.hpp"

void PlantStage::increment(uint8_t index) {
    uint8_t &b = value[index >> 2];
    const uint8_t which = index & 0x03;
    uint8_t delta = (which & 1) ? 4 : 1;
#ifdef __AVR__
    if (which & 2) delta = __builtin_avr_swap(delta);
#else
    if (which & 2) delta = static_cast<uint8_t>(delta << 4);
#endif
    const uint8_t mask = static_cast<uint8_t>(delta * 3u);
    b = static_cast<uint8_t>((b & ~mask) | ((b + delta) & mask));
}

void PlantStage::incrementAll() {
    // Per two-bit slot: 0->0 (empty never self-plants), 1->2, 2->3, 3->3
    // (mature holds instead of wrapping to empty). The even-bit/odd-bit masks
    // work every slot in a byte at once: the low bit of each pair shifts up and
    // the high bit is kept, so 3 stays 3 rather than carrying out.
    for (uint8_t i = 0; i < sizeof(value); ++i) {
        const uint8_t low = static_cast<uint8_t>(value[i] & 0x55u);
        const uint8_t high = static_cast<uint8_t>(value[i] & 0xAAu);
        const uint8_t carried = static_cast<uint8_t>((low << 1) | high);
        value[i] = static_cast<uint8_t>((carried & 0xAAu) | (high >> 1));
    }
}

__attribute__((noinline)) uint8_t PlantStage::getStage(uint8_t index) {
    uint8_t b = value[index >> 2];
#ifdef __AVR__
    if (index & 0x02) b = __builtin_avr_swap(b);
#else
    if (index & 0x02) b = static_cast<uint8_t>(b >> 4);
#endif
    if (index & 0x01) b = static_cast<uint8_t>(b >> 2);
    return static_cast<uint8_t>(b & 0x03);
}
