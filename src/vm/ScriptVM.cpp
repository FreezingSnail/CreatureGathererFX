#include "ScriptVM.hpp"
#include "../engine/battle/BattleFlow.hpp"
#include "../engine/world/LureZone.hpp"
#include "../engine/world/LureStation.hpp"
#include "../engine/world/Chunk.hpp"
#include "../lib/FxRead.hpp"
#include "../lib/random.hpp"
#include "../lib/FxReadCounter.hpp"
#include "../globals.hpp"
#include "../item/Inventory.hpp"
#include "../save/SaveFile.hpp"
#include <stdint.h>


namespace {

// Trail (flag_beta_complete, bit 0) and six regional captains (4..9).
// The Orrery (bit 10) is a separate milestone.
bool allCaptainsCleared() {
    return (gameState.flags[0] & 0xF1) == 0xF1 &&
           (gameState.flags[1] & 0x03) == 0x03;
}

EventRequest makeRequest(EventRequestKind kind, uint8_t a = 0, uint8_t b = 0,
                         uint8_t c = 0) {
    EventRequest request;
    request.kind = static_cast<uint8_t>(kind);
    request.a = a;
    request.b = b;
    request.c = c;
    return request;
}

} // namespace

// Shared world/battle interpreter. The host profile re-decodes every slot
// before packing: opcodes and contexts are supported, guards skip one
// operation or a local Say followed by Stop or a flag write, bodies terminate at End
// with zero padding, Say and HintIfMissing use indices below 1536, and
// every path queues at most six pages. The interpreter therefore decodes a
// complete instruction stream and omits per-instruction validation. Battle
// bodies are restricted by the same profile to text/flag/stop ops (and
// IfFlag/IfNotFlag guards) within the 24-byte battle reader bound.
EventRequest ScriptVm::runBody(const uint8_t *body, uint8_t length,
                               EventFacts facts) const {
    EventRequest pending = makeRequest(EventRequestKind::None);
    const uint8_t *p = body;
    while (p < body + length) {
        const EventOpcode code = static_cast<EventOpcode>(*p++);
        bool passes;
        switch (code) {
        case EventOpcode::IfFlag:
        case EventOpcode::IfNotFlag:
            passes = gameState.getFlag(p[0], p[1]) ==
                     (code == EventOpcode::IfFlag);
            p += 2;
            break;
        case EventOpcode::IfOk:
        case EventOpcode::IfNotOk:
            passes = (facts.ok != 0) == (code == EventOpcode::IfOk);
            break;
        case EventOpcode::IfTrainer:
            passes = facts.trainer == *p++;
            break;
// CGFX_VM_CART_PROFILE (shipping FX/Mini only): the packed cart is
// re-decoded by tools/check-world-script-profile.cpp, which rejects
// Picker/PickerRegular/IfStation/ClearLure/Heals outright, so those cases
// are compiled out. A disabled opcode reaching this switch anyway falls
// to default and ends the body (fails closed, no request/effect). Host
// and device-test builds keep every handler for the full fixtures.
#if !defined(CGFX_VM_CART_PROFILE)
        case EventOpcode::IfStation:
            passes = LureStation::phase(p[0]) == p[1];
            FxReadCounter::transitionCurrent();
            p += 2;
            break;
#endif
        case EventOpcode::IfAllCaptains:
            passes = allCaptainsCleared();
            break;
        case EventOpcode::IfDefeated: {
            const uint8_t row = *p++;
            passes = row < 128 && progressBit(row);
            break;
        }
        case EventOpcode::IfAllCaptainsNotDefeated: {
            const uint8_t row = *p++;
            passes = allCaptainsCleared() && !(row < 128 && progressBit(row));
            break;
        }
        case EventOpcode::HintIfMissing:
            // Compact local form of consecutive identical one-page
            // "if !flag say" and "if !flag stop" guards.
            if (!gameState.getFlag(p[0], p[1])) {
                dialogMenu.pushScriptPage((uint16_t(p[2]) << 8) | p[3]);
                return pending;
            }
            p += 4;
            continue;
        case EventOpcode::Say: {
            uint8_t pages = *p++;
            while (pages--) {
                const uint16_t index = (static_cast<uint16_t>(p[0]) << 8) | p[1];
                dialogMenu.pushScriptPage(index);
                p += 2;
            }
            continue;
        }
        case EventOpcode::SetFlag:
            gameState.flags[p[0]] |= p[1];
            p += 2;
            continue;
        case EventOpcode::ClearFlag:
            gameState.flags[p[0]] &= static_cast<uint8_t>(~p[1]);
            p += 2;
            continue;
        case EventOpcode::Stop:
        case EventOpcode::End:
            return pending;
        case EventOpcode::Warp:
            return makeRequest(EventRequestKind::Warp, p[0], p[1]);
        case EventOpcode::WarpLastHealer: {
            const uint16_t location = saveState.lastHealer;
            return makeRequest(EventRequestKind::Warp,
                               static_cast<uint8_t>(location),
                               static_cast<uint8_t>(location >> 8));
        }
#if !defined(CGFX_VM_CART_PROFILE)
        case EventOpcode::Picker:
            return makeRequest(EventRequestKind::Picker);
#endif
        case EventOpcode::PickerStarter:
            return makeRequest(EventRequestKind::PickerStarter);
#if !defined(CGFX_VM_CART_PROFILE)
        case EventOpcode::PickerRegular:
            return makeRequest(EventRequestKind::PickerRegular);
#endif
        case EventOpcode::Train:
            return makeRequest(EventRequestKind::Train, *p);
        case EventOpcode::Field:
        case EventOpcode::Shop:
        case EventOpcode::Arena:
            // EventRequestKind Field/Shop/Arena follow opcode - 11.
            return makeRequest(
                static_cast<EventRequestKind>(
                    static_cast<uint8_t>(code) - 11u),
                *p);
        case EventOpcode::Station:
            return makeRequest(EventRequestKind::Station, *p);
        case EventOpcode::Move:
            return makeRequest(EventRequestKind::Move, p[0], p[1]);
        case EventOpcode::GrantCompanion:
            facts.ok = LureZone::grantCompanion(*p++);
            FxReadCounter::transitionCurrent();
            continue;
        case EventOpcode::GiveLure: {
            // "give_lure random" draws one basic lure from the four standard families.
            uint8_t id = *p++;
            if (id == 0xff) id = (rngNext8() & 3) * item::LURE_TIER_COUNT;
            facts.ok = item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                                          id, 1);
            continue;
        }
        case EventOpcode::Heal:
            player.healParty();
            continue;
        case EventOpcode::Rest:
            // Rest records the safe approach tile and restores the party.
            saveState.lastHealer = gameState.playerLocation;
            player.healParty();
            continue;
#if !defined(CGFX_VM_CART_PROFILE)
        case EventOpcode::Heals:
            BattleFlow::awardWildHeals();
            continue;
#endif
        case EventOpcode::Xp:
            BattleFlow::awardWildXp(facts.foeLevel);
            continue;
#if !defined(CGFX_VM_CART_PROFILE)
        case EventOpcode::ClearLure:
            LureZone::clear();
            continue;
#endif
        default:
            return pending;
        }
        const uint8_t skip = *p++;
        if (!passes) p += skip;
    }
    return pending;
}

EventRequest ScriptVm::runLocal(const uint8_t *slot, uint16_t current,
                                uint16_t faced, EventFacts facts) const {
    // The host profile canonicalizes local records: stand records (tag 1)
    // precede faces (tags 2/3). Tag 3 points back to a validated stand
    // header in this slot. Resolve it only after the face has matched.
    while (slot[0] != 0) {
        const uint8_t length = slot[3];
        if ((slot[0] == 1 ? current : faced) == To1D(slot[1], slot[2])) {
            if (slot[0] == 3) slot -= slot[4];
            return runBody(slot + 4, slot[3], facts);
        }
        slot += static_cast<uint8_t>(4 + length);
    }
    return makeRequest(EventRequestKind::None);
}

EventRequest ScriptVm::runGlobal(const uint8_t *slot, EventFacts facts) const {
    return runBody(slot, 128, facts);
}

#if defined(TEST) || defined(FX_READ_COUNTER)
uint8_t ScriptVm::runBattleBody(const uint8_t *body, uint8_t length) const {
    if (body == nullptr || length == 0) return 0;
    const uint8_t before = dialogMenu.dialogCount;
    runBody(body, length, EventFacts{});
    return static_cast<uint8_t>(dialogMenu.dialogCount - before);
}
#endif

uint8_t ScriptVm::runBattleSlot(uint24_t scriptsBase,
                                uint8_t globalIndex) const {
    // Battle bodies are flat global slots bounded by the host profile to 24
    // bytes including End. Read that small body once at this transition into
    // a temporary buffer (the world script slot is overlaid by the battle
    // session) and run it through the shared interpreter.
    uint8_t body[24];
    FxRead::bytes(Chunk::globalScriptSlotAddr(scriptsBase, globalIndex), body,
                  sizeof(body));
    FxReadCounter::transitionCurrent();
    const uint8_t before = dialogMenu.dialogCount;
    runBody(body, sizeof(body), EventFacts{});
    return static_cast<uint8_t>(dialogMenu.dialogCount - before);
}
