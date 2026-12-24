#pragma once

#include <stdint.h>

#include "../../item/Inventory.hpp"

// Lure-station state, save contract (SaveFile offsets 8/9), cached
// thresholds, held-lure accounting, manual-step progress and the modal
// placement/return/recruitment flow. One active site at a time across the
// generated Stations rows; the VM guard/request and World own the script side.
namespace LureStation {

constexpr uint8_t OP_STATION = 27;      // [27, site_id]
constexpr uint8_t OP_IF_STATION = 28;   // [28, site_id, phase, skip]
constexpr uint8_t SITE_COUNT = 7;
constexpr uint8_t NO_SITE = 0xFF;
constexpr uint8_t LURE_NONE = 0xFF;
constexpr uint8_t NO_ROUTE = 0xFF;
constexpr uint8_t TRACKS_STEPS = 6;
constexpr uint8_t READY_STEPS = 12;

enum class Phase : uint8_t {
    Empty = 0,
    Baited = 1,
    Tracks = 2,
    Ready = 3,
    Busy = 4,
    Invalid = 0xFF,
};

enum class Page : uint8_t {
    Closed = 0,
    Reveal, // active: staged arrival; active cleared: brief joining cue
    Choice,
    Confirm,
    DrawConfirm,
    Status,
    WithdrawConfirm,
    Busy,
};

void reset();
void capture(uint8_t &identity, uint8_t &steps);
void restore(uint8_t identity, uint8_t steps);
uint8_t phase(uint8_t siteId);
uint8_t activeSite();
uint8_t activeLure();
uint8_t activeSteps();
bool active();
uint8_t boxFrame();
uint8_t boxFrameForSite(uint8_t site);
void onManualStep();

void open(uint8_t siteId);
void placeSelected(uint8_t siteId, uint8_t row, uint8_t lureId);
bool openOverlay();
void input(uint8_t buttons);
uint8_t takePendingResult();
void close();
void withdraw();
Page page();
uint8_t cursor();
// LS7 reveal staging: offer row currently shown on the Reveal page
// (0..2, one at a time from the cached offers; no FX metadata read).
uint8_t revealStep();
uint8_t routeForLure(uint8_t siteId, uint8_t lureId);
void routeData(uint8_t route, uint8_t out[5]);
bool drawAvailable();
uint8_t drawReward();
bool drawFull();
void drawOverlay();

// Generated Stations row helpers shared with the box offer transaction. The
// shipping build reads the packed descriptor at transitions; test builds
// substitute the LS2 two-site fixture rows. rowForSite returns the packed row
// index or 0xFF when the site has no authored row.
constexpr uint8_t NO_ROW = 0xFF;
uint8_t rowForSite(uint8_t siteId);
uint8_t groupMask(uint8_t row);

} // namespace LureStation
