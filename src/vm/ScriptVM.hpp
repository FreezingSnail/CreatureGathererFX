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
// The core is stateless: it borrows the caller's slot only for the call and
// returns at most one four-byte request {kind, a, b, c} by value. No slot
// pointer is stored or escapes, and the core never mutates
// gameState.playerLocation — applying a Warp is the caller's job. Say queues
// through dialogMenu and Set/ClearFlag mutate gameState flags immediately.
// Terminal effects (Warp/Picker/Train) are returned, not entered; the
// caller (World) consumes the returned request directly — there is no
// staging wrapper left to discard Picker/Train. Heal is a
// non-terminal immediate effect (packet .9): executing it only records
// the pending heal and the body continues (a following say queues, a
// following terminal request still returns), yielding one Heal request
// at End/Stop for the caller to apply to the occupied party. If a
// terminal follows a pending heal, the interpreter applies the heal
// itself before returning so the authored order is preserved in the
// same dispatch. Plant/Harvest are likewise non-terminal immediate
// effects (packet .10): executing one records a pending Plant/Harvest
// request and the body continues (a following say still queues and a
// following if-ok reads the harvest result), yielding one Plant or
// Harvest request at End/Stop for the caller (World) to apply to the
// plant stages and bag. Stage guards read the stage fact this dispatch
// maintains locally: plant moves the local stage 0->1 and a successful
// harvest probe moves it 3->1, so guards after those operations in the
// same body see the authored current state. A terminal following a
// pending Plant/Harvest stops as UnhandledEffect (no labelled plot body
// does this; the effect is never silently dropped). Heals/Xp
// (packet .12) execute immediately in authored order during dispatch,
// consuming the copied foe facts in EventFacts; neither writes `ok`
// (only Harvest does), so a following `if ok` / `if !ok` still reads
// the harvest outcome. ClearLure
// executes immediately during dispatch (LureZone::clear, authored
// order, no item removal) so a following say/warp still runs and the
// one returned request need not carry it. Any other effect with no
// consumer yet returns UnhandledEffect instead of being silently
// skipped, so a claimed execution path fails loudly until its
// gameplay packet lands the consumer.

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
// foeSpecies/foeLevel: defeated foe facts copied by value before battle
// teardown (packet .12, from BattleResultFacts identity/level at the
// world dispatch); Xp reads foeLevel. Only the wild_win dispatch
// supplies them -- every other dispatch leaves them zero and its body
// cannot legally contain those ops.
// boxResult: the P09 LureZone::BoxResult value copied by value into the
// chosen/refused dispatch (P11 producer decision). §2 defines no refusal
// predicate syntax, so no guard reads it yet; it is carried so a future
// predicate can, without a per-frame metadata read.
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
    uint8_t boxResult;
    uint8_t foeSpecies;
    uint8_t foeLevel;
    __attribute__((always_inline)) EventFacts()
        : trainer(0), stagePlot(0xFF), stage(0), ok(0), boxResult(0xFF),
          foeSpecies(0), foeLevel(0) {}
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
    // Battle text subset (packet P08): execute one text-only body under the
    // world-visible battle contract (battle_open/draw_hit/draw_miss/
    // draw_full). Only Say, SetFlag, ClearFlag, Stop and End ordinary ops
    // and IfFlag/IfNotFlag guards are legal; every other effect or guard,
    // a guard before a guard/End, a bad say span/index or insufficient
    // queue room rejects the WHOLE body in a validation pass before any
    // page enqueues or any flag writes, so a rejected body has no partial
    // effect. Pages enqueue by value into dialogMenu (never a borrowed
    // world.script slot); returns the page count queued (0 on rejection).
    // runBattleBody is the RAM-body form used by host/device fixtures;
    // runBattleSlot streams one 128-byte global slot by FX offset. Neither
    // keeps a slot pointer after returning.
    uint8_t runBattleBody(const uint8_t *body, uint8_t length) const;
    uint8_t runBattleSlot(uint24_t scriptsBase, uint8_t globalIndex) const;
};
