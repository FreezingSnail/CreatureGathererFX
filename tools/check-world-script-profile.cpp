#include "../src/vm/opcodes.hpp"
#include "../src/creature/QuestCompanion.hpp"
#include "../src/flags/flag_bit_array.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// Host guard for the candidate event command stream (design SS5.1-5.2, 6).
// It independently re-decodes every slot from the emitted bytes: canonical
// local records, global bodies, guard skip lengths, operand references and
// the contextual legality matrix.  Slot geometry and the flag count below
// are the constants emitted in
// tst/fxdatatest/generated/script_data.hpp (EventFixture) and
// fxdata/generated/flags.hpp; the generated headers themselves stay
// read-only inputs and are not included here (script_data.hpp needs
// <avr/pgmspace.h>).  Rechecked against the regenerated headers at the
// packet P06 cutover: EventFixture scriptSlotCount=2060,
// scriptSlotBytes=128, globalSlotBase=2048, globalSlotCount=12, and the
// five flags in lexical order flag_beta_complete=0, flag_door=1,
// flag_gift=2, flag_lesson=3, flag_started=4 (P11: the box adds the
// gift/started stage flags; flag_caught retired with the deposit battle.
// P12: flag_lesson gates the one-time battle_open teaching pages; the
// saved array stays one byte, so the save encoding is unchanged).

namespace {
constexpr std::size_t kLocalSlotCount = 2048;
constexpr std::size_t kGlobalSlotBase = 2048;
constexpr std::size_t kGlobalSlotCount = 12;
constexpr std::size_t kSlotCount = 2060; // EventFixture::scriptSlotCount
constexpr std::size_t kSlotSize = 128;   // EventFixture::scriptSlotBytes
// Dialog pages are two 18-glyph rows. text.bin stores every page padded to
// this fixed size so the AVR reads one page at a fixed stride (in-flight
// text-padding change from the A14/A16/A17 work; kept in both arms).
constexpr std::size_t kTextPageBytes = 36;
constexpr std::size_t kFlagCount = 5;    // beta_complete, door, gift, lesson, started; default/test flag count
constexpr std::size_t kMaxFlags = 240;   // Saved story bits 0..239
constexpr std::size_t kMaxStationSites = 8;   // LS1/LS2 site ids 0..7
constexpr std::size_t kMaxFieldSources = 16;  // FF-1 source ids 0..15
constexpr std::size_t kMaxShops = 8;          // SS-1 shop ids 0..7
constexpr std::size_t kMaxArenaBouts = 8;     // AR-1 arena bout ids 0..7
constexpr std::size_t kMaxStationPhase = 4;   // empty, baited, tracks, ready, busy
constexpr std::size_t kFlagBytes = kMaxFlags / 8; // saved bytes ADDRESSABLE by an operand
constexpr std::size_t kTextQueueCapacity = 6; // design SS4.3 dialog queue
constexpr std::size_t kMaxTextPages = 1536;   // matches the cgfx-tools text bank (fsgc.6)
// 1536 padded 38-byte records (2-byte length + 36-byte page) keep the last
// u16 blob offset at 1535*38 = 58330 < 65536, so the existing u16 cursor and
// offsets stay valid; page 1536 is the first rejected index.
constexpr std::size_t kMaxBattleBodyBytes = 24; // battle slot text buffer
constexpr std::size_t kMaxPathStates = 65536; // matches the Tools bound

static_assert(kSlotCount == kLocalSlotCount + kGlobalSlotCount,
              "slot geometry mirrors EventFixture");
static_assert(kFlagCount <= kMaxFlags, "flag count within saved capacity");
static_assert(kFlagCount <= sizeof(FLAG_BIT_ARRAY) * 8,
              "flag count fits the emitted FLAG_BIT_ARRAY");
// Runtime flag range: defaults to the five first-beta flags for unit tests;
// main() reads the sibling generated flags.hpp so later connected areas and
// fixed arena flags can occupy sparse appended bits (for example reserved
// base bits 0..=8 plus arena bits 12..=14, with holes at 9..=11). The active
// range is max index + 1 (up to the 240-bit saved capacity).
std::size_t activeFlagCount = kFlagCount;
// Packed field-source count: defaults to the FF-1 planning cap for unit
// fixtures; main() reads the generated fieldSources.txt count so every
// compiled Field operand names an actually packed source (not merely <= 15).
std::size_t activeFieldSourceCount = kMaxFieldSources;
// Shipping cart profile (CreatureGathererFX-fsgc.2): the shipping FX/Mini
// VM is built with CGFX_VM_CART_PROFILE and omits Picker, PickerRegular,
// IfStation, ClearLure and Heals, so the packed cart must not use them at
// all. The standalone checker always runs in this mode; host fixtures call
// validateWorldScriptProfile with cartProfile=false to keep full coverage.
bool activeCartProfile = false;

enum class Trigger : uint8_t {
    Stand,
    Face,
    Start,
    WildWin,
    Defeat,
    TrainerWin,
    Chosen,
    Refused,
    BattleOpen,
    DrawHit,
    DrawMiss,
    DrawFull,
    Moved,
    Blocked,
};

const char* triggerName(Trigger trigger) {
    switch (trigger) {
    case Trigger::Stand: return "stand";
    case Trigger::Face: return "face";
    case Trigger::Start: return "start";
    case Trigger::WildWin: return "wild_win";
    case Trigger::Defeat: return "defeat";
    case Trigger::TrainerWin: return "trainer_win";
    case Trigger::Chosen: return "chosen";
    case Trigger::Refused: return "refused";
    case Trigger::BattleOpen: return "battle_open";
    case Trigger::DrawHit: return "draw_hit";
    case Trigger::DrawMiss: return "draw_miss";
    case Trigger::DrawFull: return "draw_full";
    case Trigger::Moved: return "moved";
    case Trigger::Blocked: return "blocked";
    }
    return "?";
}

Trigger globalTrigger(std::size_t index) {
    // Plan SS4 global order (packet P06): slot 2048 + index.
    static constexpr Trigger kOrder[kGlobalSlotCount] = {
        Trigger::Start, Trigger::WildWin, Trigger::Defeat,
        Trigger::TrainerWin, Trigger::Chosen, Trigger::Refused,
        Trigger::BattleOpen, Trigger::DrawHit, Trigger::DrawMiss,
        Trigger::DrawFull, Trigger::Moved, Trigger::Blocked};
    return kOrder[index];
}

const char* opcodeName(EventOpcode opcode) {
    switch (opcode) {
    case EventOpcode::End: return "end";
    case EventOpcode::Say: return "say";
    case EventOpcode::HintIfMissing: return "hint_if_missing";
    case EventOpcode::SetFlag: return "set";
    case EventOpcode::ClearFlag: return "clear";
    case EventOpcode::Stop: return "stop";
    case EventOpcode::Warp: return "warp";
    case EventOpcode::WarpLastHealer: return "warp last_healer";
    case EventOpcode::Heal: return "heal";
    case EventOpcode::Rest: return "rest";
    case EventOpcode::Picker: return "picker";
    case EventOpcode::PickerStarter: return "picker starter";
    case EventOpcode::PickerRegular: return "picker regular";
    case EventOpcode::Move: return "move";
    case EventOpcode::GiveLure: return "give_lure";
    case EventOpcode::GrantCompanion: return "grant_companion";
    case EventOpcode::Train: return "train";
    case EventOpcode::ClearLure: return "clear_lure";
    case EventOpcode::Plant: return "plant";
    case EventOpcode::Harvest: return "harvest";
    case EventOpcode::Heals: return "heals";
    case EventOpcode::Xp: return "xp";
    case EventOpcode::IfFlag: return "if flag";
    case EventOpcode::IfNotFlag: return "if !flag";
    case EventOpcode::IfOk: return "if ok";
    case EventOpcode::IfNotOk: return "if !ok";
    case EventOpcode::IfTrainer: return "if trainer";
    case EventOpcode::IfStage: return "if stage";
    case EventOpcode::Field: return "field";
    case EventOpcode::Shop: return "shop";
    case EventOpcode::Arena: return "arena";
    case EventOpcode::Station: return "station";
    case EventOpcode::IfStation: return "if station";
    case EventOpcode::IfAllCaptains: return "if all_captains";
    case EventOpcode::IfDefeated: return "if defeated";
    case EventOpcode::IfAllCaptainsNotDefeated: return "if all_captains_not_defeated";
    }
    return "unknown";
}

bool failAt(std::string& error, std::size_t slot, std::size_t offset,
            const std::string& message) {
    error = "slot " + std::to_string(slot) + " offset " +
            std::to_string(offset) + ": " + message;
    return false;
}

std::size_t chunkOf(uint8_t x, uint8_t y) {
    // 32 * floor(y/4) + floor(x/8); widened before any slot arithmetic.
    return static_cast<std::size_t>(y / 4) * 32u + static_cast<std::size_t>(x / 8);
}

bool payloadWidth(EventOpcode opcode, std::size_t& width) {
    switch (opcode) {
    case EventOpcode::End:
    case EventOpcode::Stop:
    case EventOpcode::Heal:
    case EventOpcode::WarpLastHealer:
    case EventOpcode::Rest:
    case EventOpcode::Picker:
    case EventOpcode::PickerStarter:
    case EventOpcode::PickerRegular:
    case EventOpcode::ClearLure:
    case EventOpcode::Heals:
    case EventOpcode::Xp:
    case EventOpcode::Say:
        width = 0; // variable: see payloadAt
        return true;
    case EventOpcode::HintIfMissing:
        width = 4; // saved byte, mask, big-endian page
        return true;
    case EventOpcode::IfFlag:
    case EventOpcode::IfNotFlag:
        width = 3; // saved byte, bit mask, skip
        return true;
    case EventOpcode::IfTrainer:
        width = 2;
        return true;
    case EventOpcode::Field:
        width = 1; // source id
        return true;
    case EventOpcode::Shop:
        width = 1; // shop id
        return true;
    case EventOpcode::Arena:
        width = 1; // arena bout id
        return true;
    case EventOpcode::Station:
        width = 1; // site id
        return true;
    case EventOpcode::IfStation:
        width = 3; // site, phase, skip
        return true;
    case EventOpcode::IfAllCaptains:
        width = 1; // skip
        return true;
    case EventOpcode::IfDefeated:
    case EventOpcode::IfAllCaptainsNotDefeated:
        width = 2; // row, skip
        return true;
    case EventOpcode::SetFlag:
    case EventOpcode::ClearFlag:
        width = 2; // saved byte, bit mask
        return true;
    case EventOpcode::GiveLure:
    case EventOpcode::GrantCompanion:
    case EventOpcode::Train:
    case EventOpcode::Plant:
    case EventOpcode::Harvest:
    case EventOpcode::IfOk:
    case EventOpcode::IfNotOk:
        width = 1;
        return true;
    case EventOpcode::Warp:
        width = 2;
        return true;
    case EventOpcode::Move:
        width = 2; // dir, steps (P13)
        return true;
    case EventOpcode::IfStage:
        width = 3;
        return true;
    }
    return false;
}

// Payload width for the instruction whose operands start at pos. Say is
// variable-width (packet P07): byte 0 of its payload is the page count, so
// the width is 1 + 2*pages; false means even that count byte is absent.
bool payloadAt(const std::vector<uint8_t>& image, std::size_t base,
               std::size_t pos, std::size_t limit, EventOpcode opcode,
               std::size_t& width) {
    if (opcode == EventOpcode::Say) {
        if (pos >= limit) {
            width = 0;
            return false;
        }
        width = 1 + 2 * static_cast<std::size_t>(image[base + pos]);
        return true;
    }
    return payloadWidth(opcode, width);
}

bool isSupportedOpcode(uint8_t raw) {
    // Retired planting commands are no longer implemented by the firmware.
    if (raw == static_cast<uint8_t>(EventOpcode::Plant) ||
        raw == static_cast<uint8_t>(EventOpcode::Harvest) ||
        raw == static_cast<uint8_t>(EventOpcode::IfStage)) return false;
    // Frozen 0..23 plus FF-1 Field=24, SS-1 Shop=25, AR-1 Arena=26 and the
    // sparse LS1/LS2 assignments 27/28, plus biug.4 guards 29/30.
    return raw <= static_cast<uint8_t>(EventOpcode::Move) ||
           raw == static_cast<uint8_t>(EventOpcode::Field) ||
           raw == static_cast<uint8_t>(EventOpcode::Shop) ||
           raw == static_cast<uint8_t>(EventOpcode::Arena) ||
           raw == static_cast<uint8_t>(EventOpcode::Station) ||
           raw == static_cast<uint8_t>(EventOpcode::IfStation) ||
           raw == static_cast<uint8_t>(EventOpcode::IfAllCaptains) ||
           raw == static_cast<uint8_t>(EventOpcode::IfDefeated) ||
           raw == static_cast<uint8_t>(EventOpcode::IfAllCaptainsNotDefeated) ||
           raw == static_cast<uint8_t>(EventOpcode::GrantCompanion) ||
           raw == static_cast<uint8_t>(EventOpcode::WarpLastHealer) ||
           raw == static_cast<uint8_t>(EventOpcode::Rest) ||
           raw == static_cast<uint8_t>(EventOpcode::HintIfMissing);
}

bool isGuard(EventOpcode opcode) {
    // Explicit guard list: contiguous IfFlag..IfTrainer plus sparse IfStation.
    // Do not extend the range contiguously to 28; ordinary opcodes 24..27
    // precede IfStation=28.
    const unsigned code = static_cast<unsigned>(opcode);
    return (code >= static_cast<unsigned>(EventOpcode::IfFlag) &&
            code <= static_cast<unsigned>(EventOpcode::IfTrainer)) ||
           opcode == EventOpcode::IfStation ||
           opcode == EventOpcode::IfAllCaptains ||
           opcode == EventOpcode::IfDefeated ||
           opcode == EventOpcode::IfAllCaptainsNotDefeated;
}

bool isTerminal(EventOpcode opcode) {
    return opcode == EventOpcode::Stop || opcode == EventOpcode::Warp ||
           opcode == EventOpcode::WarpLastHealer || opcode == EventOpcode::Picker ||
           opcode == EventOpcode::PickerStarter ||
           opcode == EventOpcode::PickerRegular ||
           opcode == EventOpcode::Train || opcode == EventOpcode::Move ||
           opcode == EventOpcode::Field || opcode == EventOpcode::Shop ||
           opcode == EventOpcode::Arena || opcode == EventOpcode::Station;
}

struct GuardInfo {
    EventOpcode kind = EventOpcode::End;
    uint8_t a = 0; // flag / trainer row / station
    uint8_t b = 0; // station phase
    uint8_t skip = 0;
    std::size_t offset = 0;
};

struct OpInfo {
    EventOpcode kind = EventOpcode::End;
    uint8_t a = 0;
    uint8_t b = 0;
    uint8_t c = 0;
    uint8_t pages = 0; // paged Say only (packet P07)
    std::size_t offset = 0;
};

struct Statement {
    bool hasGuard = false;
    GuardInfo guard;
    OpInfo op;
};

bool checkFlagOperand(std::string& error, std::size_t slot, std::size_t offset,
                      uint8_t flag, const char* what) {
    if (flag >= activeFlagCount) {
        return failAt(error, slot, offset,
                      std::string(what) + " flag bit " +
                          std::to_string(flag) +
                          " exceeds declared flag count " +
                          std::to_string(activeFlagCount));
    }
    return true;
}

// Decode one compiler-emitted (saved byte, bit mask) flag operand into the
// logical flag index the profile reasons about. The mask must select exactly
// one saved bit and the byte must stay inside the saved flag capacity, so a
// cart can never address a bit the allocation does not own; the index is then
// range-checked against the declared flag count like any other operand.
bool readFlagOperand(const std::vector<uint8_t>& image, std::size_t base,
                     std::size_t pos, std::size_t slot, std::size_t offset,
                     const char* what, uint8_t& index, std::string& error) {
    const uint8_t byteIndex = image[base + pos];
    const uint8_t mask = image[base + pos + 1];
    if (mask == 0 || (mask & static_cast<uint8_t>(mask - 1)) != 0) {
        return failAt(error, slot, offset,
                      std::string(what) + " flag mask " +
                          std::to_string(mask) +
                          " is not a single-bit saved mask");
    }
    unsigned bit = 0;
    while ((mask & (1u << bit)) == 0) ++bit;
    const unsigned decoded = static_cast<unsigned>(byteIndex) * 8u + bit;
    if (decoded >= kMaxFlags) {
        return failAt(error, slot, offset,
                      std::string(what) + " flag byte " +
                          std::to_string(byteIndex) + " exceeds the " +
                          std::to_string(kFlagBytes) +
                          "-byte saved flag capacity");
    }
    index = static_cast<uint8_t>(decoded);
    return checkFlagOperand(error, slot, offset, index, what);
}

// Decode one body in [bodyStart, bodyLimit) of a slot.  Every command
// boundary is visited, guarded or not, so an unsupported opcode behind a
// false guard is still rejected.  A guard is accepted only when its skip
// byte covers exactly one operation or the local dialogue pair below.
bool decodeBody(const std::vector<uint8_t>& image, std::size_t slot,
                std::size_t bodyStart, std::size_t bodyLimit,
                std::size_t textCount, std::vector<Statement>& statements,
                std::size_t& endOffset, std::string& error) {
    const std::size_t base = slot * kSlotSize;
    bool boundary[kSlotSize + 1] = {};
    bool hasPending = false;
    GuardInfo pending;
    std::size_t pos = bodyStart;
    statements.clear();
    while (true) {
        if (pos >= bodyLimit) {
            return failAt(error, slot, pos, "missing End terminator");
        }
        boundary[pos] = true;
        const std::size_t commandOffset = pos;
        const uint8_t raw = image[base + pos++];
        if (!isSupportedOpcode(raw)) {
            return failAt(error, slot, commandOffset,
                          "unsupported opcode " + std::to_string(raw));
        }
        const EventOpcode opcode = static_cast<EventOpcode>(raw);
        if (activeCartProfile &&
            (opcode == EventOpcode::Picker ||
             opcode == EventOpcode::PickerRegular ||
             opcode == EventOpcode::IfStation ||
             opcode == EventOpcode::ClearLure ||
             opcode == EventOpcode::Heals)) {
            return failAt(error, slot, commandOffset,
                          std::string(opcodeName(opcode)) +
                              " is disabled in the shipping cart profile "
                              "(no handler in the shipping VM)");
        }
        if (opcode == EventOpcode::End) {
            if (hasPending) {
                return failAt(error, slot, pending.offset,
                              "guard before End");
            }
            endOffset = commandOffset;
            break;
        }
        std::size_t payload = 0;
        if (!payloadAt(image, base, pos, bodyLimit, opcode, payload) ||
            payload > bodyLimit - pos) {
            return failAt(error, slot, commandOffset,
                          std::string("truncated operands for ") +
                              opcodeName(opcode));
        }
        if (isGuard(opcode)) {
            if (hasPending) {
                return failAt(error, slot, commandOffset,
                              "guard before another guard");
            }
            GuardInfo guard;
            guard.kind = opcode;
            guard.offset = commandOffset;
            guard.skip = image[base + pos + payload - 1];
            if (opcode == EventOpcode::IfFlag ||
                opcode == EventOpcode::IfNotFlag) {
                if (!readFlagOperand(image, base, pos, slot, commandOffset,
                                     opcodeName(opcode), guard.a, error)) {
                    return false;
                }
            } else if (opcode == EventOpcode::IfTrainer) {
                guard.a = image[base + pos];
            } else if (opcode == EventOpcode::IfDefeated ||
                       opcode == EventOpcode::IfAllCaptainsNotDefeated) {
                guard.a = image[base + pos];
                if (guard.a >= 128) {
                    return failAt(error, slot, commandOffset,
                                  std::string(opcodeName(opcode)) + " row " +
                                      std::to_string(guard.a) +
                                      " is at or beyond the chest base 128");
                }
            } else if (opcode == EventOpcode::IfStation) {
                guard.a = image[base + pos];
                guard.b = image[base + pos + 1];
                if (guard.a >= kMaxStationSites) {
                    return failAt(error, slot, commandOffset,
                                  "if station site " +
                                      std::to_string(guard.a) +
                                      " is outside 0.." +
                                      std::to_string(kMaxStationSites - 1));
                }
                if (guard.b > kMaxStationPhase) {
                    return failAt(error, slot, commandOffset,
                                  "if station phase " +
                                      std::to_string(guard.b) +
                                      " exceeds maximum phase " +
                                      std::to_string(kMaxStationPhase));
                }
            }
            const std::size_t nextPos = pos + payload;
            if (nextPos >= bodyLimit) {
                return failAt(error, slot, commandOffset,
                              "guard has no guarded instruction before End");
            }
            const uint8_t nextRaw = image[base + nextPos];
            if (nextRaw == static_cast<uint8_t>(EventOpcode::End)) {
                return failAt(error, slot, commandOffset, "guard before End");
            }
            if (!isSupportedOpcode(nextRaw)) {
                return failAt(error, slot, nextPos,
                              "unsupported opcode " +
                                  std::to_string(nextRaw) + " behind guard");
            }
            const EventOpcode nextOpcode = static_cast<EventOpcode>(nextRaw);
            if (nextOpcode == EventOpcode::HintIfMissing) {
                return failAt(error, slot, nextPos, "hint_if_missing cannot be guarded");
            }
            if (isGuard(nextOpcode)) {
                return failAt(error, slot, commandOffset,
                              "guard before another guard");
            }
            std::size_t nextPayload = 0;
            if (!payloadAt(image, base, nextPos + 1, bodyLimit, nextOpcode,
                           nextPayload)) {
                return failAt(error, slot, nextPos,
                              std::string("truncated operands for ") +
                                  opcodeName(nextOpcode));
            }
            const std::size_t nextLength = 1 + nextPayload;
            const auto following = nextPos + nextLength < bodyLimit ?
                static_cast<EventOpcode>(image[base + nextPos + nextLength]) : EventOpcode::End;
            const bool paired = slot < kLocalSlotCount &&
                (opcode == EventOpcode::IfFlag || opcode == EventOpcode::IfNotFlag ||
                 opcode == EventOpcode::IfOk || opcode == EventOpcode::IfNotOk) &&
                nextOpcode == EventOpcode::Say &&
                ((following == EventOpcode::Stop && guard.skip == nextLength + 1) ||
                 ((following == EventOpcode::SetFlag || following == EventOpcode::ClearFlag) &&
                  guard.skip == nextLength + 3));
            if (guard.skip != nextLength && !paired) {
                return failAt(error, slot, commandOffset,
                              "guard skip " + std::to_string(guard.skip) +
                                  " does not equal guarded instruction length " +
                                  std::to_string(nextLength) +
                                  " (guard addresses an operand or overshoots it)");
            }
            pending = guard;
            hasPending = true;
        } else {
            OpInfo op;
            op.kind = opcode;
            op.offset = commandOffset;
            switch (opcode) {
            case EventOpcode::HintIfMissing:
                if (slot >= kLocalSlotCount) {
                    return failAt(error, slot, commandOffset,
                                  "hint_if_missing requires a local event");
                }
                // Lower to the same two guarded statements as a paired Say/Stop.
                // The synthetic four-byte IfNotFlag skips one byte to reach
                // the actual command boundary at offset + 5.
                pending = GuardInfo{};
                pending.kind = EventOpcode::IfNotFlag;
                pending.offset = commandOffset;
                pending.skip = 1;
                if (!readFlagOperand(image, base, pos, slot, commandOffset,
                                     opcodeName(opcode), pending.a, error)) {
                    return false;
                }
                hasPending = true;
                op.kind = EventOpcode::Say;
                [[fallthrough]];
            case EventOpcode::Say: {
                // Paged span (packet P07): page_count then that many
                // big-endian u16 text indices. The whole span is
                // validated here -- count in 1..6 and every index in
                // range -- before the statement is recorded, so an
                // invalid span can never partially reach the queue.
                const bool hint = opcode == EventOpcode::HintIfMissing;
                op.pages = hint ? 1 : image[base + pos];
                if (op.pages < 1 || op.pages > 6) {
                    return failAt(error, slot, commandOffset,
                                  "Say page count " +
                                      std::to_string(op.pages) +
                                      " is outside 1..6");
                }
                for (std::size_t page = 0; page < op.pages; ++page) {
                    const std::size_t at = pos + (hint ? 2 : 1) + 2 * page;
                    const std::size_t textIndex =
                        (static_cast<std::size_t>(image[base + at]) << 8) |
                        image[base + at + 1];
                    if (textIndex >= textCount) {
                        return failAt(error, slot, commandOffset,
                                      "Say text index " +
                                          std::to_string(textIndex) +
                                          " exceeds generated text count " +
                                          std::to_string(textCount));
                    }
                }
                break;
            }
            case EventOpcode::SetFlag:
            case EventOpcode::ClearFlag:
                if (!readFlagOperand(image, base, pos, slot, commandOffset,
                                     opcodeName(opcode), op.a, error)) {
                    return false;
                }
                break;
            case EventOpcode::Warp:
                op.a = image[base + pos];
                op.b = image[base + pos + 1];
                break;
            case EventOpcode::Move:
                // P13: one cardinal direction (n,e,s,w -> 0..3) and 1..8
                // steps. The compiler rejects out-of-range authored values;
                // the packed stream is re-checked here so a bad cart cannot
                // start a partial walk.
                op.a = image[base + pos];
                op.b = image[base + pos + 1];
                if (op.a > 3) {
                    return failAt(error, slot, commandOffset,
                                  "move direction " + std::to_string(op.a) +
                                      " is outside 0..3 (n,e,s,w)");
                }
                if (op.b < 1 || op.b > 8) {
                    return failAt(error, slot, commandOffset,
                                  "move steps " + std::to_string(op.b) +
                                      " is outside 1..8");
                }
                break;
            case EventOpcode::Field:
                op.a = image[base + pos];
                if (op.a >= activeFieldSourceCount) {
                    return failAt(error, slot, commandOffset,
                                  "field source " + std::to_string(op.a) +
                                      " is outside packed field source count " +
                                      std::to_string(activeFieldSourceCount));
                }
                break;
            case EventOpcode::Shop:
                op.a = image[base + pos];
                if (op.a >= kMaxShops) {
                    return failAt(error, slot, commandOffset,
                                  "shop id " + std::to_string(op.a) +
                                      " is outside 0.." +
                                      std::to_string(kMaxShops - 1));
                }
                break;
            case EventOpcode::Arena:
                op.a = image[base + pos];
                if (op.a >= kMaxArenaBouts) {
                    return failAt(error, slot, commandOffset,
                                  "arena id " + std::to_string(op.a) +
                                      " is outside 0.." +
                                      std::to_string(kMaxArenaBouts - 1));
                }
                break;
            case EventOpcode::Station:
                op.a = image[base + pos];
                if (op.a >= kMaxStationSites) {
                    return failAt(error, slot, commandOffset,
                                  "station site " + std::to_string(op.a) +
                                      " is outside 0.." +
                                      std::to_string(kMaxStationSites - 1));
                }
                break;
            case EventOpcode::GrantCompanion:
                op.a = image[base + pos];
                if (!isQuestCompanion(op.a)) {
                    return failAt(error, slot, commandOffset,
                                  "grant_companion species " + std::to_string(op.a) +
                                      " is not a quest companion");
                }
                break;
            case EventOpcode::Train:
                op.a = image[base + pos];
                break;
            default:
                break;
            }
            Statement statement;
            statement.hasGuard = hasPending;
            if (hasPending) statement.guard = pending;
            statement.op = op;
            statements.push_back(statement);
            if (opcode == EventOpcode::HintIfMissing) {
                statement.op.kind = EventOpcode::Stop;
                statement.op.pages = 0;
                statements.push_back(statement);
            }
            // Model the paired command as a second statement with the same
            // predicate. Say cannot change either the flag or the grant.
            hasPending = hasPending && opcode == EventOpcode::Say &&
                         pending.skip > payload + 1;
        }
        pos += payload;
    }
    for (const Statement& statement : statements) {
        if (!statement.hasGuard) continue;
        std::size_t guardPayload = 0;
        payloadWidth(statement.guard.kind, guardPayload);
        const std::size_t target = statement.guard.offset + 1 + guardPayload +
                                   statement.guard.skip;
        if (target > endOffset || target > kSlotSize || !boundary[target]) {
            return failAt(error, slot, statement.guard.offset,
                          "guard target is not a command boundary");
        }
    }
    return true;
}

enum OkState : uint8_t { kOkUndefined = 0, kOkUnknown = 1, kOkTrue = 2, kOkFalse = 3 };

struct PathState {
    std::array<uint64_t, (kMaxFlags + 63) / 64> flagKnown{};
    std::array<uint64_t, (kMaxFlags + 63) / 64> flagValue{};
    uint64_t trainerKnown = 0;
    uint64_t trainerValue = 0;
    uint64_t stationKnown = 0;
    uint64_t stationValue = 0;
    // biug.4 atoms: defeated rows 0..127 as two words, plus the derived
    // all-captains predicate as a single atom.
    uint64_t defeatedKnownLo = 0, defeatedKnownHi = 0;
    uint64_t defeatedValueLo = 0, defeatedValueHi = 0;
    bool allCaptainsKnown = false;
    bool allCaptainsValue = false;
    uint8_t ok = kOkUndefined;
    uint8_t queue = 0;
    bool multiPage = false;
    uint8_t grants = 0; // companion|heals|xp
    bool operator<(const PathState& other) const {
        return std::tie(flagKnown, flagValue, trainerKnown, trainerValue,
                        stationKnown, stationValue,
                        defeatedKnownLo, defeatedKnownHi,
                        defeatedValueLo, defeatedValueHi,
                        allCaptainsKnown, allCaptainsValue,
                        ok, queue, multiPage, grants) <
               std::tie(other.flagKnown, other.flagValue, other.trainerKnown,
                        other.trainerValue,
                        other.stationKnown, other.stationValue,
                        other.defeatedKnownLo, other.defeatedKnownHi,
                        other.defeatedValueLo, other.defeatedValueHi,
                        other.allCaptainsKnown, other.allCaptainsValue,
                        other.ok, other.queue, other.multiPage, other.grants);
    }
};

bool validateStatements(std::size_t slot, Trigger trigger,
                        const std::vector<Statement>& statements,
                        std::string& error) {
    // Static pass: legality matrix through guards (design SS6) plus the
    // unconditional-terminal rule, in source order.
    bool afterUnconditionalTerminal = false;
    const char* terminalName = "";
    for (const Statement& statement : statements) {
        const std::size_t statementOffset =
            statement.hasGuard ? statement.guard.offset : statement.op.offset;
        if (afterUnconditionalTerminal) {
            return failAt(error, slot, statementOffset,
                          std::string(opcodeName(statement.op.kind)) +
                              " follows an unconditional " + terminalName +
                              " terminal effect");
        }
        const bool battleHook = trigger == Trigger::BattleOpen ||
                                trigger == Trigger::DrawHit ||
                                trigger == Trigger::DrawMiss ||
                                trigger == Trigger::DrawFull;
        if (statement.hasGuard) {
            const GuardInfo& guard = statement.guard;
            if (guard.kind == EventOpcode::IfStation &&
                trigger != Trigger::Face) {
                return failAt(error, slot, guard.offset,
                              std::string("if station is only legal in on face, not on ") +
                                  triggerName(trigger));
            }
            if (guard.kind == EventOpcode::IfDefeated &&
                trigger != Trigger::Face && trigger != Trigger::Stand) {
                return failAt(error, slot, guard.offset,
                              "if defeated requires a local face or stand event");
            }
            if ((guard.kind == EventOpcode::IfAllCaptains ||
                 guard.kind == EventOpcode::IfAllCaptainsNotDefeated) &&
                trigger != Trigger::Face) {
                return failAt(error, slot, guard.offset,
                              std::string(opcodeName(guard.kind)) +
                                  " is only legal in on face, not on " +
                                  triggerName(trigger));
            }
            if (guard.kind == EventOpcode::IfTrainer &&
                trigger != Trigger::TrainerWin) {
                return failAt(error, slot, guard.offset,
                              std::string("if trainer is only legal in on trainer_win, not on ") +
                                  triggerName(trigger));
            }
            if (battleHook && (guard.kind == EventOpcode::IfTrainer ||
                               guard.kind == EventOpcode::IfAllCaptains ||
                               guard.kind == EventOpcode::IfAllCaptainsNotDefeated ||
                               guard.kind == EventOpcode::IfDefeated ||
                               guard.kind == EventOpcode::IfOk ||
                               guard.kind == EventOpcode::IfNotOk)) {
                return failAt(error, slot, guard.offset,
                              std::string(opcodeName(guard.kind)) +
                                  " is not legal in battle text on " +
                                  triggerName(trigger));
            }
        }
        const OpInfo& op = statement.op;
        auto illegal = [&](const char* expected) {
            return failAt(error, slot, op.offset,
                          std::string(opcodeName(op.kind)) +
                              " is only legal " + expected +
                              ", not on " + triggerName(trigger));
        };
        if (battleHook && op.kind != EventOpcode::Say &&
            op.kind != EventOpcode::SetFlag &&
            op.kind != EventOpcode::ClearFlag &&
            op.kind != EventOpcode::Stop) {
            return failAt(error, slot, op.offset,
                          std::string(opcodeName(op.kind)) +
                              " is not legal in battle text (say/set/clear/stop only) on " +
                              triggerName(trigger));
        }
        switch (op.kind) {
        case EventOpcode::Heals:
        case EventOpcode::Xp:
            if (trigger != Trigger::WildWin) return illegal("in on wild_win");
            break;
        case EventOpcode::Picker:
        case EventOpcode::PickerStarter:
        case EventOpcode::PickerRegular:
            if (trigger != Trigger::Face) return illegal("in on face");
            break;
        case EventOpcode::GiveLure:
        case EventOpcode::GrantCompanion:
            if (trigger != Trigger::Face) return illegal("in on face");
            break;
        case EventOpcode::Field:
            if (trigger != Trigger::Face && trigger != Trigger::Stand) {
                return illegal("in on face or on stand");
            }
            break;
        case EventOpcode::Shop:
            if (trigger != Trigger::Face && trigger != Trigger::Stand) {
                return illegal("in on face or on stand");
            }
            break;
        case EventOpcode::Arena:
            if (trigger != Trigger::Face && trigger != Trigger::Stand) {
                return illegal("in on face or on stand");
            }
            break;
        case EventOpcode::Station:
            if (trigger != Trigger::Face) return illegal("in on face");
            break;
        case EventOpcode::Train:
            if (trigger != Trigger::Face && trigger != Trigger::Stand) {
                return illegal("in on face or on stand");
            }
            break;
        case EventOpcode::Warp:
            if (trigger != Trigger::Face && trigger != Trigger::Stand &&
                trigger != Trigger::Defeat) {
                return illegal("in on face, on stand or on defeat");
            }
            break;
        case EventOpcode::WarpLastHealer:
            if (trigger != Trigger::Defeat) return illegal("in on defeat");
            break;
        case EventOpcode::Rest:
            if (trigger != Trigger::Face && trigger != Trigger::Stand) {
                return illegal("in on face or on stand");
            }
            break;
        default:
            break;
        }
        if (!statement.hasGuard && isTerminal(op.kind)) {
            afterUnconditionalTerminal = true;
            terminalName = opcodeName(op.kind);
        }
    }

    // Path-sensitive pass (design SS4.3): correlated guards, ok
    // availability, the six-message queue, repeated grants and
    // picker after text and invalid trainer greetings.
    std::vector<uint8_t> trainerRows;
    std::vector<std::pair<uint8_t, uint8_t>> stationPairs;
    for (const Statement& statement : statements) {
        if (!statement.hasGuard) continue;
        const GuardInfo& guard = statement.guard;
        if (guard.kind == EventOpcode::IfTrainer &&
            std::find(trainerRows.begin(), trainerRows.end(), guard.a) ==
                trainerRows.end()) {
            trainerRows.push_back(guard.a);
        }
        if (guard.kind == EventOpcode::IfStation) {
            const std::pair<uint8_t, uint8_t> pair(guard.a, guard.b);
            if (std::find(stationPairs.begin(), stationPairs.end(), pair) ==
                stationPairs.end()) {
                stationPairs.push_back(pair);
            }
        }
    }
    auto atomIndex = [](const auto& values, const auto& needle) {
        return static_cast<std::size_t>(
            std::find(values.begin(), values.end(), needle) - values.begin());
    };

    std::set<PathState> states;
    states.insert(PathState());
    for (const Statement& statement : statements) {
        std::set<PathState> next;
        for (const PathState& state : states) {
            std::vector<std::pair<PathState, bool>> outcomes;
            if (!statement.hasGuard) {
                outcomes.push_back({state, true});
            } else {
                const GuardInfo& guard = statement.guard;
                const uint64_t bit = 1ULL << (guard.a % 64);
                switch (guard.kind) {
                case EventOpcode::IfFlag:
                case EventOpcode::IfNotFlag: {
                    const bool known =
                        (state.flagKnown[guard.a / 64] & bit) != 0;
                    const bool value =
                        (state.flagValue[guard.a / 64] & bit) != 0;
                    if (known) {
                        outcomes.push_back(
                            {state, guard.kind == EventOpcode::IfFlag ? value : !value});
                    } else {
                        PathState whenTrue = state;
                        whenTrue.flagKnown[guard.a / 64] |= bit;
                        whenTrue.flagValue[guard.a / 64] |= bit;
                        PathState whenFalse = state;
                        whenFalse.flagKnown[guard.a / 64] |= bit;
                        whenFalse.flagValue[guard.a / 64] &= ~bit;
                        if (guard.kind == EventOpcode::IfFlag) {
                            outcomes.push_back({whenTrue, true});
                            outcomes.push_back({whenFalse, false});
                        } else {
                            outcomes.push_back({whenTrue, false});
                            outcomes.push_back({whenFalse, true});
                        }
                    }
                    break;
                }
                case EventOpcode::IfOk:
                case EventOpcode::IfNotOk: {
                    const bool wantTrue =
                        guard.kind == EventOpcode::IfOk;
                    if (state.ok == kOkUndefined) {
                        return failAt(error, slot, guard.offset,
                                      std::string(opcodeName(guard.kind)) +
                                          " has no result on this path: ok needs a preceding lure or companion grant");
                    }
                    if (state.ok == kOkTrue) {
                        outcomes.push_back({state, wantTrue});
                    } else if (state.ok == kOkFalse) {
                        outcomes.push_back({state, !wantTrue});
                    } else {
                        PathState whenTrue = state;
                        whenTrue.ok = kOkTrue;
                        PathState whenFalse = state;
                        whenFalse.ok = kOkFalse;
                        if (wantTrue) {
                            outcomes.push_back({whenTrue, true});
                            outcomes.push_back({whenFalse, false});
                        } else {
                            outcomes.push_back({whenTrue, false});
                            outcomes.push_back({whenFalse, true});
                        }
                    }
                    break;
                }
                case EventOpcode::IfAllCaptains: {
                    if (state.allCaptainsKnown) {
                        outcomes.push_back({state, state.allCaptainsValue});
                    } else {
                        PathState whenTrue = state;
                        whenTrue.allCaptainsKnown = true;
                        whenTrue.allCaptainsValue = true;
                        PathState whenFalse = state;
                        whenFalse.allCaptainsKnown = true;
                        whenFalse.allCaptainsValue = false;
                        outcomes.push_back({whenTrue, true});
                        outcomes.push_back({whenFalse, false});
                    }
                    break;
                }
                case EventOpcode::IfAllCaptainsNotDefeated: {
                    // all-captains AND NOT defeated(row): definite false
                    // when the row is known defeated; true branch pins
                    // row-known-not-defeated. Anything else branches.
                    const uint64_t rowBit = 1ULL << (guard.a % 64);
                    const uint64_t knownWord =
                        guard.a < 64 ? state.defeatedKnownLo : state.defeatedKnownHi;
                    const uint64_t valueWord =
                        guard.a < 64 ? state.defeatedValueLo : state.defeatedValueHi;
                    const bool known = (knownWord & rowBit) != 0;
                    const bool defeated = known && (valueWord & rowBit) != 0;
                    if (defeated) {
                        outcomes.push_back({state, false});
                    } else if (known && state.allCaptainsKnown) {
                        outcomes.push_back({state, state.allCaptainsValue});
                    } else {
                        PathState whenTrue = state;
                        if (guard.a < 64) {
                            whenTrue.defeatedKnownLo |= rowBit;
                            whenTrue.defeatedValueLo &= ~rowBit;
                        } else {
                            whenTrue.defeatedKnownHi |= rowBit;
                            whenTrue.defeatedValueHi &= ~rowBit;
                        }
                        whenTrue.allCaptainsKnown = true;
                        whenTrue.allCaptainsValue = true;
                        outcomes.push_back({whenTrue, true});
                        outcomes.push_back({state, false});
                    }
                    break;
                }
                case EventOpcode::IfDefeated: {
                    const uint64_t rowBit = 1ULL << (guard.a % 64);
                    const uint64_t knownWord =
                        guard.a < 64 ? state.defeatedKnownLo : state.defeatedKnownHi;
                    const bool known = (knownWord & rowBit) != 0;
                    const uint64_t valueWord =
                        guard.a < 64 ? state.defeatedValueLo : state.defeatedValueHi;
                    if (known) {
                        outcomes.push_back({state, (valueWord & rowBit) != 0});
                    } else {
                        PathState whenTrue = state;
                        if (guard.a < 64) {
                            whenTrue.defeatedKnownLo |= rowBit;
                            whenTrue.defeatedValueLo |= rowBit;
                        } else {
                            whenTrue.defeatedKnownHi |= rowBit;
                            whenTrue.defeatedValueHi |= rowBit;
                        }
                        PathState whenFalse = state;
                        if (guard.a < 64) {
                            whenFalse.defeatedKnownLo |= rowBit;
                            whenFalse.defeatedValueLo &= ~rowBit;
                        } else {
                            whenFalse.defeatedKnownHi |= rowBit;
                            whenFalse.defeatedValueHi &= ~rowBit;
                        }
                        outcomes.push_back({whenTrue, true});
                        outcomes.push_back({whenFalse, false});
                    }
                    break;
                }
                case EventOpcode::IfStation: {
                    const std::pair<uint8_t, uint8_t> pair(guard.a, guard.b);
                    const std::size_t index = atomIndex(stationPairs, pair);
                    const uint64_t stationBit = 1ULL << index;
                    if ((state.stationKnown & stationBit) != 0) {
                        outcomes.push_back(
                            {state, (state.stationValue & stationBit) != 0});
                    } else {
                        PathState whenTrue = state;
                        whenTrue.stationKnown |= stationBit;
                        whenTrue.stationValue |= stationBit;
                        for (std::size_t other = 0;
                             other < stationPairs.size(); ++other) {
                            if (other == index ||
                                stationPairs[other].first != guard.a) {
                                continue;
                            }
                            const uint64_t otherBit = 1ULL << other;
                            whenTrue.stationKnown |= otherBit;
                            whenTrue.stationValue &= ~otherBit;
                        }
                        PathState whenFalse = state;
                        whenFalse.stationKnown |= stationBit;
                        whenFalse.stationValue &= ~stationBit;
                        outcomes.push_back({whenTrue, true});
                        outcomes.push_back({whenFalse, false});
                    }
                    break;
                }
                case EventOpcode::IfTrainer: {
                    const std::size_t index = atomIndex(trainerRows, guard.a);
                    const uint64_t rowBit = 1ULL << index;
                    if ((state.trainerKnown & rowBit) != 0) {
                        outcomes.push_back(
                            {state, (state.trainerValue & rowBit) != 0});
                    } else {
                        PathState whenTrue = state;
                        whenTrue.trainerKnown |= rowBit;
                        whenTrue.trainerValue |= rowBit;
                        for (std::size_t other = 0; other < trainerRows.size();
                             ++other) {
                            if (other == index) continue;
                            const uint64_t otherBit = 1ULL << other;
                            whenTrue.trainerKnown |= otherBit;
                            whenTrue.trainerValue &= ~otherBit;
                        }
                        PathState whenFalse = state;
                        whenFalse.trainerKnown |= rowBit;
                        whenFalse.trainerValue &= ~rowBit;
                        outcomes.push_back({whenTrue, true});
                        outcomes.push_back({whenFalse, false});
                    }
                    break;
                }
                default:
                    outcomes.push_back({state, true});
                    break;
                }
            }
            for (const auto& outcome : outcomes) {
                PathState advanced = outcome.first;
                if (!outcome.second) {
                    next.insert(advanced);
                    continue;
                }
                const OpInfo& op = statement.op;
                auto noteGrant = [&](uint8_t grantBit) {
                    if (advanced.grants & grantBit) {
                        failAt(error, slot, op.offset,
                               std::string(opcodeName(op.kind)) +
                                   " duplicates an earlier grant of the same kind along this path");
                        return false;
                    }
                    advanced.grants |= grantBit;
                    return true;
                };
                bool terminal = false;
                switch (op.kind) {
                case EventOpcode::Say:
                    advanced.multiPage |= op.pages > 1;
                    advanced.queue += op.pages;
                    if (advanced.queue > kTextQueueCapacity) {
                        return failAt(error, slot, op.offset,
                                      "say queues a seventh page on this path");
                    }
                    break;
                case EventOpcode::SetFlag:
                    advanced.flagKnown[op.a / 64] |= 1ULL << (op.a % 64);
                    advanced.flagValue[op.a / 64] |= 1ULL << (op.a % 64);
                    break;
                case EventOpcode::ClearFlag:
                    advanced.flagKnown[op.a / 64] |= 1ULL << (op.a % 64);
                    advanced.flagValue[op.a / 64] &= ~(1ULL << (op.a % 64));
                    break;
                case EventOpcode::Train:
                    if (advanced.multiPage || advanced.queue > 2)
                        return failAt(error, slot, op.offset,
                                      "train requires single-page greeting and optional reply");
                    terminal = true;
                    break;
                case EventOpcode::Picker:
                case EventOpcode::PickerStarter:
                case EventOpcode::PickerRegular:
                case EventOpcode::Field:
                case EventOpcode::Shop:
                case EventOpcode::Arena:
                case EventOpcode::Station:
                    if (advanced.queue > 0) {
                        return failAt(error, slot, op.offset,
                                      std::string(opcodeName(op.kind)) +
                                          " after a queued message is illegal");
                    }
                    terminal = true;
                    break;
                case EventOpcode::GrantCompanion:
                    if (!noteGrant(0x01)) return false;
                    [[fallthrough]];
                case EventOpcode::GiveLure:
                    // A full stack, full store or blocked journal can refuse
                    // the grant, so a following `if !ok` is a live path.
                    advanced.ok = kOkUnknown;
                    break;
                case EventOpcode::Heals:
                    if (!noteGrant(0x02)) return false;
                    break;
                case EventOpcode::Xp:
                    if (!noteGrant(0x04)) return false;
                    break;
                case EventOpcode::Stop:
                    terminal = true;
                    break;
                case EventOpcode::Warp:
                case EventOpcode::WarpLastHealer:
                case EventOpcode::Move:
                    terminal = true;
                    break;
                default:
                    break;
                }
                if (!terminal) next.insert(advanced);
            }
        }
        if (next.size() > kMaxPathStates) {
            const std::size_t offset =
                statement.hasGuard ? statement.guard.offset : statement.op.offset;
            return failAt(error, slot, offset,
                          "handler path validation exceeded the state bound");
        }
        states = next;
        if (states.empty()) break;
    }
    return true;
}

bool validateText(const std::vector<uint8_t>& text, std::size_t& textCount,
                  std::string& error) {
    if (text.size() < 2) {
        error = "text.bin is missing its little-endian string count";
        return false;
    }
    textCount = static_cast<std::size_t>(text[0]) |
                (static_cast<std::size_t>(text[1]) << 8);
    if (textCount > kMaxTextPages) {
        error = "text.bin declares " + std::to_string(textCount) +
                " pages; maximum " + std::to_string(kMaxTextPages);
        return false;
    }
    const std::size_t blobStart = 2 + textCount * 2;
    if (text.size() < blobStart) {
        error = "text.bin is truncated before its string offsets";
        return false;
    }
    std::size_t cursor = 0;
    for (std::size_t index = 0; index < textCount; ++index) {
        const std::size_t at = 2 + index * 2;
        const std::size_t offset = static_cast<std::size_t>(text[at]) |
                                   (static_cast<std::size_t>(text[at + 1]) << 8);
        if (offset != cursor) {
            error = "text.bin string " + std::to_string(index) + " offset " +
                    std::to_string(offset) +
                    " does not follow the previous string at " +
                    std::to_string(cursor);
            return false;
        }
        const std::size_t lengthAddress = blobStart + offset;
        if (lengthAddress + 2 > text.size()) {
            error = "text.bin string " + std::to_string(index) +
                    " has a truncated length";
            return false;
        }
        const std::size_t length =
            static_cast<std::size_t>(text[lengthAddress]) |
            (static_cast<std::size_t>(text[lengthAddress + 1]) << 8);
        if (length == 0 || length > kTextPageBytes) {
            error = "text.bin string " + std::to_string(index) +
                    " has an invalid length " + std::to_string(length) +
                    " (must be 1.." + std::to_string(kTextPageBytes) + ")";
            return false;
        }
        if (lengthAddress + 2 + kTextPageBytes > text.size()) {
            error = "text.bin string " + std::to_string(index) +
                    " has a truncated page";
            return false;
        }
        for (std::size_t i = 0; i < length; ++i) {
            const uint8_t byte = text[lengthAddress + 2 + i];
            if (byte < 0x20 || byte > 0x7e) {
                error = "text.bin string " + std::to_string(index) +
                        " has an unrenderable byte " + std::to_string(byte);
                return false;
            }
        }
        // Unused page bytes are space padding so a fixed-stride read renders
        // blank glyph cells exactly like the variable-length page did.
        for (std::size_t i = length; i < kTextPageBytes; ++i) {
            if (text[lengthAddress + 2 + i] != ' ') {
                error = "text.bin string " + std::to_string(index) +
                        " has non-space page padding at byte " +
                        std::to_string(i);
                return false;
            }
        }
        cursor += 2 + kTextPageBytes;
    }
    if (blobStart + cursor != text.size()) {
        error = "text.bin has trailing bytes after its string blob";
        return false;
    }
    return true;
}

bool validateLocalSlot(const std::vector<uint8_t>& image, std::size_t slot,
                       std::size_t textCount, std::string& error) {
    const std::size_t base = slot * kSlotSize;
    std::size_t pos = 0;
    std::array<bool, kSlotSize> standHeaders{};
    bool havePrevious = false;
    uint8_t previousTag = 0;
    uint8_t previousY = 0;
    uint8_t previousX = 0;
    while (true) {
        if (pos >= kSlotSize) {
            return failAt(error, slot, kSlotSize,
                          "missing local list terminator");
        }
        if (image[base + pos] == 0) {
            for (std::size_t i = pos + 1; i < kSlotSize; ++i) {
                if (image[base + i] != 0) {
                    return failAt(error, slot, i,
                                  "nonzero padding after local list terminator");
                }
            }
            return true;
        }
        const std::size_t recordOffset = pos;
        if (recordOffset + 4 > kSlotSize) {
            return failAt(error, slot, recordOffset,
                          "truncated local record header");
        }
        const uint8_t rawTag = image[base + pos];
        const uint8_t tag = rawTag == 3 ? 2 : rawTag;
        const uint8_t x = image[base + pos + 1];
        const uint8_t y = image[base + pos + 2];
        const uint8_t length = image[base + pos + 3];
        if (tag != 1 && tag != 2) {
            return failAt(error, slot, recordOffset,
                          "invalid handler kind " + std::to_string(tag) +
                              " in local record (want 1 stand, 2 face or 3 shared face)");
        }
        if (havePrevious) {
            const bool equal = previousTag == tag && previousY == y &&
                               previousX == x;
            const bool less = std::tie(previousTag, previousY, previousX) <
                              std::tie(tag, y, x);
            if (equal) {
                return failAt(error, slot, recordOffset,
                              "duplicate local handler record for the same kind and target");
            }
            if (!less) {
                return failAt(error, slot, recordOffset,
                              "local records are not in canonical stand, face, y, x order");
            }
        }
        const Trigger trigger = tag == 1 ? Trigger::Stand : Trigger::Face;
        if (trigger == Trigger::Stand) {
            if (chunkOf(x, y) != slot) {
                return failAt(error, slot, recordOffset,
                              "stand target (" + std::to_string(x) + "," +
                                  std::to_string(y) +
                                  ") belongs to chunk " +
                                  std::to_string(chunkOf(x, y)) +
                                  ", not this slot");
            }
        } else {
            bool addressable = false;
            if (x > 0) addressable = addressable || chunkOf(x - 1, y) == slot;
            if (x < 255) addressable = addressable || chunkOf(x + 1, y) == slot;
            if (y > 0) addressable = addressable || chunkOf(x, y - 1) == slot;
            if (y < 255) addressable = addressable || chunkOf(x, y + 1) == slot;
            if (!addressable) {
                return failAt(error, slot, recordOffset,
                              "face target (" + std::to_string(x) + "," +
                                  std::to_string(y) +
                                  ") cannot be addressed from this slot");
            }
        }
        if (length == 0) {
            return failAt(error, slot, recordOffset,
                          "local record body length 0 (mid-record length)");
        }
        if (length > kSlotSize - (recordOffset + 4)) {
            return failAt(error, slot, recordOffset,
                          "local record body length " + std::to_string(length) +
                              " exceeds the slot (mid-record length)");
        }
        // A shared face uses one byte counting back to a stand header.
        // Require a real record boundary and recheck the body as a face.
        std::size_t source = recordOffset;
        if (rawTag == 3) {
            const std::size_t back = image[base + recordOffset + 4];
            if (length != 1 || back > recordOffset ||
                !standHeaders[recordOffset - back] ||
                image[base + recordOffset - back + 1] != x ||
                image[base + recordOffset - back + 2] != y) {
                return failAt(error, slot, recordOffset,
                              "invalid stand reference in shared face");
            }
            source -= back;
        }
        const std::size_t bodyStart = source + 4;
        const std::size_t bodyEnd = bodyStart + image[base + source + 3];
        std::vector<Statement> statements;
        std::size_t endOffset = 0;
        if (!decodeBody(image, slot, bodyStart, bodyEnd, textCount, statements,
                        endOffset, error)) {
            return false;
        }
        if (endOffset != bodyEnd - 1) {
            return failAt(error, slot, endOffset,
                          "End does not terminate the local record body of length " +
                              std::to_string(length));
        }
        if (statements.empty()) {
            return failAt(error, slot, bodyStart,
                          "empty handler body in local record");
        }
        if (!validateStatements(slot, trigger, statements, error)) return false;
        standHeaders[recordOffset] = tag == 1;
        previousTag = tag;
        previousY = y;
        previousX = x;
        havePrevious = true;
        pos = recordOffset + 4 + length;
    }
}

bool validateGlobalSlot(const std::vector<uint8_t>& image, std::size_t slot,
                        std::size_t textCount, std::string& error) {
    const std::size_t index = slot - kGlobalSlotBase;
    const Trigger trigger = globalTrigger(index);
    std::vector<Statement> statements;
    std::size_t endOffset = 0;
    if (!decodeBody(image, slot, 0, kSlotSize, textCount, statements,
                    endOffset, error)) {
        return false;
    }
    if (statements.empty()) {
        return failAt(error, slot, 0,
                      std::string("missing global handler 'on ") +
                          triggerName(trigger) + "' in global slot");
    }
    const bool battleHook = trigger == Trigger::BattleOpen ||
                            trigger == Trigger::DrawHit ||
                            trigger == Trigger::DrawMiss ||
                            trigger == Trigger::DrawFull;
    if (battleHook && endOffset + 1 > kMaxBattleBodyBytes) {
        return failAt(error, slot, endOffset,
                      "battle text body length " +
                          std::to_string(endOffset + 1) +
                          " exceeds the " +
                          std::to_string(kMaxBattleBodyBytes) +
                          "-byte bound (including End)");
    }
    const std::size_t base = slot * kSlotSize;
    for (std::size_t i = endOffset + 1; i < kSlotSize; ++i) {
        if (image[base + i] != 0) {
            return failAt(error, slot, i,
                          "nonzero padding after global End");
        }
    }
    return validateStatements(slot, trigger, statements, error);
}

bool validateWorldScriptProfile(const std::vector<uint8_t>& image,
                                const std::vector<uint8_t>& text,
                                std::string& error,
                                std::size_t flagCount = kFlagCount,
                                std::size_t fieldSourceCount = kMaxFieldSources,
                                bool cartProfile = false) {
    if (flagCount == 0 || flagCount > kMaxFlags) {
        error = "declared flag count " + std::to_string(flagCount) +
                " is outside 1.." + std::to_string(kMaxFlags);
        return false;
    }
    if (fieldSourceCount > kMaxFieldSources) {
        error = "declared field source count " +
                std::to_string(fieldSourceCount) + " is outside 0.." +
                std::to_string(kMaxFieldSources);
        return false;
    }
    activeFlagCount = flagCount;
    activeFieldSourceCount = fieldSourceCount;
    activeCartProfile = cartProfile;
    if (image.size() != kSlotCount * kSlotSize) {
        if (image.size() < kSlotCount * kSlotSize) {
            const std::size_t slot = image.size() / kSlotSize;
            const std::size_t offset = image.size() % kSlotSize;
            return failAt(error, slot, offset,
                          "scripts.bin has " + std::to_string(image.size()) +
                              " bytes; expected exactly " +
                              std::to_string(kSlotCount * kSlotSize) +
                              " (truncated slot)");
        }
        return failAt(error, kSlotCount, 0,
                      "scripts.bin has " + std::to_string(image.size()) +
                          " bytes; expected exactly " +
                          std::to_string(kSlotCount * kSlotSize));
    }
    std::size_t textCount = 0;
    if (!validateText(text, textCount, error)) return false;
    for (std::size_t slot = 0; slot < kLocalSlotCount; ++slot) {
        if (!validateLocalSlot(image, slot, textCount, error)) return false;
    }
    for (std::size_t index = 0; index < kGlobalSlotCount; ++index) {
        if (!validateGlobalSlot(image, kGlobalSlotBase + index, textCount,
                                error)) {
            return false;
        }
    }
    return true;
}

bool parseFlagCountHeader(const std::string& header, std::size_t& flagCount,
                          std::string& error) {
    // Generated flags.hpp is sorted by numeric id. Fixed reserved base/arena
    // holes are legal (for example 0..=8 followed by 12..=14); the active
    // validated range covers the highest allocated bit.
    std::size_t maxIndex = 0;
    bool haveId = false;
    bool found = false;
    std::size_t position = 0;
    while (position < header.size()) {
        const std::size_t end = header.find('\n', position);
        const std::string line = header.substr(
            position, end == std::string::npos ? std::string::npos : end - position);
        const std::string prefix = "uint16_t flag_";
        const std::size_t at = line.find(prefix);
        if (at != std::string::npos) {
            const std::size_t eq = line.find(" = ", at);
            const std::size_t semi = line.find(';', eq == std::string::npos ? at : eq);
            if (eq == std::string::npos || semi == std::string::npos) {
                error = "malformed flag declaration in flags.hpp";
                return false;
            }
            const std::string number = line.substr(eq + 3, semi - (eq + 3));
            char* parsedEnd = nullptr;
            const unsigned long value = std::strtoul(number.c_str(), &parsedEnd, 10);
            if (parsedEnd == number.c_str() || *parsedEnd != '\0' || value >= kMaxFlags) {
                error = "invalid flag id in flags.hpp";
                return false;
            }
            const std::size_t id = static_cast<std::size_t>(value);
            if (haveId && id <= maxIndex) {
                error = "flag ids in flags.hpp must be unique and ascending (found " +
                        std::to_string(id) + " after " +
                        std::to_string(maxIndex) + ")";
                return false;
            }
            maxIndex = id;
            haveId = true;
            found = true;
        }
        if (end == std::string::npos) break;
        position = end + 1;
    }
    if (!found) {
        error = "flags.hpp declares no flags";
        return false;
    }
    flagCount = maxIndex + 1;
    return true;
}

bool parseFieldSourceCount(const std::string& descriptor,
                           std::size_t& fieldSourceCount,
                           std::string& error) {
    // Generated fieldSources.txt declares `uint8_t count[] = { N };`. Only
    // the single count byte is needed here; the packed descriptor bytes are
    // validated by the manifest/generated-libs checks.
    const std::string prefix = "uint8_t count[]";
    const std::size_t at = descriptor.find(prefix);
    if (at == std::string::npos) {
        error = "fieldSources.txt does not declare uint8_t count[]";
        return false;
    }
    const std::size_t open = descriptor.find('{', at);
    const std::size_t close = open == std::string::npos
                                  ? std::string::npos
                                  : descriptor.find('}', open);
    if (open == std::string::npos || close == std::string::npos) {
        error = "fieldSources.txt count declaration is malformed";
        return false;
    }
    const std::string body = descriptor.substr(open + 1, close - open - 1);
    const std::size_t first = body.find_first_not_of(" \t\r\n");
    const std::size_t last = body.find_last_not_of(" \t\r\n");
    if (first == std::string::npos || last == std::string::npos) {
        error = "fieldSources.txt count declaration is empty";
        return false;
    }
    const std::string number = body.substr(first, last - first + 1);
    if (number.find_first_not_of("0123456789") != std::string::npos) {
        error = "fieldSources.txt count is not a single decimal byte";
        return false;
    }
    char* parsedEnd = nullptr;
    const unsigned long value = std::strtoul(number.c_str(), &parsedEnd, 10);
    if (parsedEnd == number.c_str() || *parsedEnd != '\0' ||
        value > kMaxFieldSources) {
        error = "field source count is outside 0.." +
                std::to_string(kMaxFieldSources);
        return false;
    }
    fieldSourceCount = static_cast<std::size_t>(value);
    return true;
}

bool readImage(const std::string& path, std::vector<uint8_t>& image) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        std::cerr << "world-script-profile: cannot open " << path << '\n';
        return false;
    }
    image.assign(std::istreambuf_iterator<char>(input),
                 std::istreambuf_iterator<char>());
    return true;
}
} // namespace

#ifndef WORLD_SCRIPT_PROFILE_TEST
int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) {
        std::cerr << "usage: check-world-script-profile <scripts.bin> <text.bin> [fieldSources.txt]\n";
        return 2;
    }
    std::vector<uint8_t> image, text;
    if (!readImage(argv[1], image) || !readImage(argv[2], text)) return 2;
    std::string error;
    std::size_t flagCount = kFlagCount;
    const std::string scriptsPath = argv[1];
    const std::size_t slash = scriptsPath.find_last_of('/');
    const std::string directory =
        slash == std::string::npos ? std::string() : scriptsPath.substr(0, slash + 1);
    const std::string flagsPath = directory + "flags.hpp";
    std::string flagsHeader;
    {
        std::ifstream flagsInput(flagsPath);
        if (flagsInput) {
            flagsHeader.assign(std::istreambuf_iterator<char>(flagsInput),
                               std::istreambuf_iterator<char>());
            if (!parseFlagCountHeader(flagsHeader, flagCount, error)) {
                std::cerr << "world-script-profile: " << flagsPath << ": "
                          << error << '\n';
                return 1;
            }
        }
    }
    const std::string fieldSourcesPath =
        argc == 4 ? std::string(argv[3]) : directory + "fieldSources.txt";
    std::string fieldSourcesDescriptor;
    {
        std::ifstream fieldInput(fieldSourcesPath);
        if (!fieldInput) {
            std::cerr << "world-script-profile: cannot open " << fieldSourcesPath << '\n';
            return 2;
        }
        fieldSourcesDescriptor.assign(std::istreambuf_iterator<char>(fieldInput),
                                      std::istreambuf_iterator<char>());
    }
    std::size_t fieldSourceCount = 0;
    if (!parseFieldSourceCount(fieldSourcesDescriptor, fieldSourceCount, error)) {
        std::cerr << "world-script-profile: " << fieldSourcesPath << ": "
                  << error << '\n';
        return 1;
    }
    if (!validateWorldScriptProfile(image, text, error, flagCount,
                                    fieldSourceCount, true)) {
        std::cerr << "world-script-profile: " << error << '\n';
        return 1;
    }
    std::cout << "world-script-profile: " << kSlotCount << " slots ("
              << kLocalSlotCount << " local + " << kGlobalSlotCount
              << " global), " << flagCount
              << " flags, " << fieldSourceCount
              << " field sources, event profile valid\n";
    return 0;
}
#endif
