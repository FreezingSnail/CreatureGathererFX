#pragma once
#include <stdint.h>

#include "opcodes.hpp"
#include "../GameState.hpp"
#include "../lib/uint24.h"

#define MAP_WIDTH 256
#define MAP_HEIGHT 256
#define To1D(x, y) ((y) * MAP_WIDTH + (x))

// Compact event interpreter (design §§4.2-4.4, 5.1-5.2; packet mmgg.6).
//
// Bodies are the candidate-compiler wire format:
//  - local slot: records {tag, x, y, bodyLength, body...} terminated by a
//    zero tag byte; tag 1 = stand, 2 = face. A body ends with End (0) and
//    the length includes that terminator.
//  - global slot: one bare body starting at byte zero.
// A paged Say (packet P07) is [Say, page_count, page_count x BE-u16 text
// index]: one guarded instruction whose pages enqueue in order, one page
// per fresh A dismissal. A guard opcode (14..19) prefixes exactly one
// ordinary instruction and carries the guarded instruction's encoded byte
// length as its skip operand; the interpreter evaluates the guard against
// current state when reached, then either executes that one instruction or
// advances by the encoded skip directly (no width recomputation). The
// compiler emits the skip and the host profile re-decodes every shipped cart
// against it, so truncation, nested guards and a skip that does not land on
// the next instruction are rejected before packing.
//
// The core is stateless: it borrows the caller's body only for the call and
// returns at most one four-byte request {kind, a, b, c} by value. No slot
// pointer is stored or escapes, and the core never mutates
// gameState.playerLocation — applying a Warp is the caller's job. Say queues
// through dialogMenu (u8 page id + continuation) and Set/ClearFlag mutate
// gameState flags immediately. Terminal effects (Warp/Picker/Train/Field/
// Shop/Arena/Station/Move) are returned, not entered; the caller (World)
// consumes the returned request directly. Heal executes immediately on the
// occupied party (the World Heal consumer remains for synthetic callers).
// Plant/Harvest are non-terminal effects (packet .10): executing one records
// the single pending Plant/Harvest request, updates the local stage fact
// (plant 0->1; successful harvest 3->1), and continues so following says and
// if-ok guards read the authored result; End/Stop returns that request to
// World. The host profile rejects a terminal request or second plot effect
// after a pending Plant/Harvest, so one returned request suffices. Heals/Xp
// (packet .12) execute immediately in authored order during dispatch,
// consuming the copied foe level in EventFacts; neither writes `ok` (only
// Harvest does). ClearLure executes immediately (LureZone::clear, authored
// order, no item removal). Unknown opcodes and malformed spans are rejected
// by the host profile before packing rather than returned as effects.

enum class EventRequestKind : uint8_t {
    None = 0,
    Warp = 1,
    Picker = 2,        // legacy lure-derived group (opcode 7)
    Train = 3,
    Wild = 4,
    UnhandledEffect = 5,
    Heal = 6,
    Plant = 7,
    Harvest = 8,
    PickerStarter = 9, // stored offer group 0 (starter triple)
    PickerRegular = 10, // lure-derived group (type + 1)
    Move = 11, // P13: a = dir 0..3 (n,e,s,w), b = steps 1..8
    Station = 12, // LS1: a = station site id, World owns the modal loop
    Field = 13, // FF-2: a = field source id, World owns outcome/store
    Shop = 14, // SS-2: a = shop id, World owns the list/buy overlay
    Arena = 15, // AR-2: a = arena bout id, World owns pre-battle/outcome
};

struct EventRequest {
    uint8_t kind; // EventRequestKind
    uint8_t a;
    uint8_t b;
    uint8_t c;
};

// Facts supplied by value by the caller for one dispatch (design §4.4).
// trainer: row for IfTrainer. ok: transient guard fact, 0 = false.
// stage: stage of plot stagePlot for IfStage. The caller supplies the
// one plot fact per dispatch (World reads the authored plot's live stage,
// packet .10); Plant/Harvest update this local copy as they execute.
// foeLevel: defeated foe level copied by value before battle teardown
// (packet .12, from BattleResultFacts level at the world dispatch); Xp
// reads foeLevel. Only the wild_win dispatch supplies it -- every other
// dispatch leaves it zero and its body cannot legally contain that op.
// W0-4: World sets stagePlot to this sentinel for local dispatch; the first
// stage guard loads the live plant stage for its plot operand (one plot per
// compiled body, every authored plot record starts with stage guards) instead
// of receiving a fixed plot 0 fact.
constexpr uint8_t PLOT_STAGE_DYNAMIC = 0xFE;

struct EventFacts {
    uint8_t trainer;
    uint8_t stagePlot;
    uint8_t stage;
    uint8_t ok;
    uint8_t foeLevel;
    __attribute__((always_inline)) EventFacts()
        : trainer(0), stagePlot(0xFF), stage(0), ok(0), foeLevel(0) {}
};

enum class EventRecordTag : uint8_t {
    Stand = 1,
    Face = 2,
};

class ScriptVm {
  public:
    // Run the first matching local record. A stand record matching
    // currentTile wins over any face record matching facedTile; within a
    // tag the first exact record wins. current and faced stay distinct:
    // stand compares currentTile only, face compares facedTile only.
    EventRequest runLocal(const uint8_t *slot, uint16_t currentTile,
                          uint16_t facedTile, EventFacts facts) const;
    // Run one bare global body (slots 2048..2059).
    EventRequest runGlobal(const uint8_t *slot, EventFacts facts) const;
    // Run one bounded body: at most `length` bytes are read.
    EventRequest runBody(const uint8_t *body, uint8_t length,
                         EventFacts facts) const;
    // Battle text subset (packet P08): the shared interpreter executes a
    // battle body restricted by the host script profile to Say/SetFlag/
    // ClearFlag/Stop/End and IfFlag/IfNotFlag guards, at most 24 bytes
    // including End and at most six queued pages. Pages enqueue by value
    // into dialogMenu (never a borrowed world.script slot); returns the page
    // count queued. runBattleBody is the RAM-body form used by host/device
    // fixtures; runBattleSlot reads the bounded global body once from FX
    // into a temporary 24-byte stack buffer. Neither keeps a slot pointer
    // after returning.
    uint8_t runBattleBody(const uint8_t *body, uint8_t length) const;
    uint8_t runBattleSlot(uint24_t scriptsBase, uint8_t globalIndex) const;
};
