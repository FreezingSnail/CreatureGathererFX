#include "ItemNames.hpp"

#ifdef TEST
#include "../../tst/src/FXDataFake.hpp"
#else
#include <ArduboyFX.h>
#endif
#include "../fxdata.h"

namespace item {

uint24_t itemNameAddr(ItemKind kind, uint8_t id)
{
    if (kind == ItemKind::Consumable && id < CONSUMABLE_COUNT) {
        id += 22;
    } else if (kind != ItemKind::Lure || id >= 22) {
        return 0;
    }
    return lureItemLabels + static_cast<uint16_t>(id) * (2 * ITEM_LABEL_WIDTH);
}

} // namespace item
