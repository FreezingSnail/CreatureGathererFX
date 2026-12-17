#pragma once
#include <stdint.h>
#include "../item/ItemIds.hpp"
#include "PlantPair.hpp"
#include "PlantStage.hpp"

// The single authored first-beta plant plot. It is map tile (14,2), the plant
// GID 551 (PROP_PLANTABLE) in data/beta-area.toml; the pocket box at (9,2) is a
// separate GID 545. The plant state carries no per-tile metadata, so the world
// hook addresses this plot by its packed PlantStage index.
constexpr uint8_t FIRST_BETA_PLOT_INDEX = 0;
// The authored harvest reward (data/beta-area.toml [plant_source]:
// type 0 / tier 1 lure, canonical item id type*3+tier = 1). The VM probes
// this bag count for the transient ok fact and World adds exactly this item
// on a successful harvest request, so the reward identity lives in one
// place beside the plot it comes from.
constexpr uint8_t FIRST_BETA_HARVEST_ITEM = item::lureId(0, 1);

class PlantGameState {
  public:
    // make dev adds CGFX_DEV so the single-beta plot can be iterated quickly;
    // shipping, mini, demos and device tests keep the authored 128-step pace.
#ifdef CGFX_DEV
    static constexpr uint8_t GROWTH_STEPS = 8;
#else
    static constexpr uint8_t GROWTH_STEPS = 128;
#endif

    PlantStage plantStages;
    PlantPair plantPairs[2];
    uint8_t ticker = 0;

    void tick();
    void save();
    void load(uint8_t mapIndex);
    void changeArea(uint8_t mapIndex);
};

// Frames within the appended pocketProps image: the authored plot (GID 551)
// uses its RAM stage (0 empty .. 3 mature) and the deposit box (GID 545) uses
// the LS4 station four-frame base (4 empty, 5 baited, 6 tracks, 7 ready). Any
// other tile keeps the shared tile sheet.
constexpr uint8_t POCKET_PROPS_NONE = 0xFF;
namespace LureStation { uint8_t boxFrame(); uint8_t boxFrameForSite(uint8_t site); }
constexpr uint8_t pocketPropsFrame(uint16_t tileId, uint8_t plotStage) {
    return tileId == 551 ? plotStage
                         : (tileId == 545 ? LureStation::boxFrame() : POCKET_PROPS_NONE);
}