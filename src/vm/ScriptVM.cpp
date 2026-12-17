#include "ScriptVM.hpp"
#include "../engine/battle/BattleFlow.hpp"
#include "../engine/world/LureZone.hpp"
#include "../engine/world/LureStation.hpp"
#include "../engine/world/Chunk.hpp"
#include "../lib/FxRead.hpp"
#include "../lib/FxReadCounter.hpp"
#include "../globals.hpp"
#include "../flags/flag_bit_array.hpp"
#include "../item/Inventory.hpp"
#include "../plants/PlantGamestate.hpp"
#include "../plants/PlotReward.hpp"
#include <stdint.h>

extern PlantGameState plants;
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

// Operand width excluding the opcode byte (design §5.2). The host profile
// guard independently enforces the same widths plus guard skip equality on
// every shipped cart. Only a true guard or an unguarded instruction reaches
// this table; a false guard advances by its encoded skip instead. Say is the
// one variable-width ordinary instruction (packet P07): payload byte 0 is
// the page count and the width is 1 + 2*pages, derived at its decode site.
// Move (P13) is answered before the switch on purpose: adding it to the
// switch range made the compiler place a 22-byte lookup table in RAM.
uint8_t payloadWidth(EventOpcode opcode) {
    switch (opcode) {
    case EventOpcode::End:
    case EventOpcode::Stop:
    case EventOpcode::Heal:
    case EventOpcode::Picker:
    case EventOpcode::PickerStarter:
    case EventOpcode::PickerRegular:
    case EventOpcode::ClearLure:
    case EventOpcode::Heals:
    case EventOpcode::Xp:
    case EventOpcode::Say:
        return 0;
    case EventOpcode::Warp:
        return 2;
    case EventOpcode::Move:
        return 2; // dir, steps (P13)
    case EventOpcode::SetFlag:
    case EventOpcode::ClearFlag:
        return 2; // saved byte, bit mask
    case EventOpcode::GiveLure:
    case EventOpcode::Train:
    case EventOpcode::Plant:
    case EventOpcode::Harvest:
    case EventOpcode::Field:
    case EventOpcode::Shop:
    case EventOpcode::Arena:
    case EventOpcode::Station:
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
    case EventOpcode::IfFlag:
    case EventOpcode::IfNotFlag:
        return 3; // saved byte, bit mask, skip
    default:
        return 2; // operand, skip (trainer)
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
    bool healPending = false;
    bool plantPending = false;
    uint8_t plantPlot = 0;
    bool harvestPending = false;
    uint8_t harvestPlot = 0;
    uint8_t harvestOk = 0;
    uint8_t harvestReward = 0;
    const bool dynamicStage = facts.stagePlot == PLOT_STAGE_DYNAMIC;
    while (offset < length) {
        const uint8_t raw = body[offset++];
        // Sparse LS6 station guard/request assignments: IfStation=28 is a
        // 4-byte guard [28, site, phase, skip] handled before the contiguous
        // IfFlag..IfStage range; Station=27 is a 2-byte terminal request.
        if (raw == static_cast<uint8_t>(EventOpcode::IfStation)) {
            const bool passes =
                LureStation::phase(body[offset]) == body[offset + 1];
            const uint8_t skip = body[offset + 2];
            FxReadCounter::transitionCurrent();
            offset = static_cast<uint8_t>(offset + 3);
            if (!passes) offset = static_cast<uint8_t>(offset + skip);
            continue;
        }
        if (isGuardCode(raw)) {
            // A guard is [opcode, operands..., skip]. The compiler emits skip
            // as the exact encoded length of the single guarded instruction
            // (opcode + operands), and the host profile re-decodes every
            // shipped cart against that equality. A false guard therefore
            // advances by the encoded skip directly: the guarded instruction
            // is never decoded as an opcode, its width or operands are never
            // recomputed, and no part of it can run. A true guard advances
            // past the guard operands and the loop decodes the guarded
            // instruction exactly once below.
            const EventOpcode guard = static_cast<EventOpcode>(raw);
            const uint8_t width = guardPayloadWidth(guard);
            const uint8_t skip = body[offset + width - 1];
            bool passes = false;
            switch (guard) {
            case EventOpcode::IfFlag:
            case EventOpcode::IfNotFlag: {
                const bool set = gameState.getFlag(body[offset], body[offset + 1]);
                passes = guard == EventOpcode::IfFlag ? set : !set;
                break;
            }
            case EventOpcode::IfOk:
            case EventOpcode::IfNotOk:
                passes = (facts.ok != 0) == (guard == EventOpcode::IfOk);
                break;
            case EventOpcode::IfTrainer:
                passes = facts.trainer == body[offset];
                break;
            case EventOpcode::IfStage:
                if (facts.stagePlot == PLOT_STAGE_DYNAMIC) {
                    facts.stagePlot = body[offset];
                    facts.stage =
                        plants.plantStages.getStage(body[offset]);
                }
                passes = facts.stagePlot == body[offset] &&
                         facts.stage == body[offset + 1];
                break;
            default:
                break;
            }
            if (!passes) {
                offset = static_cast<uint8_t>(offset + width + skip);
                continue;
            }
            offset = static_cast<uint8_t>(offset + width);
            continue;
        }
        const EventOpcode opcode = static_cast<EventOpcode>(raw);
        uint8_t width = payloadWidth(opcode);
        if (opcode == EventOpcode::Say) {
            // Paged say (packet P07): [Say, page_count, page_count x BE-u16
            // text index]. The count byte fixes the whole instruction width,
            // so a true guard advances over every page at once.
            width = static_cast<uint8_t>(1 + 2 * body[offset]);
        }
        const uint8_t operands = offset;
        const uint8_t a = width > 0 ? body[offset] : 0;
        const uint8_t b = width > 1 ? body[offset + 1] : 0;
        const uint8_t c = width > 2 ? body[offset + 2] : 0;
        offset += width;
        const bool terminal =
            opcode == EventOpcode::Warp || opcode == EventOpcode::Picker ||
            opcode == EventOpcode::PickerStarter ||
            opcode == EventOpcode::PickerRegular ||
            opcode == EventOpcode::Train || opcode == EventOpcode::Move ||
            opcode == EventOpcode::Field || opcode == EventOpcode::Shop ||
            opcode == EventOpcode::Arena || opcode == EventOpcode::Station;
        if ((plantPending || harvestPending) && terminal) {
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
        if (terminal && healPending) player.healParty();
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
                                       harvestOk, harvestReward);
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
        case EventOpcode::ClearFlag: {
            uint8_t &flagByte = gameState.flags[a];
            if (opcode == EventOpcode::SetFlag)
                flagByte |= b;
            else
                flagByte &= static_cast<uint8_t>(~b);
            break;
        }
        case EventOpcode::Warp:
            return makeRequest(EventRequestKind::Warp, a, b);
        case EventOpcode::Picker:
            return makeRequest(EventRequestKind::Picker);
        case EventOpcode::PickerStarter:
            return makeRequest(EventRequestKind::PickerStarter);
        case EventOpcode::PickerRegular:
            return makeRequest(EventRequestKind::PickerRegular);
        case EventOpcode::Field:
        case EventOpcode::Shop:
        case EventOpcode::Arena:
            // EventRequestKind Field/Shop/Arena are opcode - 11.
            return makeRequest(static_cast<EventRequestKind>(
                                   static_cast<uint8_t>(opcode) - 11u),
                               a);
        case EventOpcode::Station:
            return makeRequest(EventRequestKind::Station, a);
        case EventOpcode::GiveLure: {
            // Packet P11: add one unit of the authored kind-0 lure id. The
            // copied ok fact is true only when the stack actually had room
            // (inventoryAdd saturates at COUNT_MAX and returns 0 when full),
            // so the authored `if !ok` refusal page can never set the gift
            // flag on a failed grant. Face-only, no turn or battle effect.
            const uint8_t added =
                item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                                   a, 1);
            facts.ok = added;
            break;
        }
        case EventOpcode::Move:
            // P13: one cardinal direction and 1..8 steps copied out by value
            // into the single returned request (dir 0..3 = n,e,s,w). The
            // walk itself belongs to World; no slot pointer survives the
            // dispatch. The compiler and the packed-profile guard bound both
            // operands before packing, so the interpreter copies them as-is.
            return makeRequest(EventRequestKind::Move, a, b);
        case EventOpcode::Train:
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
        case EventOpcode::Harvest: {
            // Try the authored harvest reward for a mature plot (design
            // §4.3): ok is true only when the bag can actually take the
            // item (the same saturation inventoryAdd applies). World
            // adds the item and resets the plot on a Harvest request
            // with ok set; a refused harvest leaves maturity in place.
            // Only harvest writes ok.
            const uint8_t reward = PlotReward::item(a);
            harvestReward = dynamicStage ? static_cast<uint8_t>(reward + 1) : 0;
            harvestOk =
                (facts.stagePlot == a && facts.stage == 3 &&
                 item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                      reward) < item::COUNT_MAX)
                    ? 1
                    : 0;
            facts.ok = harvestOk;
            harvestPending = true;
            harvestPlot = a;
            if (harvestOk) facts.stage = 1;
            break;
        }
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

namespace {

// Packet P08 battle text reader. One decode pass serves both the RAM-body
// fixture form and the FX-offset slot form through a byte source, so the
// shipped cart path never copies a 128-byte slot into mode memory (the
// world script slot is overlaid by the battle session) and never retains a
// slot pointer: pages enqueue by value at the transition dispatch only.
// Templated byte sources: shipping instantiates only the FX source (direct
// bounded reads at the slot offset), test builds additionally instantiate
// the RAM source for custom-body fixtures.
struct BattleFxSource {
    uint24_t base;
    uint8_t operator()(uint8_t offset) const {
        uint8_t byte = 0;
        FxRead::bytes(base + offset, &byte, 1);
        return byte;
    }
    void readBytes(uint8_t offset, uint8_t *dst, uint8_t length) const {
        FxRead::bytes(base + offset, dst, length);
    }
};

struct BattleRamSource {
    const uint8_t *body;
    uint8_t operator()(uint8_t offset) const { return body[offset]; }
    void readBytes(uint8_t offset, uint8_t *dst, uint8_t length) const {
        for (uint8_t i = 0; i < length; ++i) dst[i] = body[offset + i];
    }
};

// One decode pass over a battle body. The validation pass (execute=false)
// simulates flag writes in a local shadow so guard outcomes — and therefore
// the exact page count and queue room — match the execution pass, but writes
// nothing: any illegal opcode/guard, guard-before-guard/End, truncated or
// over-maximum say span, out-of-range text index, insufficient room or a
// missing terminator rejects the whole body. The execution pass repeats the
// identical decode and only then enqueues pages and mutates flags.
template <typename Source>
bool decodeBattleBody(const Source &source, uint8_t length, bool execute,
                      uint16_t textCount, uint8_t &pagesDone) {
    pagesDone = 0;
    const uint8_t roomBase = dialogMenu.dialogCount;
    uint8_t shadow[sizeof(FLAG_BIT_ARRAY)];
    for (uint8_t i = 0; i < sizeof(shadow); ++i)
        shadow[i] = FLAG_BIT_ARRAY[i];
    // Validation writes the shadow; execution writes the live flag array
    // GameState points at — one bit-access path for both passes.
    uint8_t *const flagBits = execute ? FLAG_BIT_ARRAY : shadow;
    const auto flagIsSetLocal = [&](uint8_t byteIndex, uint8_t mask) {
        return byteIndex < sizeof(FLAG_BIT_ARRAY) &&
               (flagBits[byteIndex] & mask) != 0;
    };
    const auto writeFlagLocal = [&](uint8_t byteIndex, uint8_t mask, bool set) {
        if (byteIndex >= sizeof(FLAG_BIT_ARRAY)) return;
        if (set)
            flagBits[byteIndex] = static_cast<uint8_t>(flagBits[byteIndex] | mask);
        else
            flagBits[byteIndex] =
                static_cast<uint8_t>(flagBits[byteIndex] & ~mask);
    };
    bool hasGuard = false;
    bool guardPasses = false;
    uint8_t offset = 0;
    while (offset < length) {
        const uint8_t raw = source(offset++);
        if (raw == static_cast<uint8_t>(EventOpcode::IfFlag) ||
            raw == static_cast<uint8_t>(EventOpcode::IfNotFlag)) {
            if (hasGuard) return false; // guard before a guard
            if (offset + 3 > length) return false;
            const bool set = flagIsSetLocal(source(offset), source(offset + 1));
            guardPasses =
                raw == static_cast<uint8_t>(EventOpcode::IfFlag) ? set : !set;
            offset += 3; // saved byte + bit mask + skip byte
            hasGuard = true;
            continue;
        }
        // IfOk/IfNotOk/IfTrainer/IfStage are not battle guards (the profile
        // checker rejects them in battle hooks: ok has no harvest fact and
        // trainer/stage facts do not exist in battle), and anything above
        // the guard range is not a compiled opcode at all.
        if (raw >= static_cast<uint8_t>(EventOpcode::IfOk) ||
            raw > static_cast<uint8_t>(EventOpcode::IfStage))
            return false;
        const EventOpcode opcode = static_cast<EventOpcode>(raw);
        switch (opcode) {
        case EventOpcode::End:
            return !hasGuard; // guard before End is rejected, as profiled
        case EventOpcode::Stop:
            if (hasGuard && !guardPasses) {
                hasGuard = false;
                break;
            }
            return true;
        case EventOpcode::Say: {
            if (offset >= length) return false;
            const uint8_t pages = source(offset);
            if (pages < 1 || pages > 6) return false;
            const uint16_t width = static_cast<uint16_t>(1 + 2 * pages);
            if (offset + width > length) return false;
            uint16_t pageIndex[6];
            uint8_t pageBytes[12];
            source.readBytes(offset + 1, pageBytes,
                             static_cast<uint8_t>(2 * pages));
            for (uint8_t page = 0; page < pages; ++page) {
                pageIndex[page] =
                    (static_cast<uint16_t>(pageBytes[2 * page]) << 8) |
                    pageBytes[2 * page + 1];
                if (pageIndex[page] >= textCount) return false;
            }
            if (!hasGuard || guardPasses) {
                if (roomBase + pagesDone + pages > 6) return false;
                if (execute) {
                    // Declare the stream reads so far (the world VM's
                    // text-count read does the same) so the first push's
                    // prepareHead exact transition sees only its own reads.
                    FxReadCounter::transitionCurrent();
                    for (uint8_t page = 0; page < pages; ++page)
                        dialogMenu.pushScriptPage(pageIndex[page],
                                                  page + 1 < pages);
                }
                pagesDone = static_cast<uint8_t>(pagesDone + pages);
            }
            offset = static_cast<uint8_t>(offset + width);
            hasGuard = false;
            break;
        }
        case EventOpcode::SetFlag:
        case EventOpcode::ClearFlag: {
            if (offset + 2 > length) return false;
            const uint8_t byteIndex = source(offset++);
            const uint8_t mask = source(offset++);
            if (!hasGuard || guardPasses)
                writeFlagLocal(byteIndex, mask,
                               opcode == EventOpcode::SetFlag);
            hasGuard = false;
            break;
        }
        default:
            // Warp/Heal/Picker/Train/ClearLure/Plant/Harvest/Heals/Xp:
            // movement, item-effect and mode-change ops in a battle body
            // reject the whole body, even behind a false guard.
            return false;
        }
    }
    return false; // reached the bound with no End/Stop terminator
}

} // namespace

#if defined(TEST) || defined(FX_READ_COUNTER)
uint8_t ScriptVm::runBattleBody(const uint8_t *body, uint8_t length) const {
    if (body == nullptr || length == 0) return 0;
    const uint16_t count = scriptTextCount();
    const BattleRamSource source{body};
    uint8_t done = 0;
    if (!decodeBattleBody(source, length, false, count, done)) return 0;
    done = 0;
    return decodeBattleBody(source, length, true, count, done) ? done : 0;
}
#endif

uint8_t ScriptVm::runBattleSlot(uint24_t scriptsBase,
                                uint8_t globalIndex) const {
    // Stream the 128-byte global slot by FX offset at this transition only.
    // The world script slot belongs to the union arm the battle session
    // destroyed, so no RAM copy of the slot ever exists in battle mode.
    const BattleFxSource source{
        Chunk::globalScriptSlotAddr(scriptsBase, globalIndex)};
    const uint16_t count = scriptTextCount();
    uint8_t done = 0;
    if (!decodeBattleBody(source, Chunk::SCRIPT_SLOT_BYTES, false, count, done)) {
        FxReadCounter::transitionCurrent();
        return 0;
    }
    done = 0;
    const bool ok =
        decodeBattleBody(source, Chunk::SCRIPT_SLOT_BYTES, true, count, done);
    FxReadCounter::transitionCurrent();
    return ok ? done : 0;
}
