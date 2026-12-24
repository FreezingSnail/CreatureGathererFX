#include "ItemNames.hpp"

#ifdef TEST
#include "../../tst/src/FXDataFake.hpp"
#else
#include <ArduboyFX.h>
#endif
#include "../fxdata.h"

namespace item {

ItemName itemNameAddr(ItemKind kind, uint8_t id)
{
    ItemName name = {};
    uint8_t row = 0xFF;
    if (kind == ItemKind::Lure && id < 22) {
        row = id;
    } else if (kind == ItemKind::Consumable && id < CONSUMABLE_COUNT) {
        row = static_cast<uint8_t>(22 + id);
    }
    if (row != 0xFF) {
        name.part[0] = lureItemLabels + static_cast<uint16_t>(row) * 160;
        name.parts = 1;
    }
    return name;
}

} // namespace item
