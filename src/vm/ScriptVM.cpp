#include "ScriptVM.hpp"
#include "../engine/battle/BattleFlow.hpp"
#include "../engine/world/LureZone.hpp"
#include "../lib/FxReadCounter.hpp"
#include "../globals.hpp"
#include "../flags/flag_bit_array.hpp"
#include "../item/Inventory.hpp"
#include <stdint.h>

#ifdef TEST
extern uint16_t readScriptTextCountForTest();
#else
#include "../fxdata.h"
// ReadFXu16 uses little endian framing for the raw map text table.
uint16_t ReadFXu16(uint24_t addr);
#endif

namespace {

EventRequest makeRequest(EventRequestKind kind, uint8_t a = 0, uint8_t b = 0,
                         uint8_t c = 0) {
    EventRequest request;
    request.kind = static_cast<uint8_t>(kind);
    request.a = a;
    request.b = b;
    request.c = c;
    return request;
}

uint16_t scriptTextCount() {
#ifdef TEST
    return readScriptTextCountForTest();
#else
    const uint16_t count = ReadFXu16(raw_map_text);
    // The direct read above bypasses the counted FxRead path, so there is
    // no counted delta to declare exact: declare the current allowance
    // (reward reads earlier in this dispatch already declared theirs).
    FxReadCounter::transitionCurrent();
    return count;
#endif
}

bool validFlagIndex(uint16_t index) {
    return index < static_cast<uint16_t>(sizeof(FLAG_BIT_ARRAY) * 8);
}

bool flagIsSet(uint8_t index) {
    return validFlagIndex(index) && gameState.getFlag(index);
}

// Operand width excluding the opcode byte (design §5.2). The host profile
// guard independently enforces the same widths plus guard skip equality on
// every shipped cart; the interpreter derives instruction advance from
// this table and consumes (but does not need) skip bytes. Say is the one
// variable-width ordinary instruction (packet P07): payload byte 0 is the
// page count and the width is 1 + 2*pages, derived at its decode site.
uint8_t payloadWidth(EventOpcode opcode) {
    switch (opcode) {
    case EventOpcode::End:
    case EventOpcode::Stop:
    case EventOpcode::Heal:
    case EventOpcode::Picker:
    case EventOpcode::ClearLure:
    case EventOpcode::Heals:
    case EventOpcode::Xp:
    case EventOpcode::Say:
        return 0;
    case EventOpcode::Warp:
        return 2;
    case EventOpcode::SetFlag:
    case EventOpcode::ClearFlag:
    case EventOpcode::Train:
    case EventOpcode::Plant:
    case EventOpcode::Harvest:
        return 1;
    default:
        return 0;
    }
}

uint8_t guardPayloadWidth(EventOpcode opcode) {
    switch (opcode) {
    case EventOpcode::IfOk:
    case EventOpcode::IfNotOk:
        return 1; // skip
    case EventOpcode::IfStage:
        return 3; // plot, stage, skip
    default:
        return 2; // operand, skip (flag / trainer)
    }
}

bool isGuardCode(uint8_t raw) {
    return raw >= static_cast<uint8_t>(EventOpcode::IfFlag) &&
           raw <= static_cast<uint8_t>(EventOpcode::IfStage);
}

} // namespace

EventRequest ScriptVm::runBody(const uint8_t *body, uint8_t length,
                               EventFacts facts) const {
    if (body == nullptr || length == 0) {
        return makeRequest(EventRequestKind::None);
    }
    uint8_t offset = 0;
    bool hasGuard = false;
    bool guardPasses = false;
    bool healPending = false;
    bool plantPending = false;
    uint8_t plantPlot = 0;
    bool harvestPending = false;
    uint8_t harvestPlot = 0;
    uint8_t harvestOk = 0;
    while (offset < length) {
        const uint8_t raw = body[offset++];
        if (isGuardCode(raw)) {
            if (hasGuard) {
                // Guard before a guard: rejected by the .5 profile guard on
                // shipped carts; fail loudly rather than guess here.
                return makeRequest(EventRequestKind::UnhandledEffect, raw);
            }
            const EventOpcode guard = static_cast<EventOpcode>(raw);
            const uint8_t width = guardPayloadWidth(guard);
            if (offset + width > length) return makeRequest(EventRequestKind::None);
            const uint8_t first = body[offset];
            const uint8_t second = width > 2 ? body[offset + 1] : 0;
            switch (guard) {
            case EventOpcode::IfFlag:
                guardPasses = flagIsSet(first);
                break;
            case EventOpcode::IfNotFlag:
                guardPasses = !flagIsSet(first);
                break;
            case EventOpcode::IfOk:
                guardPasses = facts.ok != 0;
                break;
            case EventOpcode::IfNotOk:
                guardPasses = facts.ok == 0;
                break;
            case EventOpcode::IfTrainer:
                guardPasses = facts.trainer == first;
                break;
            case EventOpcode::IfStage:
                guardPasses = facts.stagePlot == first && facts.stage == second;
                break;
            default:
                guardPasses = false;
                break;
            }
            offset += width;
            hasGuard = true;
            continue;
        }
        if (raw > static_cast<uint8_t>(EventOpcode::IfStage)) {
            return makeRequest(EventRequestKind::UnhandledEffect, raw);
        }
        const EventOpcode opcode = static_cast<EventOpcode>(raw);
        uint8_t width = payloadWidth(opcode);
        if (opcode == EventOpcode::Say) {
            // Paged say (packet P07): [Say, page_count, page_count x BE-u16
            // text index]. The count byte fixes the whole instruction
            // width here, before any guard skip or enqueue, so a false
            // guard skips every page atomically and a span that overruns
            // the body stops instead of being read as opcodes.
            if (offset >= length) {
                return makeRequest(EventRequestKind::None);
            }
            const uint16_t sayWidth =
                static_cast<uint16_t>(1 + 2 * body[offset]);
            if (offset + sayWidth > length) {
                return makeRequest(EventRequestKind::None);
            }
            width = static_cast<uint8_t>(sayWidth);
        } else if (offset + width > length) {
            return makeRequest(EventRequestKind::None);
        }
        const uint8_t operands = offset;
        const uint8_t a = width > 0 ? body[offset] : 0;
        const uint8_t b = width > 1 ? body[offset + 1] : 0;
        const uint8_t c = width > 2 ? body[offset + 2] : 0;
        offset += width;
        if (hasGuard && !guardPasses) {
            // A false guard skips exactly this one complete instruction:
            // no dialogue, flag mutation or effect of any kind.
            hasGuard = false;
            continue;
        }
        hasGuard = false;
        if ((plantPending || harvestPending) &&
            (opcode == EventOpcode::Warp || opcode == EventOpcode::Picker ||
             opcode == EventOpcode::Train)) {
            // A terminal after a pending plot effect: the one returned
            // request cannot carry both, and dropping the plot effect
            // silently would corrupt the authored outcome. Stop loudly
            // instead (no shipped body reaches here).
            return makeRequest(EventRequestKind::UnhandledEffect,
                               static_cast<uint8_t>(harvestPending
                                                        ? EventOpcode::Harvest
                                                        : EventOpcode::Plant),
                               harvestPending ? harvestPlot : plantPlot);
        }
        switch (opcode) {
        case EventOpcode::End:
        case EventOpcode::Stop:
            // Pending non-terminal effects yield their single request for
            // the caller (World) to apply; following say/flag effects
            // already ran during dispatch, in authored order. A pending
            // heal alongside a plot effect applies in-dispatch here.
            if (plantPending || harvestPending) {
                if (healPending) player.healParty();
                if (harvestPending)
                    return makeRequest(EventRequestKind::Harvest, harvestPlot,
                                       harvestOk);
                return makeRequest(EventRequestKind::Plant, plantPlot);
            }
            return healPending ? makeRequest(EventRequestKind::Heal)
                               : makeRequest(EventRequestKind::None);
        case EventOpcode::Say: {
            // Validate the full span and the queue room before enqueueing
            // any page (packet P07): a zero or over-maximum page count, a
            // bad index on any page, or insufficient room queues nothing
            // from this span and the body continues at the next whole
            // instruction boundary -- operand bytes are never executed.
            const uint8_t pages = a;
            const uint8_t *span = body + operands + 1;
            if (pages >= 1 && pages <= 6 &&
                dialogMenu.dialogCount + pages <= 6) {
                const uint16_t count = scriptTextCount();
                bool valid = true;
                for (uint8_t page = 0; page < pages; ++page) {
                    const uint16_t textIndex =
                        (static_cast<uint16_t>(span[2 * page]) << 8) |
                        span[2 * page + 1];
                    if (textIndex >= count) {
                        valid = false;
                        break;
                    }
                }
                if (valid) {
                    for (uint8_t page = 0; page < pages; ++page) {
                        const uint16_t textIndex =
                            (static_cast<uint16_t>(span[2 * page]) << 8) |
                            span[2 * page + 1];
                        dialogMenu.pushScriptPage(textIndex,
                                                  page + 1 < pages);
                    }
                }
            }
            break;
        }
        case EventOpcode::SetFlag:
            if (validFlagIndex(a)) gameState.setFlag(a);
            break;
        case EventOpcode::ClearFlag:
            if (validFlagIndex(a)) gameState.clearFlag(a);
            break;
        case EventOpcode::Warp:
            if (healPending) player.healParty();
            return makeRequest(EventRequestKind::Warp, a, b);
        case EventOpcode::Picker:
            if (healPending) player.healParty();
            return makeRequest(EventRequestKind::Picker);
        case EventOpcode::Train:
            if (healPending) player.healParty();
            return makeRequest(EventRequestKind::Train, a);
        case EventOpcode::Heal:
            // Occupied-party heal (packet .9): record and continue so a
            // following say still queues and a following terminal still
            // returns; the caller applies healParty() for the Heal
            // request yielded at End/Stop above.
            healPending = true;
            break;
        case EventOpcode::Plant:
            // Start an empty plot at stage 1 (design §4.3); other stages
            // are unchanged. The stage mutation itself is World's, on
            // the Plant request yielded at End/Stop; this dispatch's
            // local stage fact moves now so a following stage guard
            // reads the planted state in the same body.
            if (facts.stagePlot == a && facts.stage == 0) {
                plantPending = true;
                plantPlot = a;
                facts.stage = 1;
            }
            break;
        case EventOpcode::Harvest:
            // Try the authored harvest reward for a mature plot (design
            // §4.3): ok is true only when the bag can actually take the
            // item (the same saturation inventoryAdd applies). World
            // adds the item and resets the plot on a Harvest request
            // with ok set; a refused harvest leaves maturity in place.
            // Only harvest writes ok.
            harvestOk =
                (facts.stagePlot == a && facts.stage == 3 &&
                 item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                      FIRST_BETA_HARVEST_ITEM) < item::COUNT_MAX)
                    ? 1
                    : 0;
            facts.ok = harvestOk;
            harvestPending = true;
            harvestPlot = a;
            if (harvestOk) facts.stage = 1;
            break;
        case EventOpcode::Heals:
            // Packet .12: grant the authored heal drops with their
            // per-entry saturation. Does not write ok.
            BattleFlow::awardWildHeals();
            break;
        case EventOpcode::Xp:
            // Packet .12: normal level-based gain to living eligible
            // slots from the copied foeLevel fact; a refused store write
            // for a member leaves that member exactly as accepted. Does
            // not write ok.
            BattleFlow::awardWildXp(facts.foeLevel);
            break;
        case EventOpcode::ClearLure:
            // Packet .13: clear the active lure zone in authored order
            // during dispatch (design §4.3: clears zone state, never
            // removes a second item). Executing here -- like Heal before
            // a terminal -- keeps a following say queued and a following
            // Warp (the defeat body) still returned to the caller, so
            // the single returned request never has to carry both.
            LureZone::clear();
            break;
        default:
            return makeRequest(EventRequestKind::UnhandledEffect, raw, a, b);
        }
    }
    return makeRequest(EventRequestKind::None);
}

EventRequest ScriptVm::runLocal(const uint8_t *slot, uint16_t current,
                                uint16_t faced, EventFacts facts) const {
    if (slot == nullptr) return makeRequest(EventRequestKind::None);
    // Pass 0: stand records against the tile the player stands on.
    // Pass 1: face records against the faced tile. Stand therefore wins
    // over face (design §4.2); within a pass the first exact record wins.
    for (uint8_t pass = 0; pass < 2; ++pass) {
        const uint8_t wantedTag =
            pass == 0 ? static_cast<uint8_t>(EventRecordTag::Stand)
                      : static_cast<uint8_t>(EventRecordTag::Face);
        const uint16_t wantedTile = pass == 0 ? current : faced;
        uint16_t offset = 0;
        while (offset + 4 <= 128) {
            const uint8_t tag = slot[offset];
            if (tag == 0) break; // record-list terminator / empty slot
            const uint8_t bodyLength = slot[offset + 3];
            if (bodyLength == 0 || offset + 4 + bodyLength > 128) break;
            const uint16_t tile = To1D(slot[offset + 1], slot[offset + 2]);
            if (tag == wantedTag && tile == wantedTile) {
                return runBody(slot + offset + 4, bodyLength, facts);
            }
            offset += static_cast<uint16_t>(4 + bodyLength);
        }
    }
    return makeRequest(EventRequestKind::None);
}

EventRequest ScriptVm::runGlobal(const uint8_t *slot, EventFacts facts) const {
    if (slot == nullptr) return makeRequest(EventRequestKind::None);
    return runBody(slot, 128, facts);
}
