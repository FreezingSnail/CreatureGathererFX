#pragma once

#include <stdint.h>

#include "../../item/Inventory.hpp"

// LS3 lure-station state, save contract (SaveFile offsets 8/9), cached
// thresholds, held-lure accounting, manual-step progress and the compact modal
// interaction fixture. One active site at a time (fixture sites 0..1); the VM
// opcode execution/decoding and full authored content bind in LS6/LS8.
namespace LureStation {

constexpr uint8_t OP_STATION = 27;      // [27, site_id]
constexpr uint8_t OP_IF_STATION = 28;   // [28, site_id, phase, skip]
constexpr uint8_t SITE_COUNT = 2;
constexpr uint8_t NO_SITE = 0xFF;
constexpr uint8_t LURE_NONE = 0xFF;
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
    Place,
    Reveal,
    Choice,
    Confirm,
    Status,
    WithdrawConfirm,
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
void onManualStep();

void open(uint8_t siteId);
bool openOverlay();
void input(uint8_t buttons);
uint8_t takePendingResult();
void close();
void withdraw();
Page page();
uint8_t cursor();
void drawOverlay();

} // namespace LureStation
