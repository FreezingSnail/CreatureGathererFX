#include "action_test.hpp"
#include "../fxdatatest/flag_operand.hpp"
#include <cstring>

#include "../../src/vm/ScriptVM.hpp"
#include "../../src/vm/opcodes.hpp"
#include "../../src/engine/battle/BattleFlow.hpp"
#include "../../src/engine/world/LureZone.hpp"
#include "../../src/engine/world/LureStation.hpp"
#include "../../src/plants/PlotReward.hpp"
#include "../../src/GameState.hpp"
#include "../../src/flags/flag_bit_array.hpp"
#define TEST
#include "../../src/globals.hpp"

#include <cstdint>

// Golden cases for the compact event interpreter (packet mmgg.6). Bodies use
// the candidate §5.2 encoding, hand-sized: guard (16..22) + one ordinary
// instruction, skip byte equal to that instruction's encoded length.
// Legacy-syntax cases (TpIf/Msg/TMsg/SMsg/If-else/GiveItem/ReadFlag) are
// retired with the old encoding; their mechanics survive in migrated form:
// Msg -> Say (valid index queued, out-of-range rejected), TpIf -> Warp
// request returned by value, If -> single-instruction guards, coordinate
// filtering -> local record selection on current vs faced tile.

// Packet .13: recording stand-in counter for LureZone::clear (the
// testvm binary does not link LureZone.cpp). Global linkage so the
// warp fixture suite can read it; the real clear is proven by the
// host-full beta flow and the packed-cart device suites.
uint8_t stubClearLureCalls = 0;
// LS6: testvm stand-in for LureStation::phase (LureStation.cpp is linked by
// the host-full and device suites). Records the queried site.
uint8_t stubStationPhase = 0;
uint8_t stubStationSite = 0xFF;
uint8_t stubStationQueries = 0;

namespace {
uint16_t scriptTextCount = 32; // cart text.bin count; indices 0..31 (Bay cleared page appended before draw cues)

uint8_t op(EventOpcode value) { return static_cast<uint8_t>(value); }

void clearFlags() { std::memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY)); }

// Packet .12 testvm seam: the reward helpers live in BattleFlow.cpp, which
// the testvm binary does not link. These recording stubs stand in for them
// here so the VM leg (authored-order dispatch, ok ownership/stability,
// flag_told gating on the material result) is proven on the host; the real
// helpers are proven by the host full suite (beta/duel mirrors calling the
// real BattleFlow functions) and by the packed-cart device suites.
uint8_t stubMaterialCalls = 0;
uint8_t stubHealsCalls = 0;
uint8_t stubXpCalls = 0;
uint8_t stubLastSpecies = 0;
uint8_t stubLastLevel = 0;
bool stubMaterialOk = true;
char stubOrder[8] = {};
uint8_t stubOrderLen = 0;

void stubRecord(char c) {
    if (stubOrderLen < 7) stubOrder[stubOrderLen++] = c;
    stubOrder[stubOrderLen] = 0;
}

void stubResetRewards() {
    stubMaterialCalls = 0;
    stubHealsCalls = 0;
    stubXpCalls = 0;
    stubLastSpecies = 0;
    stubLastLevel = 0;
    stubClearLureCalls = 0;
    stubStationQueries = 0;
    stubStationSite = 0xFF;
    stubMaterialOk = true;
    stubOrderLen = 0;
    stubOrder[0] = 0;
}

void resetState(uint16_t location = 0) {
    gameState = GameState();
    clearFlags();
    dialogMenu.clear();
    gameState.playerLocation = location;
    stubResetRewards();
}

// Load a body (without its End) into a zeroed 128-byte slot and append End.
void loadBody(uint8_t (&slot)[128], const uint8_t *body, uint8_t length) {
    std::memset(slot, 0, sizeof(slot));
    std::memcpy(slot, body, length);
    slot[length] = op(EventOpcode::End);
}

uint16_t dialogText(uint8_t index) {
    return dialogMenu.pageIndex[index];
}

void assertRequest(Test &test, const EventRequest &request,
                   EventRequestKind kind, uint8_t a, uint8_t b, uint8_t c,
                   const char *message) {
    test.assert(request.kind, static_cast<uint8_t>(kind), message);
    test.assert(request.a, a, message);
    test.assert(request.b, b, message);
    test.assert(request.c, c, message);
}

void putRecord(uint8_t (&slot)[128], uint8_t &offset, uint8_t tag, uint8_t x,
               uint8_t y, const uint8_t *body, uint8_t length) {
    slot[offset++] = tag;
    slot[offset++] = x;
    slot[offset++] = y;
    slot[offset++] = static_cast<uint8_t>(length + 1); // includes End
    std::memcpy(slot + offset, body, length);
    offset += length;
    slot[offset++] = op(EventOpcode::End);
}
} // namespace

// Recording testvm stand-ins for the real fact-based reward helpers
// (packet .12; see the seam note at stubResetRewards above).
namespace BattleFlow {
bool awardWildMaterial(uint8_t species) {
    stubLastSpecies = species;
    ++stubMaterialCalls;
    stubRecord('M');
    return stubMaterialOk;
}
void awardWildHeals() {
    ++stubHealsCalls;
    stubRecord('H');
}
void awardWildXp(uint8_t level) {
    stubLastLevel = level;
    ++stubXpCalls;
    stubRecord('X');
}
} // namespace BattleFlow

namespace LureZone {
void clear() { ++stubClearLureCalls; }
} // namespace LureZone

namespace LureStation {
uint8_t phase(uint8_t site) {
    stubStationSite = site;
    ++stubStationQueries;
    return stubStationPhase;
}
} // namespace LureStation

uint16_t readScriptTextCountForTest() { return scriptTextCount; }

void guardPathsGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    // if flag0 say {2}; if !flag0 say {1};
    const uint8_t body[] = {op(EventOpcode::IfFlag),        0,        1, 4,
                            op(EventOpcode::Say),          1, 0, 2,
                            op(EventOpcode::IfNotFlag),    0,    1, 4,
                            op(EventOpcode::Say),          1, 0, 1};
    loadBody(slot, body, sizeof(body));

    resetState();
    EventRequest request = vm.runBody(slot, sizeof(body) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "guard paths: no terminal request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "flag clear: exactly the !flag say queues");
    test.assert(dialogText(0), static_cast<uint16_t>(1),
                "flag clear: text 1");

    resetState();
    setFlagById(gameState, 0);
    request = vm.runBody(slot, sizeof(body) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "guard paths (set): no terminal request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "flag set: exactly the flag say queues");
    test.assert(dialogText(0), static_cast<uint16_t>(2), "flag set: text 2");
    t.addTest(test);
}

void stopAndTextZeroGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    // say {0}; stop; say {1}; set flag1;
    const uint8_t body[] = {op(EventOpcode::Say),    1, 0, 0,
                            op(EventOpcode::Stop),
                            op(EventOpcode::Say),    1, 0, 1,
                            op(EventOpcode::SetFlag), 0, 2};
    loadBody(slot, body, sizeof(body));
    resetState(To1D(3, 3));
    const EventRequest request =
        vm.runBody(slot, sizeof(body) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "stop returns no request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "stop ends the body: no following dialogue");
    test.assert(dialogText(0), static_cast<uint16_t>(0),
                "text zero is a valid say index");
    test.assert(getFlagById(gameState, 1), false,
                "stop ends the body: no following flag mutation");
    test.assert(gameState.playerLocation, To1D(3, 3),
                "stop leaves caller location intact");
    t.addTest(test);
}

void flagImmediacyOrderAndFalseGuardTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    // say {2}; set flag1; if flag1 say {0}; clear flag1; if !flag1 say {1};
    const uint8_t body[] = {op(EventOpcode::Say),     1, 0, 2,
                            op(EventOpcode::SetFlag), 0, 2,
                            op(EventOpcode::IfFlag),  0,  2, 4,
                            op(EventOpcode::Say),     1, 0, 0,
                            op(EventOpcode::ClearFlag), 0, 2,
                            op(EventOpcode::IfNotFlag), 0, 2, 4,
                            op(EventOpcode::Say),     1, 0, 1};
    loadBody(slot, body, sizeof(body));
    resetState();
    vm.runBody(slot, sizeof(body) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(3),
                "immediate flag mutations queue all three says");
    test.assert(dialogText(0), static_cast<uint16_t>(2), "text order 1st");
    test.assert(dialogText(1), static_cast<uint16_t>(0), "text order 2nd");
    test.assert(dialogText(2), static_cast<uint16_t>(1), "text order 3rd");
    test.assert(getFlagById(gameState, 1), false,
                "clear applies immediately within the same body");

    // False guard skips a whole set; the same set under a true guard runs.
    const uint8_t guardedSet[] = {op(EventOpcode::IfFlag), 0, 1, 3,
                                  op(EventOpcode::SetFlag), 0, 2};
    loadBody(slot, guardedSet, sizeof(guardedSet));
    resetState();
    vm.runBody(slot, sizeof(guardedSet) + 1, EventFacts());
    test.assert(getFlagById(gameState, 1), false,
                "false guard: guarded set does not mutate");
    setFlagById(gameState, 0);
    vm.runBody(slot, sizeof(guardedSet) + 1, EventFacts());
    test.assert(getFlagById(gameState, 1), true,
                "true guard: guarded set mutates");

    // False guard skips a whole clear; !flag with the flag clear runs it.
    const uint8_t guardedClear[] = {op(EventOpcode::IfFlag), 0, 1, 3,
                                    op(EventOpcode::ClearFlag), 0, 2};
    loadBody(slot, guardedClear, sizeof(guardedClear));
    resetState();
    setFlagById(gameState, 1);
    vm.runBody(slot, sizeof(guardedClear) + 1, EventFacts());
    test.assert(getFlagById(gameState, 1), true,
                "false guard: guarded clear does not mutate");
    const uint8_t guardedClearNot[] = {op(EventOpcode::IfNotFlag), 0, 1, 3,
                                       op(EventOpcode::ClearFlag), 0, 2};
    loadBody(slot, guardedClearNot, sizeof(guardedClearNot));
    vm.runBody(slot, sizeof(guardedClearNot) + 1, EventFacts());
    test.assert(getFlagById(gameState, 1), false,
                "true !flag guard: guarded clear mutates");
    t.addTest(test);
}

void guardedWarpTerminalGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    // if flag0 warp 1 1; say {1};
    const uint8_t body[] = {op(EventOpcode::IfFlag), 0, 1, 3,
                            op(EventOpcode::Warp),   1, 1,
                            op(EventOpcode::Say),    1, 0, 1};
    loadBody(slot, body, sizeof(body));

    resetState(To1D(5, 5));
    EventRequest request = vm.runBody(slot, sizeof(body) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "false guard: warp produces no request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "false guard: following say still runs");
    test.assert(gameState.playerLocation, To1D(5, 5),
                "false guard: caller location intact");

    resetState(To1D(5, 5));
    setFlagById(gameState, 0);
    request = vm.runBody(slot, sizeof(body) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Warp, 1, 1, 0,
                  "true guard: warp returns the terminal request once");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "warp is terminal: following say does not run");
    test.assert(gameState.playerLocation, To1D(5, 5),
                "core returns warp by value; it does not apply it");
    t.addTest(test);
}

void terminalRequestGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];

    const uint8_t picker[] = {op(EventOpcode::Picker), op(EventOpcode::Say),
                              1, 0, 1};
    loadBody(slot, picker, sizeof(picker));
    resetState(To1D(4, 4));
    EventRequest request = vm.runBody(slot, sizeof(picker) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Picker, 0, 0, 0,
                  "picker returns typed terminal request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "picker is terminal: following say does not run");
    test.assert(gameState.playerLocation, To1D(4, 4),
                "picker request does not move the caller");

    const uint8_t train[] = {op(EventOpcode::Train), 24};
    loadBody(slot, train, sizeof(train));
    resetState(To1D(4, 4));
    request = vm.runBody(slot, sizeof(train) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Train, 24, 0, 0,
                  "train returns typed request with its row");

    t.addTest(test);
}

void unhandledEffectFailsLoudlyTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    player = Player();

    // heal; say {1};  -- packet .9: heal is a pending immediate effect.
    // The body continues past it (the say queues) and dispatch yields one
    // Heal request at End for the caller (World) to apply; the VM itself
    // leaves party HP untouched on this path.
    const uint8_t heal[] = {op(EventOpcode::Heal), op(EventOpcode::Say), 1, 0, 1};
    loadBody(slot, heal, sizeof(heal));
    resetState();
    player.party[0].id = 0;
    player.party[0].hp = 10;
    player.creatureHPs[0] = 3;
    EventRequest request = vm.runBody(slot, sizeof(heal) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Heal, 0, 0, 0,
                  "heal yields one Heal request at End");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "heal continues the body: following say queues");
    test.assert(dialogText(0), static_cast<uint16_t>(1),
                "heal body say text 1");
    test.assert(player.creatureHPs[0], static_cast<uint8_t>(3),
                "VM leaves HP to the World Heal consumer");

    // heal; warp 0 0; -- a terminal after a pending heal applies the heal
    // inside dispatch (authored order) and still returns the warp.
    const uint8_t healWarp[] = {op(EventOpcode::Heal), op(EventOpcode::Warp), 0, 0};
    loadBody(slot, healWarp, sizeof(healWarp));
    resetState();
    player.party[0].id = 0;
    player.party[0].level = 1;
    player.party[0].hp = 10;
    player.creatureHPs[0] = 3;
    request = vm.runBody(slot, sizeof(healWarp) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Warp, 0, 0, 0,
                  "heal then warp returns the warp request");
    test.assert(player.creatureHPs[0], static_cast<uint8_t>(10),
                "pending heal applies before the terminal returns");

    // xp; -- packet .12: handled in-dispatch from the copied foe level
    // fact; the testvm stub records the call and grants nothing itself
    // (the real helper is proven on host-full and device suites).
    const uint8_t xp[] = {op(EventOpcode::Xp)};
    loadBody(slot, xp, sizeof(xp));
    resetState();
    {
        EventFacts facts;
        facts.foeLevel = 9;
        request = vm.runBody(slot, sizeof(xp) + 1, facts);
    }
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "xp is handled (packet .12)");
    test.assert(stubXpCalls, static_cast<uint8_t>(1),
                "xp calls the reward helper once");
    test.assert(stubLastLevel, static_cast<uint8_t>(9),
                "xp consumes the copied foe level fact");
    test.assert(item::inventoryNonZeroCount(player.inventory), 0,
                "the testvm stub itself grants nothing");

    // if flag0 heal; say {1}; -- a false guard skips the effect entirely,
    // so no unhandled report and the say runs.
    const uint8_t guardedHeal[] = {op(EventOpcode::IfFlag), 0, 1, 1,
                                   op(EventOpcode::Heal),
                                   op(EventOpcode::Say), 1, 0, 1};
    loadBody(slot, guardedHeal, sizeof(guardedHeal));
    resetState();
    request = vm.runBody(slot, sizeof(guardedHeal) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "false-guarded heal is not referenced on this path");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "false-guarded heal: following say runs");
    player = Player();
    t.addTest(test);
}

void localRecordSelectionGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128] = {};
    const uint8_t standBody[] = {op(EventOpcode::Warp), 9, 9};
    const uint8_t faceBody[] = {op(EventOpcode::Say), 1, 0, 1};
    uint8_t offset = 0;
    putRecord(slot, offset, 1, 3, 4, standBody, sizeof(standBody));
    putRecord(slot, offset, 2, 3, 5, faceBody, sizeof(faceBody));
    (void)offset;

    resetState();
    EventRequest request =
        vm.runLocal(slot, To1D(0, 0), To1D(3, 5), EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "face match: no request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "face match on faced tile queues");
    test.assert(dialogText(0), static_cast<uint16_t>(1), "face text");

    resetState();
    request = vm.runLocal(slot, To1D(3, 4), To1D(0, 0), EventFacts());
    assertRequest(test, request, EventRequestKind::Warp, 9, 9, 0,
                  "stand match on current tile returns warp");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "stand match: no face dialogue");

    resetState();
    request = vm.runLocal(slot, To1D(3, 4), To1D(3, 5), EventFacts());
    assertRequest(test, request, EventRequestKind::Warp, 9, 9, 0,
                  "stand priority: matching stand beats matching face");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "stand priority: face dialogue does not run");

    resetState();
    request = vm.runLocal(slot, To1D(3, 5), To1D(3, 4), EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "current vs faced distinct: swapped tiles match nothing");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "current vs faced distinct: no dialogue");

    resetState();
    request = vm.runLocal(slot, To1D(0, 0), To1D(0, 1), EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "no-match: no request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "no-match: no dialogue");

    // First exact record wins within a tag.
    uint8_t dup[128] = {};
    const uint8_t first[] = {op(EventOpcode::Say), 1, 0, 1};
    const uint8_t second[] = {op(EventOpcode::Say), 1, 0, 2};
    uint8_t dupOffset = 0;
    putRecord(dup, dupOffset, 2, 3, 5, first, sizeof(first));
    putRecord(dup, dupOffset, 2, 3, 5, second, sizeof(second));
    resetState();
    vm.runLocal(dup, To1D(0, 0), To1D(3, 5), EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "first exact record wins: one dialogue");
    test.assert(dialogText(0), static_cast<uint16_t>(1),
                "first exact record wins: first body runs");

    // Stand priority also holds when a (non-canonical) face record precedes
    // the stand record: §4.2 priority is semantic, not just slot order.
    uint8_t reordered[128] = {};
    uint8_t reorderedOffset = 0;
    putRecord(reordered, reorderedOffset, 2, 3, 5, faceBody, sizeof(faceBody));
    putRecord(reordered, reorderedOffset, 1, 3, 4, standBody,
              sizeof(standBody));
    resetState();
    request = vm.runLocal(reordered, To1D(3, 4), To1D(3, 5), EventFacts());
    assertRequest(test, request, EventRequestKind::Warp, 9, 9, 0,
                  "stand priority holds regardless of record order");
    t.addTest(test);
}

void boundsGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];

    resetState();
    EventRequest request = vm.runBody(slot, 0, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "empty body: no request");

    // Truncated operand spans are a packed-cart input error, not a live
    // state: the compiler and the independent packed-profile guard reject
    // them before packing (world-script-profile_test "truncated operands"),
    // so the interpreter decodes only complete generated instructions.
    const uint8_t unknown[] = {99};
    loadBody(slot, unknown, sizeof(unknown));
    resetState();
    request = vm.runBody(slot, sizeof(unknown) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::UnhandledEffect, 99, 0, 0,
                  "opcode above the generated range fails loudly");

    // Out-of-range text index is rejected but the body continues at the
    // next whole instruction (packet P07 atomic-span skip).
    const uint8_t badText[] = {op(EventOpcode::Say), 1, 0,
                               static_cast<uint8_t>(scriptTextCount),
                               op(EventOpcode::Say), 1, 0, 1};
    loadBody(slot, badText, sizeof(badText));
    resetState();
    vm.runBody(slot, sizeof(badText) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "out-of-range text index rejected");
    test.assert(dialogText(0), static_cast<uint16_t>(1),
                "body continues after a rejected text index");

    // High coordinate operands are single bytes, not End sentinels.
    const uint8_t highWarp[] = {op(EventOpcode::Warp), 255, 255};
    loadBody(slot, highWarp, sizeof(highWarp));
    resetState(To1D(255, 255));
    request = vm.runBody(slot, sizeof(highWarp) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Warp, 255, 255, 0,
                  "255 coordinates survive as operands");
    t.addTest(test);
}

void callerStateIsolationTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128] = {};
    const uint8_t warpBody[] = {op(EventOpcode::Warp), 7, 9};
    uint8_t offset = 0;
    putRecord(slot, offset, 1, 1, 2, warpBody, sizeof(warpBody));
    uint8_t before[128];
    std::memcpy(before, slot, sizeof(slot));
    std::memset(sBuffer, 0xA5, sizeof(sBuffer));

    resetState(To1D(1, 2));
    const EventRequest request =
        vm.runLocal(slot, To1D(1, 2), To1D(1, 3), EventFacts());
    assertRequest(test, request, EventRequestKind::Warp, 7, 9, 0,
                  "warp request returned by value");
    test.assert(std::memcmp(before, slot, sizeof(slot)), 0,
                "core does not mutate the borrowed slot");
    test.assert(gameState.playerLocation, To1D(1, 2),
                "core leaves caller location for the consumer to apply");
    test.assert(sBuffer[0], static_cast<uint8_t>(0xA5),
                "framebuffer scratch bytes untouched");
    test.assert(sBuffer[511], static_cast<uint8_t>(0xA5),
                "framebuffer scratch area untouched");
    t.addTest(test);
}

// Packet .10 plot body (design §5.3) at the VM level: stage guards read
// the caller-supplied plot stage fact, plant/harvest record pending
// requests for World and write the transient ok the following says read.
// The VM never mutates stages or the bag itself.
void plantHarvestGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    // if stage 0 0 plant 0; if stage 0 1 say {5}; if stage 0 1 stop;
    // if stage 0 2 say {5}; if stage 0 2 stop; harvest 0;
    // if ok say {6}; if !ok say {7};
    const uint8_t plot[] = {
        op(EventOpcode::IfStage), 0, 0, 2, op(EventOpcode::Plant), 0,
        op(EventOpcode::IfStage), 0, 1, 4, op(EventOpcode::Say), 1, 0, 5,
        op(EventOpcode::IfStage), 0, 1, 1, op(EventOpcode::Stop),
        op(EventOpcode::IfStage), 0, 2, 4, op(EventOpcode::Say), 1, 0, 5,
        op(EventOpcode::IfStage), 0, 2, 1, op(EventOpcode::Stop),
        op(EventOpcode::Harvest), 0,
        op(EventOpcode::IfOk), 4, op(EventOpcode::Say), 1, 0, 6,
        op(EventOpcode::IfNotOk), 4, op(EventOpcode::Say), 1, 0, 7,
    };
    loadBody(slot, plot, sizeof(plot));
    auto factsForStage = [](uint8_t stage) {
        EventFacts facts;
        facts.stagePlot = FIRST_BETA_PLOT_INDEX;
        facts.stage = stage;
        return facts;
    };
    auto harvestCount = []() {
        return item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                    FIRST_BETA_HARVEST_ITEM);
    };

    // Empty plot: plant executes, the local stage fact moves to 1 so the
    // stage-1 guard queues Growing and stops before harvest; one Plant
    // request yields at Stop and the bag is untouched.
    resetState();
    player = Player();
    EventRequest request = vm.runBody(slot, sizeof(plot) + 1, factsForStage(0));
    assertRequest(test, request, EventRequestKind::Plant, 0, 0, 0,
                  "empty plot yields one Plant request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "just-planted plot queues Growing and stops");
    test.assert(dialogText(0), static_cast<uint16_t>(5), "growing text");
    test.assert(harvestCount(), static_cast<uint8_t>(0),
                "VM plant grants no item");

    // Stages 1 and 2: the matching guard queues Growing and stops; no
    // plant, no harvest, no request.
    for (uint8_t stage = 1; stage <= 2; ++stage) {
        resetState();
        player = Player();
        request = vm.runBody(slot, sizeof(plot) + 1, factsForStage(stage));
        assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                      "growing plot yields no request");
        test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                    "growing plot queues Growing");
        test.assert(dialogText(0), static_cast<uint16_t>(5), "growing text");
        test.assert(harvestCount(), static_cast<uint8_t>(0),
                    "growing plot grants no item");
    }

    // Mature with bag room: harvest probes ok, the ok say queues, and a
    // Harvest(0, ok) request yields; the VM itself adds nothing.
    resetState();
    player = Player();
    request = vm.runBody(slot, sizeof(plot) + 1, factsForStage(3));
    assertRequest(test, request, EventRequestKind::Harvest, 0, 1, 0,
                  "mature harvest with room yields Harvest ok");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "mature harvest queues the picked say");
    test.assert(dialogText(0), static_cast<uint16_t>(6), "lure picked text");
    test.assert(harvestCount(), static_cast<uint8_t>(0),
                "VM harvest probe adds nothing (World adds)");

    // Mature with a full bag: ok is false, the bag-full say queues, and
    // the Harvest(0, !ok) request tells World to retain maturity.
    resetState();
    player = Player();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       FIRST_BETA_HARVEST_ITEM, item::COUNT_MAX);
    request = vm.runBody(slot, sizeof(plot) + 1, factsForStage(3));
    assertRequest(test, request, EventRequestKind::Harvest, 0, 0, 0,
                  "full-bag harvest yields Harvest not-ok");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "full-bag harvest queues the bag-full say");
    test.assert(dialogText(0), static_cast<uint16_t>(7), "bag full text");
    test.assert(harvestCount(), static_cast<uint8_t>(item::COUNT_MAX),
                "full bag stays at max");

    // Default facts (no plot supplied): every stage guard is false, the
    // unguarded harvest still executes and reports not-ok.
    resetState();
    player = Player();
    request = vm.runBody(slot, sizeof(plot) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Harvest, 0, 0, 0,
                  "unsupplied plot fact harvests not-ok");
    test.assert(dialogText(0), static_cast<uint16_t>(7),
                "unsupplied fact queues the bag-full say");

    // A terminal after a pending plant stops loudly instead of dropping
    // the plant effect.
    const uint8_t plantPicker[] = {op(EventOpcode::Plant), 0,
                                   op(EventOpcode::Picker)};
    loadBody(slot, plantPicker, sizeof(plantPicker));
    resetState();
    player = Player();
    request = vm.runBody(slot, sizeof(plantPicker) + 1, factsForStage(0));
    assertRequest(test, request, EventRequestKind::UnhandledEffect,
                  op(EventOpcode::Plant), 0, 0,
                  "terminal after pending plant is unhandled");

    // A false-guarded plant is skipped entirely.
    const uint8_t guardedPlant[] = {op(EventOpcode::IfFlag), 0, 1, 2,
                                    op(EventOpcode::Plant), 0,
                                    op(EventOpcode::Say), 1, 0, 1};
    loadBody(slot, guardedPlant, sizeof(guardedPlant));
    resetState();
    player = Player();
    request = vm.runBody(slot, sizeof(guardedPlant) + 1, factsForStage(0));
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "false-guarded plant yields no request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "false-guarded plant: following say runs");

    player = Player();
    t.addTest(test);
}

// Packet .12/P06 wild_win body (design §5.3 shape, hand-sized flags/texts:
// told = flag1, gift = flag2, won text 8):
//   heals; xp; if flag_told stop; if flag_gift stop; say {8}; set flag_told;
// (P06 retired the material operation, so nothing here writes ok.)
// Proves authored-order execution from copied foe facts and the told /
// gift teaching guards. Real grant arithmetic is proven by the
// host-full and device suites calling the real helpers.
void wildWinRewardsGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    const uint8_t body[] = {
        op(EventOpcode::Heals), op(EventOpcode::Xp),
        op(EventOpcode::IfFlag),        0,        2, 1, op(EventOpcode::Stop),
        op(EventOpcode::IfFlag),        0,        4, 1, op(EventOpcode::Stop),
        op(EventOpcode::Say),           1, 0, 8,
        op(EventOpcode::SetFlag),       0,       2,
    };
    loadBody(slot, body, sizeof(body));
    auto facts = []() {
        EventFacts f;
        f.foeSpecies = 9;
        f.foeLevel = 5;
        return f;
    };

    // Fresh victory: heals and xp run once in authored order, the won
    // say queues, and flag_told sets.
    resetState();
    player = Player();
    EventRequest request = vm.runBody(slot, sizeof(body) + 1, facts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "wild_win yields no terminal request");
    test.assert(stubHealsCalls, static_cast<uint8_t>(1), "heals once");
    test.assert(stubXpCalls, static_cast<uint8_t>(1), "xp once");
    test.assert(stubOrderLen, static_cast<uint8_t>(2), "two reward ops");
    test.assert(stubOrder[0], 'H', "heals first (authored order)");
    test.assert(stubOrder[1], 'X', "xp second (authored order)");
    test.assert(stubLastLevel, static_cast<uint8_t>(5),
                "xp consumed the foe level fact");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "fresh victory queues the won say");
    test.assert(dialogText(0), static_cast<uint16_t>(8), "won text");
    test.assert(getFlagById(gameState, 1), true, "flag_told sets");

    // Repeat victory after flag_told: grants run again exactly once, but
    // the explanation does not replay (stop at the told guard).
    resetState();
    player = Player();
    setFlagById(gameState, 1);
    request = vm.runBody(slot, sizeof(body) + 1, facts());
    test.assert(stubHealsCalls, static_cast<uint8_t>(1), "repeat heals again");
    test.assert(stubXpCalls, static_cast<uint8_t>(1), "repeat xp again");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "repeat victory does not replay the explanation");
    test.assert(getFlagById(gameState, 1), true, "flag_told stays set");

    // Gifted already: grants still run, body stops before teaching, and
    // flag_told is not set by this path.
    resetState();
    player = Player();
    setFlagById(gameState, 2);
    vm.runBody(slot, sizeof(body) + 1, facts());
    test.assert(stubHealsCalls, static_cast<uint8_t>(1),
                "gifted victory still grants heals");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "gifted victory queues no teaching say");
    test.assert(getFlagById(gameState, 1), false,
                "gift stop leaves flag_told clear");

    // A false-guarded heals is skipped entirely: no helper call, and
    // the following xp still runs.
    const uint8_t guarded[] = {op(EventOpcode::IfFlag), 0, 1, 1,
                               op(EventOpcode::Heals), op(EventOpcode::Xp)};
    loadBody(slot, guarded, sizeof(guarded));
    resetState();
    player = Player();
    vm.runBody(slot, sizeof(guarded) + 1, facts());
    test.assert(stubHealsCalls, static_cast<uint8_t>(0),
                "false-guarded heals calls nothing");
    test.assert(stubXpCalls, static_cast<uint8_t>(1),
                "following xp still runs");

    resetState();
    player = Player();
    t.addTest(test);
}

// ClearLure executes in-dispatch in authored order -- a flag guard fires
// it exactly once and the body continues (following say queues, following
// terminal still returns); without the guard fact it is skipped entirely
// and never touches the zone. The stub records the call; LureZone::clear's
// real state change is proven host/device-side. (Packet P06 retired the
// guided guard; the flag guard carries the same VM semantics.)
void guidedClearLureGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];

    // if flag0 clear_lure; say {1};
    const uint8_t body[] = {op(EventOpcode::IfFlag), 0, 1, 1,
                            op(EventOpcode::ClearLure),
                            op(EventOpcode::Say), 1, 0, 1};
    loadBody(slot, body, sizeof(body));

    resetState();
    setFlagById(gameState, 0);
    {
        const EventRequest request = vm.runBody(slot, sizeof(body) + 1, EventFacts());
        assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                      "guarded clear_lure is handled");
    }
    test.assert(stubClearLureCalls, static_cast<uint8_t>(1),
                "guarded clear_lure clears the zone exactly once");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "body continues after clear_lure: following say queues");

    resetState();
    {
        const EventRequest request =
            vm.runBody(slot, sizeof(body) + 1, EventFacts());
        assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                      "unguarded clear_lure path returns no request");
    }
    test.assert(stubClearLureCalls, static_cast<uint8_t>(0),
                "flag clear: the guarded clear never fires");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "flag clear: following say still queues");

    // if flag0 clear_lure; heal; say {1}; warp 0 0; -- the defeat-body
    // shape: clearing must not swallow the following terminal, and the
    // pending heal still applies before the warp returns.
    const uint8_t defeatShape[] = {op(EventOpcode::IfFlag), 0, 1, 1,
                                   op(EventOpcode::ClearLure), op(EventOpcode::Heal),
                                   op(EventOpcode::Say), 1, 0, 1,
                                   op(EventOpcode::Warp), 0, 0};
    loadBody(slot, defeatShape, sizeof(defeatShape));
    resetState();
    setFlagById(gameState, 0);
    player = Player();
    player.party[0].id = 0;
    player.party[0].level = 1;
    player.party[0].hp = 10;
    player.creatureHPs[0] = 3;
    {
        const EventRequest request =
            vm.runBody(slot, sizeof(defeatShape) + 1, EventFacts());
        assertRequest(test, request, EventRequestKind::Warp, 0, 0, 0,
                      "clear_lure before warp still returns the warp");
    }
    test.assert(stubClearLureCalls, static_cast<uint8_t>(1),
                "defeat shape clears exactly once");
    test.assert(player.creatureHPs[0], static_cast<uint8_t>(10),
                "defeat shape heal still applies in dispatch");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "defeat shape say queues between clear and warp");
    player = Player();
    t.addTest(test);
}

// Packet P07 paged say: [Say, page_count, BE-u16 indices...] enqueues its
// pages in order with continuation flags, one pop (one fresh A at the
// caller) reveals exactly one next page, and an invalid span -- zero or
// over-maximum count, a bad index on any page, an overrunning span, or
// insufficient queue room -- queues nothing from the span and never
// executes operand bytes as instructions.
void pagedSayGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];

    // say {2|3|4} (odd: three pages), then set flag1: the following
    // instruction proves the interpreter lands on the next boundary.
    const uint8_t threePages[] = {op(EventOpcode::Say), 3, 0, 2, 0, 3, 0, 4,
                                  op(EventOpcode::SetFlag), 0, 2};
    loadBody(slot, threePages, sizeof(threePages));
    resetState();
    EventRequest request = vm.runBody(slot, sizeof(threePages) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "paged say returns no request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(3),
                "three pages queue in order");
    test.assert(dialogText(0), static_cast<uint16_t>(2), "page 1 text");
    test.assert(dialogText(1), static_cast<uint16_t>(3), "page 2 text");
    test.assert(dialogText(2), static_cast<uint16_t>(4), "page 3 text");
    test.assert(((dialogMenu.moreMask & (1u << 0)) != 0), true, "page 1 continues");
    test.assert(((dialogMenu.moreMask & (1u << 1)) != 0), true, "page 2 continues");
    test.assert(((dialogMenu.moreMask & (1u << 2)) != 0), false, "page 3 is last");
    test.assert(getFlagById(gameState, 1), true,
                "instruction after the span executes at its boundary");
    // One pop per fresh A: each pop reveals exactly the next page, and
    // the final pop empties the queue without anything reopening.
    dialogMenu.popMenu();
    test.assert(dialogText(0), static_cast<uint16_t>(3),
                "one dismissal reveals page 2 only");
    test.assert(((dialogMenu.moreMask & (1u << 0)) != 0), true, "page 2 still continues");
    dialogMenu.popMenu();
    test.assert(dialogText(0), static_cast<uint16_t>(4),
                "second dismissal reveals page 3 only");
    test.assert(((dialogMenu.moreMask & (1u << 0)) != 0), false, "last page has no marker");
    dialogMenu.popMenu();
    test.assert(dialogMenu.peek(), false, "final dismissal empties the queue");

    // Repeated page index reuses the same text twice.
    const uint8_t repeated[] = {op(EventOpcode::Say), 2, 0, 5, 0, 5};
    loadBody(slot, repeated, sizeof(repeated));
    resetState();
    vm.runBody(slot, sizeof(repeated) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(2),
                "repeated page queues twice");
    test.assert(dialogText(0), static_cast<uint16_t>(5), "repeat page 1");
    test.assert(dialogText(1), static_cast<uint16_t>(5), "repeat page 2");

    // Six pages (the 12-line maximum) fill the queue exactly.
    const uint8_t sixPages[] = {op(EventOpcode::Say), 6, 0, 0, 0, 1, 0, 2,
                                0, 3, 0, 4, 0, 5};
    loadBody(slot, sixPages, sizeof(sixPages));
    resetState();
    vm.runBody(slot, sizeof(sixPages) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(6),
                "six pages queue to capacity");
    test.assert(dialogText(5), static_cast<uint16_t>(5), "sixth page text");

    // Bad index on page 3: nothing from the span queues (atomic), and
    // the following instruction still executes at the span boundary.
    const uint8_t badSpan[] = {op(EventOpcode::Say), 3, 0, 1, 0, 2, 0, 99,
                               op(EventOpcode::SetFlag), 0, 4};
    loadBody(slot, badSpan, sizeof(badSpan));
    resetState();
    vm.runBody(slot, sizeof(badSpan) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "bad index on page 3 queues no page of the span");
    test.assert(getFlagById(gameState, 2), true,
                "body continues at the boundary after a rejected span");

    // Zero page count: nothing queues, boundary intact.
    const uint8_t zeroPages[] = {op(EventOpcode::Say), 0,
                                 op(EventOpcode::SetFlag), 0, 8};
    loadBody(slot, zeroPages, sizeof(zeroPages));
    resetState();
    vm.runBody(slot, sizeof(zeroPages) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "zero page count queues nothing");
    test.assert(getFlagById(gameState, 3), true,
                "zero-count span is skipped whole");

    // Over-maximum count (7) with the bytes present: nothing queues.
    const uint8_t sevenPages[] = {op(EventOpcode::Say), 7, 0, 0, 0, 0, 0, 0,
                                  0, 0, 0, 0, 0, 0, 0, 0,
                                  op(EventOpcode::SetFlag), 0, 16};
    loadBody(slot, sevenPages, sizeof(sevenPages));
    resetState();
    vm.runBody(slot, sizeof(sevenPages) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "seven pages queue nothing");
    test.assert(getFlagById(gameState, 4), true,
                "over-maximum span is skipped whole");

    // Span overrun: the declared pages run past the body length, so the
    // dispatch stops with nothing queued and nothing past it executed.
    const uint8_t overrun[] = {op(EventOpcode::Say), 3, 0, 1, 0, 2,
                               op(EventOpcode::SetFlag), 0, 32};
    loadBody(slot, overrun, sizeof(overrun));
    resetState();
    request = vm.runBody(slot, 6, EventFacts()); // cuts inside the span
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "overrunning span returns no request");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "overrunning span queues nothing");
    test.assert(getFlagById(gameState, 5), false,
                "overrunning span executes nothing past it");

    // Insufficient room: four entries already queued, a three-page span
    // cannot partially enqueue; a two-page span fits exactly.
    const uint8_t three[] = {op(EventOpcode::Say), 3, 0, 1, 0, 2, 0, 3};
    loadBody(slot, three, sizeof(three));
    resetState();
    for (uint8_t i = 0; i < 4; ++i) {
        dialogMenu.pushScriptPage(static_cast<uint16_t>(i), false);
    }
    vm.runBody(slot, sizeof(three) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(4),
                "insufficient room queues no page of the span");
    test.assert(dialogText(0), static_cast<uint16_t>(0),
                "existing head survives a refused span");
    const uint8_t two[] = {op(EventOpcode::Say), 2, 0, 6, 0, 7};
    loadBody(slot, two, sizeof(two));
    vm.runBody(slot, sizeof(two) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(6),
                "two-page span fills the remaining room exactly");
    test.assert(dialogText(4), static_cast<uint16_t>(6), "fits page 1");
    test.assert(dialogText(5), static_cast<uint16_t>(7), "fits page 2");

    // False guard skips all pages of a span atomically (skip = 2 + 2*3);
    // the following unguarded say still queues its single page.
    const uint8_t guarded[] = {op(EventOpcode::IfFlag),    0,    1, 8,
                               op(EventOpcode::Say),      3, 0, 1, 0, 2, 0, 3,
                               op(EventOpcode::Say),      1, 0, 4};
    loadBody(slot, guarded, sizeof(guarded));
    resetState();
    vm.runBody(slot, sizeof(guarded) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "false guard queues no page of the span");
    test.assert(dialogText(0), static_cast<uint16_t>(4),
                "following say queues after the skipped span");
    setFlagById(gameState, 0);
    resetState();
    setFlagById(gameState, 0);
    vm.runBody(slot, sizeof(guarded) + 1, EventFacts());
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(4),
                "true guard queues all pages plus the following say");
    t.addTest(test);
}

// Packet P08 battle text subset: only Say/SetFlag/ClearFlag/Stop/End and
// IfFlag/IfNotFlag guards execute. The validation pass rejects the whole
// body — no partial enqueue, no flag write, no world effect — for any
// movement/item/mode op, any other guard, a bad span/index/room or a
// missing terminator. Duplicate delivery of a valid body is harmless.
void battleTextGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];

    // Valid subset in authored order: a two-page say, the lesson flag set,
    // then a same-body guard on that flag gates one more page.
    const uint8_t valid[] = {op(EventOpcode::Say),    2, 0, 2, 0, 3,
                             op(EventOpcode::SetFlag), 0, 1,
                             op(EventOpcode::IfFlag),  0,  1, 4,
                             op(EventOpcode::Say),    1, 0, 4};
    loadBody(slot, valid, sizeof(valid));
    resetState();
    test.assert(vm.runBattleBody(slot, sizeof(valid) + 1),
                static_cast<uint8_t>(3), "valid battle body queues 3 pages");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(3),
                "valid battle body dialog count");
    test.assert(dialogText(0), static_cast<uint16_t>(2), "battle page 1");
    test.assert(dialogText(1), static_cast<uint16_t>(3), "battle page 2");
    test.assert(dialogText(2), static_cast<uint16_t>(4),
                "same-body flag guard queues its page");
    test.assert(getFlagById(gameState, 0), true, "battle body sets lesson flag");
    // Duplicate delivery: clear the queue, deliver again, same outcome.
    dialogMenu.clear();
    test.assert(vm.runBattleBody(slot, sizeof(valid) + 1),
                static_cast<uint8_t>(3), "duplicate battle delivery queues");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(3),
                "duplicate delivery count");
    dialogMenu.clear();

    // Lesson pattern (the battle_open stub shape): guarded stop, say, set.
    const uint8_t lesson[] = {op(EventOpcode::IfFlag), 0, 2, 2,
                              op(EventOpcode::Stop),
                              op(EventOpcode::Say), 1, 0, 5,
                              op(EventOpcode::SetFlag), 0, 2};
    loadBody(slot, lesson, sizeof(lesson));
    resetState();
    test.assert(vm.runBattleBody(slot, sizeof(lesson) + 1),
                static_cast<uint8_t>(1), "lesson shows once");
    test.assert(getFlagById(gameState, 1), true, "lesson flag recorded");
    dialogMenu.clear();
    test.assert(vm.runBattleBody(slot, sizeof(lesson) + 1),
                static_cast<uint8_t>(0), "taught lesson stops silently");
    test.assert(dialogMenu.peek(), false, "taught lesson queues none");

    // Rejected ops behind a valid say and a flag write: nothing at all
    // happens — no page, no flag, and none of the world-effect stubs fire.
    const uint8_t badOps[] = {op(EventOpcode::Warp), op(EventOpcode::Heal),
                              op(EventOpcode::Picker), op(EventOpcode::Train),
                              op(EventOpcode::ClearLure), op(EventOpcode::Plant),
                              op(EventOpcode::Harvest), op(EventOpcode::Heals),
                              op(EventOpcode::Xp)};
    for (uint8_t bad : badOps) {
        const uint8_t body[] = {op(EventOpcode::SetFlag), 0, 8,
                                op(EventOpcode::Say), 1, 0, 1,
                                bad, 0, 0};
        loadBody(slot, body, sizeof(body));
        resetState();
        test.assert(vm.runBattleBody(slot, sizeof(body) + 1),
                    static_cast<uint8_t>(0), "non-text battle op rejected");
        test.assert(dialogMenu.peek(), false,
                    "rejected battle body enqueues nothing");
        test.assert(getFlagById(gameState, 3), false,
                    "rejected battle body writes no flag");
        test.assert(stubClearLureCalls, static_cast<uint8_t>(0),
                    "rejected op never clears a lure");
        test.assert(stubHealsCalls, static_cast<uint8_t>(0),
                    "rejected op never grants heals");
        test.assert(stubXpCalls, static_cast<uint8_t>(0),
                    "rejected op never grants xp");
    }

    // Illegal guards and shapes reject whole.
    const uint8_t badGuards[][10] = {
        {op(EventOpcode::IfOk), 4, op(EventOpcode::Say), 1, 0, 1, 0, 0},
        {op(EventOpcode::IfNotOk), 4, op(EventOpcode::Say), 1, 0, 1, 0, 0},
        {op(EventOpcode::IfTrainer), 0, 4, op(EventOpcode::Say), 1, 0, 0, 0},
        {op(EventOpcode::IfStage), 0, 0, 5, op(EventOpcode::Say), 1, 0, 0},
        {op(EventOpcode::IfFlag), 0, 1, 3, op(EventOpcode::IfFlag), 0, 1, 4, 0, 0},
        {op(EventOpcode::IfFlag), 0, 1, 1, op(EventOpcode::End), 0, 0, 0, 0},
        {25, op(EventOpcode::Say), 1, 0, 1, 0, 0, 0},
    };
    for (const auto &body : badGuards) {
        loadBody(slot, body, sizeof(body));
        resetState();
        test.assert(vm.runBattleBody(slot, sizeof(body) + 1),
                    static_cast<uint8_t>(0), "illegal battle guard rejected");
        test.assert(dialogMenu.peek(), false, "illegal guard queues none");
    }

    // Say span validation is whole-body: a bad second span rejects the
    // first span too; zero/seven counts and overruns queue nothing.
    const uint8_t badSecond[] = {op(EventOpcode::Say), 1, 0, 1,
                                 op(EventOpcode::Say), 1, 0, 99};
    loadBody(slot, badSecond, sizeof(badSecond));
    resetState();
    test.assert(vm.runBattleBody(slot, sizeof(badSecond) + 1),
                static_cast<uint8_t>(0), "bad index rejects whole body");
    test.assert(dialogMenu.peek(), false, "bad index queues no earlier page");

    const uint8_t zeroPages[] = {op(EventOpcode::Say), 0};
    loadBody(slot, zeroPages, sizeof(zeroPages));
    resetState();
    test.assert(vm.runBattleBody(slot, sizeof(zeroPages) + 1),
                static_cast<uint8_t>(0), "zero-page battle say rejected");

    const uint8_t sevenPages[] = {op(EventOpcode::Say), 7, 0, 0, 0, 0, 0, 0,
                                  0, 0, 0, 0, 0, 0, 0, 0};
    loadBody(slot, sevenPages, sizeof(sevenPages));
    resetState();
    test.assert(vm.runBattleBody(slot, sizeof(sevenPages) + 1),
                static_cast<uint8_t>(0), "seven-page battle say rejected");

    const uint8_t overrun[] = {op(EventOpcode::Say), 3, 0, 1, 0, 2, 0, 3};
    loadBody(slot, overrun, sizeof(overrun));
    resetState();
    test.assert(vm.runBattleBody(slot, 6), static_cast<uint8_t>(0),
                "overrunning battle span rejected");
    test.assert(dialogMenu.peek(), false, "overrun queues nothing");

    // Insufficient room rejects whole; a fitting span still queues.
    const uint8_t twoPages[] = {op(EventOpcode::Say), 2, 0, 6, 0, 7};
    loadBody(slot, twoPages, sizeof(twoPages));
    resetState();
    for (uint8_t i = 0; i < 5; ++i) {
        dialogMenu.pushScriptPage(static_cast<uint16_t>(i), false);
    }
    test.assert(vm.runBattleBody(slot, sizeof(twoPages) + 1),
                static_cast<uint8_t>(0), "roomless battle say rejected");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(5),
                "roomless rejection preserves the queue");
    dialogMenu.popMenu();
    test.assert(vm.runBattleBody(slot, sizeof(twoPages) + 1),
                static_cast<uint8_t>(2), "fitting battle say queues");
    dialogMenu.clear();

    // Truncated flag operand rejects whole with no write.
    const uint8_t truncated[] = {op(EventOpcode::SetFlag)};
    loadBody(slot, truncated, sizeof(truncated));
    resetState();
    test.assert(vm.runBattleBody(slot, 1), static_cast<uint8_t>(0),
                "truncated battle body rejected");
    test.assert(getFlagById(gameState, 0), false, "truncation writes no flag");

    // False guard suppresses only its gated set; the body continues.
    // The guard skips its own operands (skip 4 addresses the SetFlag mask
    // byte, not the next opcode); the whole body is rejected with no write.
    const uint8_t guardedSet[] = {op(EventOpcode::IfFlag), 0, 4, 4,
                                  op(EventOpcode::SetFlag), 0, 8,
                                  op(EventOpcode::Say), 1, 0, 4};
    loadBody(slot, guardedSet, sizeof(guardedSet));
    resetState();
    test.assert(vm.runBattleBody(slot, sizeof(guardedSet) + 1),
                static_cast<uint8_t>(1), "false guard still reaches the say");
    test.assert(getFlagById(gameState, 3), false, "false guard suppresses its set");
    t.addTest(test);
}

// Exhaustive sweep over every addressable saved flag bit: set, clear, a true
// guard and a false guard, each driven by the compiler-emitted (byte, mask)
// operand pair. The generated allocation currently fills five bits of byte 0;
// the sweep walks all eight bits so a byte crossing is covered by the same
// form the generator emits.
void everyFlagBitOperandSweepTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128] = {};
    const uint8_t bits = static_cast<uint8_t>(sizeof(FLAG_BIT_ARRAY) * 8);
    for (uint8_t id = 0; id < bits; ++id) {
        const uint8_t byteIndex = flagByte(id);
        const uint8_t mask = flagMask(id);
        // say {0}; set id; if id say {1}; clear id; if !id say {2};
        const uint8_t body[] = {
            op(EventOpcode::Say),          1, 0, 0,
            op(EventOpcode::SetFlag),      byteIndex, mask,
            op(EventOpcode::IfFlag),       byteIndex, mask, 4,
            op(EventOpcode::Say),          1, 0, 1,
            op(EventOpcode::ClearFlag),    byteIndex, mask,
            op(EventOpcode::IfNotFlag),    byteIndex, mask, 4,
            op(EventOpcode::Say),          1, 0, 2,
        };
        loadBody(slot, body, sizeof(body));
        resetState();
        vm.runBody(slot, sizeof(body), EventFacts());
        test.assert(getFlagById(gameState, id), false,
                    "set then clear leaves the flag clear");
        test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(3),
                    "every say on the path queues");
        test.assert(dialogText(0), static_cast<uint16_t>(0), "top-level say");
        test.assert(dialogText(1), static_cast<uint16_t>(1),
                    "true guard runs its say");
        test.assert(dialogText(2), static_cast<uint16_t>(2),
                    "false guard on the cleared flag runs its say");
        // The neighbouring bits of the same byte are untouched by the pair.
        for (uint8_t other = 0; other < 8; ++other) {
            if (other == id % 8 || flagByte(other) != byteIndex) continue;
            test.assert(gameState.getFlag(byteIndex,
                                          static_cast<uint8_t>(1u << other)),
                        false, "the operand selects exactly one saved bit");
        }
    }
    t.addTest(test);
}

void stationCommandsGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];

    // IfStation(3, tracks=2) guarding a 4-byte Say; then Station site 5.
    const uint8_t body[] = {op(EventOpcode::IfStation), 3, 2, 4,
                            op(EventOpcode::Say), 1, 0, 2,
                            op(EventOpcode::Station), 5};
    loadBody(slot, body, sizeof(body));

    resetState();
    stubStationPhase = static_cast<uint8_t>(LureStation::Phase::Tracks);
    EventRequest request = vm.runBody(slot, sizeof(body) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Station, 5, 0, 0,
                  "matching station guard runs guarded say then request");
    test.assert(stubStationSite, static_cast<uint8_t>(3),
                "guard queries its site operand");
    test.assert(stubStationQueries, static_cast<uint8_t>(1),
                "guard queries phase once");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                "guarded say queues on match");
    test.assert(dialogText(0), static_cast<uint16_t>(2),
                "guarded say text index");

    resetState();
    stubStationPhase = static_cast<uint8_t>(LureStation::Phase::Ready);
    request = vm.runBody(slot, sizeof(body) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Station, 5, 0, 0,
                  "station request still runs after skipped say");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "false station guard skips whole paged say");

    // Guarded Station (2-byte payload) skip width: false skips the request,
    // true executes it.
    const uint8_t guardedStation[] = {op(EventOpcode::IfStation), 1, 3, 2,
                                      op(EventOpcode::Station), 7};
    loadBody(slot, guardedStation, sizeof(guardedStation));
    resetState();
    stubStationPhase = static_cast<uint8_t>(LureStation::Phase::Ready);
    request = vm.runBody(slot, sizeof(guardedStation) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Station, 7, 0, 0,
                  "matching guard executes 2-byte station request");
    resetState();
    stubStationPhase = static_cast<uint8_t>(LureStation::Phase::Baited);
    request = vm.runBody(slot, sizeof(guardedStation) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "false guard skips 2-byte station request");

    // Guarded Stop (1-byte) skip width; false continues to the station.
    const uint8_t guardedStop[] = {op(EventOpcode::IfStation), 0, 4, 1,
                                   op(EventOpcode::Stop),
                                   op(EventOpcode::Station), 2};
    loadBody(slot, guardedStop, sizeof(guardedStop));
    resetState();
    stubStationPhase = static_cast<uint8_t>(LureStation::Phase::Busy);
    request = vm.runBody(slot, sizeof(guardedStop) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "matching busy guard executes Stop");
    resetState();
    stubStationPhase = static_cast<uint8_t>(LureStation::Phase::Empty);
    request = vm.runBody(slot, sizeof(guardedStop) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Station, 2, 0, 0,
                  "false busy guard skips Stop to station request");

    // Station after a pending plot effect fails loudly, not silently,
    // under the same generic pending-plot rule as every other terminal:
    // the unhandled request names the pending Plant and its plot.
    const uint8_t plantStation[] = {op(EventOpcode::Plant), 0,
                                    op(EventOpcode::Station), 0};
    loadBody(slot, plantStation, sizeof(plantStation));
    resetState();
    EventFacts facts;
    facts.stagePlot = 0;
    facts.stage = 0;
    request = vm.runBody(slot, sizeof(plantStation) + 1, facts);
    assertRequest(test, request, EventRequestKind::UnhandledEffect,
                  static_cast<uint8_t>(EventOpcode::Plant), 0, 0,
                  "pending plant plus station is unhandled");
    t.addTest(test);
}

void fieldCommandsGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    // Local face record [Field=24, source 7][End] returns one by-value request
    // without touching dialog, flags or game state.
    const uint8_t body[] = {op(EventOpcode::Field), 7};
    loadBody(slot, body, sizeof(body));
    resetState(To1D(9, 2));
    EventRequest request = vm.runBody(slot, sizeof(body) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Field, 7, 0, 0,
                  "field terminal request carries source id");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "field queues no dialog in the VM");
    // Guarded 2-byte Field skip equals its encoded width.
    const uint8_t guarded[] = {op(EventOpcode::IfFlag), 0, 1, 2,
                               op(EventOpcode::Field), 4};
    loadBody(slot, guarded, sizeof(guarded));
    resetState();
    setFlagById(gameState, 0);
    request = vm.runBody(slot, sizeof(guarded) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Field, 4, 0, 0,
                  "matching guard executes field request");
    resetState();
    request = vm.runBody(slot, sizeof(guarded) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "false guard skips field request");
    // Pending plot plus Field stops loudly like other terminals.
    const uint8_t plantField[] = {op(EventOpcode::Plant), 0,
                                  op(EventOpcode::Field), 0};
    loadBody(slot, plantField, sizeof(plantField));
    resetState();
    EventFacts facts;
    facts.stagePlot = 0;
    facts.stage = 0;
    request = vm.runBody(slot, sizeof(plantField) + 1, facts);
    assertRequest(test, request, EventRequestKind::UnhandledEffect,
                  static_cast<uint8_t>(EventOpcode::Plant), 0, 0,
                  "pending plant plus field is unhandled");
    t.addTest(test);
}

void shopCommandsGoldenTest(TestSuite &t) {
    Test test = Test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    // Local face record [Shop=25, shop 3][End] returns one by-value request
    // without touching dialog, flags or game state.
    const uint8_t body[] = {op(EventOpcode::Shop), 3};
    loadBody(slot, body, sizeof(body));
    resetState(To1D(9, 2));
    EventRequest request = vm.runBody(slot, sizeof(body) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Shop, 3, 0, 0,
                  "shop terminal request carries shop id");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "shop queues no dialog in the VM");
    // Guarded 2-byte Shop skip equals its encoded width.
    const uint8_t guarded[] = {op(EventOpcode::IfFlag), 0, 1, 2,
                               op(EventOpcode::Shop), 6};
    loadBody(slot, guarded, sizeof(guarded));
    resetState();
    setFlagById(gameState, 0);
    request = vm.runBody(slot, sizeof(guarded) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Shop, 6, 0, 0,
                  "matching guard executes shop request");
    resetState();
    request = vm.runBody(slot, sizeof(guarded) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "false guard skips shop request");
    // Pending plot plus Shop stops loudly like other terminals.
    const uint8_t plantShop[] = {op(EventOpcode::Plant), 0,
                                 op(EventOpcode::Shop), 0};
    loadBody(slot, plantShop, sizeof(plantShop));
    resetState();
    EventFacts facts;
    facts.stagePlot = 0;
    facts.stage = 0;
    request = vm.runBody(slot, sizeof(plantShop) + 1, facts);
    assertRequest(test, request, EventRequestKind::UnhandledEffect,
                  static_cast<uint8_t>(EventOpcode::Plant), 0, 0,
                  "pending plant plus shop is unhandled");
    t.addTest(test);
}

void arenaCommandsGoldenTest(TestSuite &t) {
    Test test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    // Local face record [Arena=26, bout 3][End] returns one by-value request
    // without touching dialog, flags or game state.
    const uint8_t body[] = {op(EventOpcode::Arena), 3};
    loadBody(slot, body, sizeof(body));
    resetState(To1D(9, 2));
    EventRequest request = vm.runBody(slot, sizeof(body) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Arena, 3, 0, 0,
                  "arena terminal request carries bout id");
    test.assert(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                "arena queues no dialog in the VM");
    // Guarded 2-byte Arena skip equals its encoded width.
    const uint8_t guarded[] = {op(EventOpcode::IfFlag), 0, 1, 2,
                               op(EventOpcode::Arena), 6};
    loadBody(slot, guarded, sizeof(guarded));
    resetState();
    setFlagById(gameState, 0);
    request = vm.runBody(slot, sizeof(guarded) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::Arena, 6, 0, 0,
                  "matching guard executes arena request");
    resetState();
    request = vm.runBody(slot, sizeof(guarded) + 1, EventFacts());
    assertRequest(test, request, EventRequestKind::None, 0, 0, 0,
                  "false guard skips arena request");
    // Pending plot plus Arena stops loudly like other terminals.
    const uint8_t plantArena[] = {op(EventOpcode::Plant), 0,
                                  op(EventOpcode::Arena), 0};
    loadBody(slot, plantArena, sizeof(plantArena));
    resetState();
    EventFacts facts;
    facts.stagePlot = 0;
    facts.stage = 0;
    request = vm.runBody(slot, sizeof(plantArena) + 1, facts);
    assertRequest(test, request, EventRequestKind::UnhandledEffect,
                  static_cast<uint8_t>(EventOpcode::Plant), 0, 0,
                  "pending plant plus arena is unhandled");
    t.addTest(test);
}

// W2-P dynamic two-site plot resolution: World supplies PLOT_STAGE_DYNAMIC
// and the VM resolves the actual plot operand at the first stage guard. Plant
// and harvest probe the per-plot reward (plot 0 -> item 1, plot 1 -> item 4)
// and return the encoded reward to World without mutating bag/stages.
void dynamicPlotGoldenTest(TestSuite &t) {
    Test test(__func__);
    ScriptVm vm = {};
    uint8_t slot[128];
    // if stage 1 0 plant 1; if stage 1 1 say {5}; if stage 1 1 stop;
    // if stage 1 2 say {5}; if stage 1 2 stop; harvest 1;
    // if ok say {6}; if !ok say {7};
    const uint8_t plot[] = {
        op(EventOpcode::IfStage), 1, 0, 2, op(EventOpcode::Plant), 1,
        op(EventOpcode::IfStage), 1, 1, 4, op(EventOpcode::Say), 1, 0, 5,
        op(EventOpcode::IfStage), 1, 1, 1, op(EventOpcode::Stop),
        op(EventOpcode::IfStage), 1, 2, 4, op(EventOpcode::Say), 1, 0,5,
        op(EventOpcode::IfStage), 1, 2, 1, op(EventOpcode::Stop),
        op(EventOpcode::Harvest), 1,
        op(EventOpcode::IfOk), 4, op(EventOpcode::Say), 1, 0, 6,
        op(EventOpcode::IfNotOk), 4, op(EventOpcode::Say), 1, 0, 7,
    };
    loadBody(slot, plot, sizeof(plot));
    EventFacts facts;
    facts.stagePlot = PLOT_STAGE_DYNAMIC;
    auto reset = [&](uint8_t plot0Stage) {
        resetState();
        plants = PlantGameState{};
        for (uint8_t i = 0; i < plot0Stage; ++i)
            plants.plantStages.increment(FIRST_BETA_PLOT_INDEX);
        player = Player();
        item::inventoryClear(player.inventory);
        dialogMenu.clear();
    };

    test.assert(PlotReward::item(0), static_cast<uint8_t>(1), "plot 0 item 1");
    test.assert(PlotReward::item(1), static_cast<uint8_t>(4), "plot 1 item 4");
    test.assert(PlotReward::count(0), static_cast<uint8_t>(1), "plot 0 count 1");
    test.assert(PlotReward::count(1), static_cast<uint8_t>(1), "plot 1 count 1");

    // Empty plot 1: dynamic guard resolves plot 1, Plant yields a plot-1
    // request; plot 0 stage and plot 1 live stage are untouched by the VM.
    reset(2);
    EventRequest request = vm.runBody(slot, sizeof(plot) + 1, facts);
    assertRequest(test, request, EventRequestKind::Plant, 1, 0, 0,
                  "dynamic empty plot 1 yields Plant plot 1");
    test.assert(plants.plantStages.getStage(1), static_cast<uint8_t>(0),
                "VM plant leaves plot 1 stage to World");
    test.assert(plants.plantStages.getStage(0), static_cast<uint8_t>(2),
                "plot 0 stage stays independent");
    test.assert(dialogText(0), static_cast<uint16_t>(5),
                "just-planted plot 1 queues Growing");

    // Mature plot 1 with full item 1 stack: probes item 4, so harvest is ok
    // and carries reward 4+1 back to World; item 1 saturation is irrelevant.
    reset(1);
    for (uint8_t i = 0; i < 3; ++i) plants.plantStages.increment(1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       PlotReward::item(FIRST_BETA_PLOT_INDEX), item::COUNT_MAX);
    request = vm.runBody(slot, sizeof(plot) + 1, facts);
    assertRequest(test, request, EventRequestKind::Harvest, 1, 1, 5,
                  "dynamic mature plot 1 yields Harvest item 4 encoded");
    test.assert(dialogText(0), static_cast<uint16_t>(6),
                "mature plot 1 queues Lure picked");

    // Full item 4 stack rejects harvest on plot 1 (probes item 4) and queues
    // Bag full; VM still leaves stages/bag to World.
    reset(1);
    for (uint8_t i = 0; i < 3; ++i) plants.plantStages.increment(1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       PlotReward::item(1), item::COUNT_MAX);
    request = vm.runBody(slot, sizeof(plot) + 1, facts);
    test.assert(request.kind, static_cast<uint8_t>(EventRequestKind::Harvest),
                "full item 4 plot 1 yields Harvest");
    test.assert(request.a, static_cast<uint8_t>(1), "full refusal targets plot 1");
    test.assert(request.b, static_cast<uint8_t>(0), "full item 4 refuses plot 1");
    test.assert(dialogText(0), static_cast<uint16_t>(7),
                "plot 1 refusal queues Bag full");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     PlotReward::item(1)),
                static_cast<uint8_t>(item::COUNT_MAX),
                "plot 1 full stack stays at max");
    player = Player();
    t.addTest(test);
}

void ScriptVmTest(TestRunner &r) {
    TestSuite t = TestSuite("Compact event VM golden cases");
    guardPathsGoldenTest(t);
    stopAndTextZeroGoldenTest(t);
    flagImmediacyOrderAndFalseGuardTest(t);
    everyFlagBitOperandSweepTest(t);
    guardedWarpTerminalGoldenTest(t);
    terminalRequestGoldenTest(t);
    unhandledEffectFailsLoudlyTest(t);
    plantHarvestGoldenTest(t);
    dynamicPlotGoldenTest(t);
    wildWinRewardsGoldenTest(t);
    guidedClearLureGoldenTest(t);
    pagedSayGoldenTest(t);
    battleTextGoldenTest(t);
    localRecordSelectionGoldenTest(t);
    boundsGoldenTest(t);
    callerStateIsolationTest(t);
    stationCommandsGoldenTest(t);
    fieldCommandsGoldenTest(t);
    shopCommandsGoldenTest(t);
    arenaCommandsGoldenTest(t);
    r.addTestSuite(t);
}
