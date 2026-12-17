#include "ScriptVM.hpp"
#include "../engine/battle/BattleFlow.hpp"
#include "../engine/world/LureZone.hpp"
#include "../engine/world/LureStation.hpp"
#include "../engine/world/Chunk.hpp"
#include "../lib/FxRead.hpp"
#include "../lib/FxReadCounter.hpp"
#include "../globals.hpp"
#include "../item/Inventory.hpp"
#include "../plants/PlantGamestate.hpp"
#include "../plants/PlotReward.hpp"
#include <stdint.h>

extern PlantGameState plants;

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

} // namespace

// Shared world/battle interpreter. The host profile re-decodes every slot
// before packing: opcodes and contexts are supported, guards prefix exactly
// one ordinary instruction with an exact skip length, bodies terminate at End
// with zero padding, Say spans fit with indices below the 256-page bound, and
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
        case EventOpcode::IfStage:
            if (facts.stagePlot == PLOT_STAGE_DYNAMIC) {
                facts.stagePlot = p[0];
                facts.stage = plants.plantStages.getStage(p[0]);
            }
            passes = facts.stagePlot == p[0] && facts.stage == p[1];
            p += 2;
            break;
        case EventOpcode::IfStation:
            passes = LureStation::phase(p[0]) == p[1];
            FxReadCounter::transitionCurrent();
            p += 2;
            break;
        case EventOpcode::Say: {
            uint8_t pages = *p++;
            while (pages--) {
                dialogMenu.pushScriptPage(p[1], pages != 0);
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
        case EventOpcode::Picker:
            return makeRequest(EventRequestKind::Picker);
        case EventOpcode::PickerStarter:
            return makeRequest(EventRequestKind::PickerStarter);
        case EventOpcode::PickerRegular:
            return makeRequest(EventRequestKind::PickerRegular);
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
        case EventOpcode::GiveLure:
            facts.ok = item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                                          *p++, 1);
            continue;
        case EventOpcode::Heal:
            player.healParty();
            continue;
        case EventOpcode::Plant: {
            const uint8_t plot = *p++;
            if (facts.stagePlot == plot && facts.stage == 0) {
                pending = makeRequest(EventRequestKind::Plant, plot);
                facts.stage = 1;
            }
            continue;
        }
        case EventOpcode::Harvest: {
            const uint8_t plot = *p++;
            const uint8_t reward = PlotReward::item(plot);
            facts.ok =
                facts.stagePlot == plot && facts.stage == 3 &&
                item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     reward) < item::COUNT_MAX;
            pending = makeRequest(EventRequestKind::Harvest, plot, facts.ok,
                                  static_cast<uint8_t>(reward + 1));
            if (facts.ok) facts.stage = 1;
            continue;
        }
        case EventOpcode::Heals:
            BattleFlow::awardWildHeals();
            continue;
        case EventOpcode::Xp:
            BattleFlow::awardWildXp(facts.foeLevel);
            continue;
        case EventOpcode::ClearLure:
            LureZone::clear();
            continue;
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
    // precede face records (tag 2), each record fits the slot and the list is
    // zero-terminated. Stand therefore wins over face by first exact match.
    while (slot[0] != 0) {
        const uint8_t length = slot[3];
        if ((slot[0] == 1 ? current : faced) == To1D(slot[1], slot[2])) {
            return runBody(slot + 4, length, facts);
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
