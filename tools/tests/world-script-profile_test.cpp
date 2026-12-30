#define WORLD_SCRIPT_PROFILE_TEST
#include "../check-world-script-profile.cpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {
using Bytes = std::vector<uint8_t>;
constexpr std::size_t kImageSize = kSlotCount * kSlotSize;

uint8_t oc(EventOpcode opcode) { return static_cast<uint8_t>(opcode); }

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "world-script-profile-test: " << message << '\n';
        std::exit(1);
    }
}

bool accepts(const Bytes& bytes, const Bytes& text = {0, 0},
             std::string* diagnostic = nullptr) {
    std::string error;
    const bool result = validateWorldScriptProfile(bytes, text, error);
    if (diagnostic) *diagnostic = error;
    return result;
}

void putBody(Bytes& image, std::size_t slot, const Bytes& body) {
    require(body.size() <= kSlotSize, "fixture exceeds one 128-byte slot");
    std::copy(body.begin(), body.end(), image.begin() + slot * kSlotSize);
}

Bytes makeRecord(uint8_t tag, uint8_t x, uint8_t y, const Bytes& body) {
    Bytes record = {tag, x, y, static_cast<uint8_t>(body.size())};
    record.insert(record.end(), body.begin(), body.end());
    return record;
}

void putLocal(Bytes& image, std::size_t slot,
              const std::vector<Bytes>& records) {
    Bytes bytes;
    for (const Bytes& record : records) {
        bytes.insert(bytes.end(), record.begin(), record.end());
    }
    bytes.push_back(0); // local-list terminator; slot is otherwise zero
    putBody(image, slot, bytes);
}

// Every global slot holds a context-free Stop body (legal in world and
// battle text hooks alike), so a test can mutate one slot (or add local
// records) against an otherwise valid image.
Bytes templateImage() {
    Bytes image(kImageSize, 0);
    for (std::size_t i = 0; i < kGlobalSlotCount; ++i) {
        putBody(image, kGlobalSlotBase + i,
                {oc(EventOpcode::Stop), oc(EventOpcode::End)});
    }
    return image;
}

Bytes sayBody(uint16_t index) {
    // One-page paged say (packet P07): Say, page_count=1, BE-u16 index, End.
    return {oc(EventOpcode::Say), 1, static_cast<uint8_t>(index >> 8),
            static_cast<uint8_t>(index), oc(EventOpcode::End)};
}

Bytes makeTextTable(std::size_t count) {
    // Minimal valid text.bin framing: u16LE count, count u16LE offsets,
    // then fixed 36-byte pages with u16LE length prefix (one visible byte).
    Bytes text = {static_cast<uint8_t>(count & 0xFF),
                  static_cast<uint8_t>((count >> 8) & 0xFF)};
    const std::size_t pageSize = 2 + kTextPageBytes;
    for (std::size_t i = 0; i < count; ++i) {
        const std::size_t offset = i * pageSize;
        text.push_back(static_cast<uint8_t>(offset & 0xFF));
        text.push_back(static_cast<uint8_t>((offset >> 8) & 0xFF));
    }
    for (std::size_t i = 0; i < count; ++i) {
        text.push_back(1);
        text.push_back(0);
        text.push_back('A');
        text.insert(text.end(), kTextPageBytes - 1, ' ');
    }
    return text;
}

void rejectsAt(const Bytes& image, const Bytes& text, std::size_t slot,
               std::size_t offset, const std::string& needle) {
    std::string diagnostic;
    require(!accepts(image, text, &diagnostic),
            "invalid event image accepted");
    const std::string prefix = "slot " + std::to_string(slot) + " offset " +
                               std::to_string(offset);
    require(diagnostic.find(prefix) != std::string::npos,
            "rejection diagnostic lacks slot/offset");
    if (diagnostic.find(needle) == std::string::npos)
        std::cerr << "  mismatch: want " << needle << " got " << diagnostic << '\n';
    require(diagnostic.find(needle) != std::string::npos,
            "rejection diagnostic mismatch");
    std::cout << "  rejects: " << diagnostic << '\n';
}
} // namespace

int main() {
    Bytes oneText = {1, 0, 0, 0, 2, 0, 'H', 'i'};
    oneText.insert(oneText.end(), 34, ' ');
    const Bytes healEnd = {oc(EventOpcode::Heal), oc(EventOpcode::End)};

    // Genuine-profile shapes: the design SS5.2 golden vectors.
    {
        Bytes image = templateImage();
        require(accepts(image), "template globals rejected");
        const Bytes guideBody = sayBody(0);
        const Bytes guide = makeRecord(2, 16, 4, guideBody);
        // Guide appears in chunks 2, 33 and 34, never diagonally in 1.
        for (std::size_t slot : {2, 33, 34}) {
            Bytes withGuide = templateImage();
            putLocal(withGuide, slot, {guide});
            require(accepts(withGuide, oneText),
                    "guide record rejected in an addressing chunk");
        }
        Bytes slot33 = templateImage();
        putLocal(slot33, 33, {guide});
        const Bytes prefix(slot33.begin() + 33 * kSlotSize,
                           slot33.begin() + 33 * kSlotSize + 9);
        require(prefix == Bytes({0x02, 0x10, 0x04, 0x05, 0x01, 0x01, 0x00,
                                 0x00, 0x00}),
                "guide golden-vector prefix mismatch");
        Bytes diagonal = templateImage();
        putLocal(diagonal, 1, {guide});
        rejectsAt(diagonal, oneText, 1, 0, "cannot be addressed");
    }
    {
        Bytes image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, 1, oc(EventOpcode::Stop),
                 oc(EventOpcode::Heal), oc(EventOpcode::End)});
        require(accepts(image), "guarded-stop golden vector rejected");
    }

    // Fail first on a guard addressing an operand (also: overshoot, a
    // guard before a guard, and a guard before End).
    {
        Bytes image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, 2, oc(EventOpcode::Say), 1, 0,
                 0, oc(EventOpcode::End)});
        rejectsAt(image, oneText, 2048, 0, "guard addresses an operand");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, 6, oc(EventOpcode::Say), 1, 0,
                 0, oc(EventOpcode::End)});
        rejectsAt(image, oneText, 2048, 0, "guard addresses an operand");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, 1, oc(EventOpcode::IfStation), 0,
                 1, 3, oc(EventOpcode::Heal), oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "guard before another guard");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, 1, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "guard before End");
    }

    {
        Bytes image = templateImage();
        putBody(image, 2050, {oc(EventOpcode::Heal), oc(EventOpcode::WarpLastHealer), oc(EventOpcode::End)});
        require(accepts(image), "defeat return rejected");
        putBody(image, 2048, {oc(EventOpcode::WarpLastHealer), oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "on defeat");
        putBody(image, 2048, {oc(EventOpcode::Rest), oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "on face or on stand");
    }

    // HintIfMissing is a single local instruction with two correlated effects.
    {
        static_assert(static_cast<uint8_t>(EventOpcode::HintIfMissing) == 35);
        auto local = [](const Bytes& body, uint8_t tag = 2) {
            Bytes image = templateImage();
            putLocal(image, 0, {makeRecord(tag, 2, 2, body)});
            return image;
        };
        const Bytes hint = {35, 0, 1, 0, 0};
        require(accepts(local({35, 0, 1, 0, 0, 0}, 1), oneText), "stand hint rejected");
        std::string error;
        require(validateWorldScriptProfile(local({35, 29, 128, 5, 255, 0}),
                    makeTextTable(1536), error, 240, kMaxFieldSources, true),
                "shipping hint at flag 239 and page 1535 rejected");
        rejectsAt(local({35, 0, 1, 0}), oneText, 0, 4, "truncated operands");
        rejectsAt(local({35, 0, 0, 0, 0, 0}), oneText, 0, 4, "single-bit");
        rejectsAt(local({35, 0, 3, 0, 0, 0}), oneText, 0, 4, "single-bit");
        rejectsAt(local({35, 0, 32, 0, 0, 0}), oneText, 0, 4, "declared flag count");
        rejectsAt(local({35, 30, 1, 0, 0, 0}), oneText, 0, 4, "saved flag capacity");
        rejectsAt(local({35, 0, 1, 1, 0, 0}), oneText, 0, 4, "text index 256");
        rejectsAt(local({oc(EventOpcode::IfFlag), 0, 1, 5, 35, 0, 1, 0, 0, 0}),
                  oneText, 0, 8, "cannot be guarded");
        for (std::size_t slot : {2048, 2054}) {
            Bytes image = templateImage();
            putBody(image, slot, {35, 0, 1, 0, 0, 0});
            rejectsAt(image, oneText, slot, 0, "requires a local event");
        }
        Bytes six = {oc(EventOpcode::Say), 6};
        six.insert(six.end(), 12, 0);
        Bytes body = hint;
        body.insert(body.end(), six.begin(), six.end());
        body.push_back(0);
        require(accepts(local(body), oneText), "stopped hint path reached the six-page tail");
        body.insert(body.end() - 1, {oc(EventOpcode::Say), 1, 0, 0});
        rejectsAt(local(body), oneText, 0, 23, "seventh page");
        body = six;
        body.insert(body.end(), hint.begin(), hint.end());
        body.push_back(0);
        rejectsAt(local(body), oneText, 0, 18, "seventh page");
        body.insert(body.begin(), {oc(EventOpcode::SetFlag), 0, 1});
        require(accepts(local(body), oneText), "known set flag queued a hint");
        body[0] = oc(EventOpcode::ClearFlag);
        rejectsAt(local(body), oneText, 0, 21, "seventh page");
    }

    // Unsupported opcode behind a false guard, and in the last global.
    {
        Bytes image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, 2, 36, 0,
                 oc(EventOpcode::Heal), oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 4, "unsupported opcode 36");
        image = templateImage();
        putBody(image, 2059, {255, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2059, 0, "unsupported opcode 255");
    }

    // Invalid handler kinds and mid-record lengths.
    {
        Bytes image = templateImage();
        putBody(image, 5, {4, 41, 1, 2, oc(EventOpcode::Heal),
                           oc(EventOpcode::End), 0});
        rejectsAt(image, {0, 0}, 5, 0, "invalid handler kind 4");
        image = templateImage();
        putBody(image, 5, {2, 41, 1, 200, oc(EventOpcode::Heal),
                           oc(EventOpcode::End), 0});
        rejectsAt(image, {0, 0}, 5, 0, "exceeds the slot");
        image = templateImage();
        putBody(image, 5, {2, 41, 1, 0, 0});
        rejectsAt(image, {0, 0}, 5, 0, "body length 0");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1, {oc(EventOpcode::Say), 1, 0, 0})});
        rejectsAt(image, oneText, 5, 8, "missing End terminator");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1, {oc(EventOpcode::Say), 1})});
        rejectsAt(image, oneText, 5, 4, "truncated operands");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Heal), oc(EventOpcode::End),
                              oc(EventOpcode::Heal), oc(EventOpcode::Heal),
                              oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 5, "End does not terminate");
        image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1, {oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "empty handler body");
    }

    // A shared local guard covers all Say pages and exactly one Stop.
    // If the guard fails, the six-page answer below must still be checked.
    {
        Bytes image = templateImage();
        Bytes body = {14, 0, 1, 5, 1, 1, 0, 0, 4, 1, 6, 0, 0, 0, 0,
                      0, 0, 0, 0, 0, 0, 0, 0, 0};
        putLocal(image, 5, {makeRecord(2, 41, 1, body)});
        require(accepts(image, oneText), "shared Say + Stop should preserve both paths");
        body[8] = oc(EventOpcode::Heal);
        putLocal(image, 5, {makeRecord(2, 41, 1, body)});
        rejectsAt(image, oneText, 5, 4, "guard skip");
        body[8] = oc(EventOpcode::Stop);
        image = templateImage();
        putBody(image, 2048, body);
        rejectsAt(image, oneText, 2048, 0, "guard skip");
    }

    // Missing terminators: a filled global slot and a record ending
    // exactly at the slot end with no local-list terminator byte.
    {
        Bytes image = templateImage();
        putBody(image, 2049, Bytes(kSlotSize, oc(EventOpcode::Heal)));
        rejectsAt(image, {0, 0}, 2049, 128, "missing End terminator");
        image = templateImage();
        Bytes body(123, oc(EventOpcode::Heal));
        body.push_back(oc(EventOpcode::End));
        // The record exactly fills the slot, so no local-list terminator
        // byte remains after it.
        image.assign(kImageSize, 0);
        for (std::size_t i = 0; i < kGlobalSlotCount; ++i) {
            putBody(image, kGlobalSlotBase + i, healEnd);
        }
        Bytes record = makeRecord(2, 41, 1, body);
        require(record.size() == kSlotSize, "full-slot record fixture size");
        putBody(image, 5, record);
        rejectsAt(image, {0, 0}, 5, 128, "missing local list terminator");
    }

    // Bits 63, 127 and 239 must not alias during path analysis. If the high
    // bit is wrongly treated as cleared, the seventh page is reachable.
    {
        Bytes image = templateImage();
        Bytes body = {oc(EventOpcode::SetFlag), 29, 128,
                      oc(EventOpcode::ClearFlag), 7, 128,
                      oc(EventOpcode::ClearFlag), 15, 128,
                      oc(EventOpcode::IfFlag), 29, 128, 1, oc(EventOpcode::Stop)};
        for (int page = 0; page < 7; ++page)
            body.insert(body.end(), {oc(EventOpcode::Say), 1, 0, 0});
        body.push_back(oc(EventOpcode::End));
        putBody(image, 2048, body);
        std::string error;
        require(validateWorldScriptProfile(image, oneText, error, 240), "high flags are independent");
        require(!validateWorldScriptProfile(image, oneText, error, 239), "reject undeclared bit 239");
        require(!validateWorldScriptProfile(image, oneText, error, 241), "reject excess flags");
    }

    // Invalid text ID and flag references (big-endian say index, declared
    // flag count of 4 emitted flags).
    {
        Bytes image = templateImage();
        putBody(image, 2048, sayBody(1));
        rejectsAt(image, oneText, 2048, 0, "Say text index 1");
        image = templateImage();
        putBody(image, 2048, sayBody(256));
        rejectsAt(image, oneText, 2048, 0, "Say text index 256");
        image = templateImage();
        putBody(image, 2048, sayBody(65535));
        rejectsAt(image, oneText, 2048, 0, "Say text index 65535");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::SetFlag), static_cast<uint8_t>(kFlagBytes), 1,
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0,
                  "flag byte " + std::to_string(kFlagBytes));
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::SetFlag), 0, 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "is not a single-bit saved mask");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::SetFlag), 0, 3, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "is not a single-bit saved mask");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::SetFlag), 0, 0x20, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0,
                  "flag bit " + std::to_string(kFlagCount));
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 99, 1, 1, oc(EventOpcode::Stop),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "flag byte 99");
    }

    // Global truncation and high-offset arithmetic: the image size names
    // the first missing slot byte, a zeroed global is missing, and a
    // truncated operand in slot 2054 is named at its own offset.
    {
        Bytes image = templateImage();
        image.pop_back();
        rejectsAt(image, {0, 0}, 2059, 127, "truncated slot");
        image = templateImage();
        image.resize(kImageSize + kSlotSize, 0);
        rejectsAt(image, {0, 0}, 2060, 0, "expected exactly");
        image = templateImage();
        putBody(image, 2053, Bytes(kSlotSize, 0));
        rejectsAt(image, {0, 0}, 2053, 0, "missing global handler 'on refused'");
        image = templateImage();
        Bytes body;
        for (int i = 0; i < 31; ++i) {
            body.insert(body.end(),
                        {oc(EventOpcode::Say), 1, 0, 0});
        }
        body.insert(body.end(), {oc(EventOpcode::Say), 6, 0, 0});
        putBody(image, 2054, body);
        rejectsAt(image, oneText, 2054, 124, "truncated operands");
        image = templateImage();
        putBody(image, 2047, {9, 0, 0, 2, oc(EventOpcode::Heal),
                              oc(EventOpcode::End), 0});
        rejectsAt(image, {0, 0}, 2047, 0, "invalid handler kind 9");
    }

    // Contextual restrictions traverse guards; ok/queue/grant path rules
    // follow correlated guards (the boss say-then-guarded-stop idiom and
    // the wild_win material-then-ok idiom stay valid).
    {
        Bytes image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 1, 1,
                              oc(EventOpcode::Heals), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 8, "heals is only legal");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(1, 41, 1,
                             {oc(EventOpcode::Picker), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "picker is only legal");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Picker), oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "picker is only legal");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Warp), 1, 2, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "warp is only legal");
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::IfStation), 0, 1, 4, oc(EventOpcode::Say), 1,
                 0, 0, oc(EventOpcode::End)});
        rejectsAt(image, oneText, 2054, 0, "if station is only legal");
        image = templateImage();
        putBody(image, 2049,
                {oc(EventOpcode::IfTrainer), 24, 3, oc(EventOpcode::SetFlag),
                 0, 1, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2049, 0, "if trainer is only legal");
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::Heal), oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2054, 0, "not legal in battle text");
        image = templateImage();
        putBody(image, 2055,
                {oc(EventOpcode::Picker), oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2055, 0, "not legal in battle text");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStage), 0, 3, 2,
                              oc(EventOpcode::Plant), 0, oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "unsupported opcode");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::Train), 24, oc(EventOpcode::End)})});
        require(accepts(image, oneText), "trainer greeting rejected");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Say), 2, 0, 0, 0, 0,
                              oc(EventOpcode::Train), 24, oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 5, 10, "single-page greeting");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 1, 4,
                              oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::IfFlag), 0, 1, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::Train), 24,
                              oc(EventOpcode::End)})});
        require(accepts(image, oneText),
                "correlated guarded say/stop before train rejected");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfOk), 1, oc(EventOpcode::Heal),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "has no result on this path");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 1, 2,
                              oc(EventOpcode::GiveLure), 0, oc(EventOpcode::IfOk),
                              4, oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 5, 10, "has no result on this path");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::GiveLure), 0, oc(EventOpcode::IfOk),
                              4, oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::End)})});
        require(accepts(image, oneText), "give lure then if-ok rejected");

        static_assert(static_cast<uint8_t>(EventOpcode::GrantCompanion) == 32);
        image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1,
                 {oc(EventOpcode::GrantCompanion), 91,
                  oc(EventOpcode::IfNotOk), 1, oc(EventOpcode::Stop),
                  oc(EventOpcode::SetFlag), 0, 1, oc(EventOpcode::End)})});
        require(accepts(image), "quest companion refusal and claim rejected");
        image = templateImage();
        putLocal(image, 5, {makeRecord(1, 41, 1,
                 {oc(EventOpcode::GrantCompanion), 91, oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "only legal in on face");
        image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1,
                 {oc(EventOpcode::GrantCompanion), 90, oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "not a quest companion");
        image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1, {oc(EventOpcode::GrantCompanion)})});
        rejectsAt(image, {0, 0}, 5, 4, "truncated operands for grant_companion");
        image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1,
                 {oc(EventOpcode::GrantCompanion), 91, oc(EventOpcode::GrantCompanion), 91,
                  oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 6, "duplicates an earlier grant");
        image = templateImage();
        Bytes seven = {oc(EventOpcode::Say), 6};
        seven.insert(seven.end(), 12, 0);
        seven.insert(seven.end(), {oc(EventOpcode::Say), 1, 0, 0});
        seven.push_back(oc(EventOpcode::End));
        putBody(image, 2048, seven);
        rejectsAt(image, oneText, 2048, 14, "seventh page");
        image = templateImage();
        Bytes six = {oc(EventOpcode::Say), 6};
        six.insert(six.end(), 12, 0);
        six.push_back(oc(EventOpcode::End));
        putBody(image, 2048, six);
        require(accepts(image, oneText), "six queued pages rejected");
        image = templateImage();
        putBody(image, 2049,
                {oc(EventOpcode::Heals), oc(EventOpcode::Heals),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2049, 1, "duplicates an earlier grant");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Stop), oc(EventOpcode::Heal),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 1, "follows an unconditional stop");
    }

    // Paged say spans (packet P07): zero/over-maximum counts, a bad index
    // on any page, span overrun, repeated and odd page counts, guard skip
    // equality over the whole span, adjacent-command page counting, and
    // battle-hook text-only bodies.
    {
        Bytes image = templateImage();
        putBody(image, 2048, {oc(EventOpcode::Say), 0, oc(EventOpcode::End)});
        rejectsAt(image, oneText, 2048, 0, "Say page count 0");
        image = templateImage();
        Bytes sevenPages = {oc(EventOpcode::Say), 7};
        sevenPages.insert(sevenPages.end(), 14, 0);
        sevenPages.push_back(oc(EventOpcode::End));
        putBody(image, 2048, sevenPages);
        rejectsAt(image, oneText, 2048, 0, "Say page count 7");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Say), 3, 0, 0, 0, 0, 0, 5,
                 oc(EventOpcode::End)});
        rejectsAt(image, oneText, 2048, 0, "Say text index 5");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Say), 2, 0, 0, 0, 0, oc(EventOpcode::End)});
        require(accepts(image, oneText), "repeated pages rejected");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Say), 3, 0, 0, 0, 0, 0, 0,
                 oc(EventOpcode::End)});
        require(accepts(image, oneText), "odd page count rejected");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, 8, oc(EventOpcode::Say), 3, 0,
                 0, 0, 0, 0, 0, oc(EventOpcode::Heal), oc(EventOpcode::End)});
        require(accepts(image, oneText),
                "false-guard skip over three pages rejected");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, 7, oc(EventOpcode::Say), 3, 0,
                 0, 0, 0, 0, 0, oc(EventOpcode::Heal), oc(EventOpcode::End)});
        rejectsAt(image, oneText, 2048, 0, "guard addresses an operand");
        image = templateImage();
        Bytes adjacent = {oc(EventOpcode::Say), 3};
        adjacent.insert(adjacent.end(), 6, 0);
        adjacent.push_back(oc(EventOpcode::Say));
        adjacent.push_back(4);
        adjacent.insert(adjacent.end(), 8, 0);
        adjacent.push_back(oc(EventOpcode::End));
        putBody(image, 2048, adjacent);
        rejectsAt(image, oneText, 2048, 8, "seventh page");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1, {oc(EventOpcode::Say), 6, 0, 0})});
        rejectsAt(image, oneText, 5, 4, "truncated operands");
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::Say), 1, 0, 0, oc(EventOpcode::SetFlag), 0,
                 1, oc(EventOpcode::Stop), oc(EventOpcode::End)});
        require(accepts(image, oneText),
                "battle_open say/set/stop body rejected");
        image = templateImage();
        putBody(image, 2056,
                {oc(EventOpcode::Warp), 1, 2, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2056, 0, "not legal in battle text");
    }

    // A backreference is legal only to an earlier stand at the same
    // coordinate, and participates in ordinary face ordering.
    {
        const auto stand = makeRecord(1, 41, 1, healEnd);
        const auto face = makeRecord(2, 40, 1, healEnd);
        const auto shared = makeRecord(3, 41, 1, {12});
        Bytes image = templateImage();
        putLocal(image, 5, {stand, face, shared, makeRecord(2, 42, 1, healEnd)});
        require(accepts(image), "shared face between ordinary faces rejected");
        for (const Bytes& invalid : std::vector<Bytes>{
                 makeRecord(3, 41, 1, {0}), makeRecord(3, 41, 1, {13}),
                 makeRecord(3, 41, 1, {11}), makeRecord(3, 41, 1, {6}),
                 makeRecord(3, 42, 1, {12}), makeRecord(3, 41, 1, {12, 0})}) {
            image = templateImage();
            putLocal(image, 5, {stand, face, invalid});
            rejectsAt(image, {0, 0}, 5, 12, "invalid stand reference");
        }
        image = templateImage();
        putLocal(image, 5, {stand, face, shared, makeRecord(2, 41, 1, healEnd)});
        rejectsAt(image, {0, 0}, 5, 17, "duplicate local handler");
    }

    // Canonical record order, duplicates and stand placement.
    {
        Bytes image = templateImage();
        const Bytes guide = makeRecord(2, 16, 4, sayBody(0));
        const Bytes rest = makeRecord(2, 10, 4, healEnd);
        putLocal(image, 33, {guide, rest});
        rejectsAt(image, oneText, 33, 9, "canonical");
        image = templateImage();
        putLocal(image, 33, {guide, guide});
        rejectsAt(image, oneText, 33, 9, "duplicate local handler");
        image = templateImage();
        putLocal(image, 33,
                 {guide,
                  makeRecord(1, 12, 7,
                             {oc(EventOpcode::Warp), 12, 9,
                              oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 33, 9, "canonical");
        image = templateImage();
        putLocal(image, 5, {makeRecord(1, 16, 4, healEnd)});
        rejectsAt(image, {0, 0}, 5, 0, "belongs to chunk 34");
    }

    // Zero padding after the local terminator and after a global End.
    {
        Bytes image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1, healEnd)});
        image[5 * kSlotSize + 20] = 9;
        rejectsAt(image, {0, 0}, 5, 20, "nonzero padding after local");
        image = templateImage();
        putBody(image, 2048, healEnd);
        image[2048 * kSlotSize + 10] = 9;
        rejectsAt(image, {0, 0}, 2048, 10, "nonzero padding after global");
    }

    // Text framing: contiguous offsets, 1..36 printable bytes, exact end.
    {
        Bytes image = templateImage();
        require(accepts(image, {0, 0}), "two-zero-byte text framing rejected");
        require(accepts(image, oneText), "valid framed text rejected");
        std::string diagnostic;
        Bytes longText = {1, 0, 0, 0, 37, 0};
        longText.insert(longText.end(), 37, 'A');
        // Fixed-stride records: the second offset must be the 38-byte record
        // size, so 37 is a gap.
        Bytes gapText = {2, 0, 0, 0, 37, 0};
        gapText.insert(gapText.end(), 76, ' ');
        for (const Bytes& text : {Bytes{}, Bytes{0}, Bytes{0, 0, 0}, longText,
                                  Bytes{1, 0, 0, 0, 1, 0, 0x01}, gapText}) {
            require(!accepts(image, text, &diagnostic),
                    "invalid text framing accepted");
            require(diagnostic.find("text.bin") != std::string::npos,
                    "text framing diagnostic omits text.bin");
            std::cout << "  rejects: " << diagnostic << '\n';
        }
    }

    // P13 scripted movement: the 3-byte Move is a world-only terminal in every
    // non-battle hook, may follow queued text, must carry dir 0..3 and steps
    // 1..8, and is rejected in battle text.
    {
        Bytes image = templateImage();
        putBody(image, 2058,
                {oc(EventOpcode::Move), 1, 8, oc(EventOpcode::End)});
        require(accepts(image), "move in on moved rejected");
        image = templateImage();
        putBody(image, 2058,
                {oc(EventOpcode::Say), 1, 0, 0, oc(EventOpcode::Move), 3, 1,
                 oc(EventOpcode::End)});
        require(accepts(image, oneText), "move after text rejected");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, 3, oc(EventOpcode::Move), 0, 2,
                 oc(EventOpcode::End)});
        require(accepts(image), "guarded move rejected");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Move), 0, 1, oc(EventOpcode::Heal),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 3, "follows an unconditional move");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Move), 4, 1, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "move direction 4");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Move), 0, 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "move steps 0");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Move), 0, 9, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "move steps 9");
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::Move), 1, 1, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2054, 0, "not legal in battle text");
    }

    // LS1/LS2 lure stations: 2-byte Station=27 and 4-byte IfStation=28
    // (site, phase, skip) with explicit sparse guard handling, face-only
    // context and malformed-width rejection.
    {
        Bytes image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStation), 0, 4, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::Station), 0,
                              oc(EventOpcode::End)})});
        require(accepts(image), "LS1 station fixture record rejected");
        // Design busy dialogue pattern with a one-page say before guarded stop.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStation), 0, 4, 4,
                              oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::IfStation), 0, 4, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::Station), 0,
                              oc(EventOpcode::End)})});
        require(accepts(image, oneText), "guarded station dialogue rejected");
        // Guarded station request skip equals its two-byte width.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStation), 3, 0, 2,
                              oc(EventOpcode::Station), 3, oc(EventOpcode::End)})});
        require(accepts(image), "guarded station request rejected");
        // Malformed widths: wrong guard skip, truncated Station operands, and
        // IfStation before another guard.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStation), 0, 4, 2,
                              oc(EventOpcode::Stop), oc(EventOpcode::Station), 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "guard skip 2");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStation), 0, 4, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::Station)})});
        rejectsAt(image, {0, 0}, 5, 9, "truncated operands for station");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStation), 0, 4, 1,
                              oc(EventOpcode::IfStation), 1, 0, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::Station), 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "guard before another guard");
        // Bad site/phase operands.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStation), 0, 5, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::Station), 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "phase 5 exceeds maximum phase 4");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStation), 8, 4, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::Station), 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "site 8 is outside 0..7");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Station), 8,
                              oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "station site 8 is outside 0..7");
        // Local stand handler, global hook and battle hook reject stations.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(1, 41, 1,
                             {oc(EventOpcode::Station), 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "station is only legal in on face");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(1, 41, 1,
                             {oc(EventOpcode::IfStation), 0, 4, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "if station is only legal in on face");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Station), 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "station is only legal in on face");
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::IfStation), 0, 4, 1, oc(EventOpcode::Stop),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2054, 0, "if station is only legal in on face");
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::Station), 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2054, 0, "not legal in battle");
        // Path rules: station after queued text and after unconditional station.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::Station), 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 5, 8, "after a queued message");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Station), 0,
                              oc(EventOpcode::Heal), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 6, "follows an unconditional station");
    }

    // biug.4 Lowering B guards: IfAllCaptains=29 (opcode+skip) and
    // IfDefeated=30 (opcode+row+skip), face-only, rows below the chest base.
    {
        Bytes image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfDefeated), 1, 4,
                              oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::IfDefeated), 1, 1,
                              oc(EventOpcode::Stop),
                              oc(EventOpcode::IfAllCaptains), 4,
                              oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::IfAllCaptains), 2,
                              oc(EventOpcode::Train), 1, oc(EventOpcode::End)})});
        require(accepts(image, oneText), "biug4 lowered face record rejected");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfDefeated), 128, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "chest base 128");
        image = templateImage();
        putBody(image, 2049,
                {oc(EventOpcode::IfAllCaptains), 1, oc(EventOpcode::Stop),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2049, 0, "only legal in on face");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfAllCaptains), 2,
                              oc(EventOpcode::Stop), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "guard skip 2");
    }

    // biug.10 guard: IfAllCaptainsNotDefeated=31 (opcode+row+skip, 3 bytes),
    // face-only, rows below the chest base.
    {
        Bytes image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfAllCaptainsNotDefeated), 1, 4,
                              oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::IfAllCaptainsNotDefeated), 1, 2,
                              oc(EventOpcode::Train), 1, oc(EventOpcode::End)})});
        require(accepts(image, oneText),
                "biug10 face-only opcode31 record rejected");
        // Highest legal row (127) is accepted.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfAllCaptainsNotDefeated), 127, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::End)})});
        require(accepts(image), "opcode31 row 127 rejected");
        // Wrong skip (width/skip mismatch) is rejected.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfAllCaptainsNotDefeated), 1, 2,
                              oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 5, 4, "guard skip 2");
        // Truncated operands (row present, skip missing).
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfAllCaptainsNotDefeated), 1})});
        rejectsAt(image, {0, 0}, 5, 4,
                  "truncated operands for if all_captains_not_defeated");
        // Row at/above the chest base is rejected.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfAllCaptainsNotDefeated), 128, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "chest base 128");
        // Not face context: stand record, global hook, and battle hook.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(1, 41, 1,
                             {oc(EventOpcode::IfAllCaptainsNotDefeated), 1, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "only legal in on face");
        image = templateImage();
        putBody(image, 2049,
                {oc(EventOpcode::IfAllCaptainsNotDefeated), 1, 1,
                 oc(EventOpcode::Stop), oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2049, 0, "only legal in on face");
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::IfAllCaptainsNotDefeated), 1, 1,
                 oc(EventOpcode::Stop), oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2054, 0, "only legal in on face");
        // Guard-before-guard (in both directions) and guard-before-End.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 1, 3,
                              oc(EventOpcode::IfAllCaptainsNotDefeated), 1, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "guard before another guard");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfAllCaptainsNotDefeated), 1, 4,
                              oc(EventOpcode::IfFlag), 0, 1, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "guard before another guard");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfAllCaptainsNotDefeated), 1, 1,
                              oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "guard before End");
    }

    // SS-1 shops: 2-byte Shop=25 (25, shop id), local face or stand only.
    {
        Bytes image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Shop), 0, oc(EventOpcode::End)})});
        require(accepts(image), "SS-1 face shop rejected");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(1, 41, 1,
                             {oc(EventOpcode::Shop), 7, oc(EventOpcode::End)})});
        require(accepts(image), "SS-1 stand shop rejected");
        // Guarded shop request skip equals its two-byte width.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 1, 2,
                              oc(EventOpcode::Shop), 3, oc(EventOpcode::End)})});
        require(accepts(image), "SS-1 guarded shop rejected");
        // Malformed widths: wrong guard skip and truncated Shop operand.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 1, 1,
                              oc(EventOpcode::Shop), 3, oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4,
                  "guard skip 1 does not equal guarded instruction length 2");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1, {oc(EventOpcode::Shop)})});
        rejectsAt(image, {0, 0}, 5, 4, "truncated operands for shop");
        // Shop id operand stays inside 0..7.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Shop), 8, oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "shop id 8 is outside 0..7");
        // Global hook and battle hook reject shops.
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Shop), 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0,
                  "shop is only legal in on face or on stand");
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::Shop), 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2054, 0, "not legal in battle");
        // Path rules: shop after queued text and after unconditional shop.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::Shop), 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 5, 8, "after a queued message");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Shop), 0,
                              oc(EventOpcode::Heal), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 6, "follows an unconditional shop");
    }

    // AR-1 arena bouts: 2-byte Arena=26 (26, bout id), local face or stand only.
    {
        Bytes image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Arena), 0, oc(EventOpcode::End)})});
        require(accepts(image), "AR-1 face arena rejected");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(1, 41, 1,
                             {oc(EventOpcode::Arena), 7, oc(EventOpcode::End)})});
        require(accepts(image), "AR-1 stand arena rejected");
        // Guarded arena request skip equals its two-byte width.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 1, 2,
                              oc(EventOpcode::Arena), 3, oc(EventOpcode::End)})});
        require(accepts(image), "AR-1 guarded arena rejected");
        // Malformed widths: wrong guard skip and truncated Arena operand.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 1, 1,
                              oc(EventOpcode::Arena), 3, oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4,
                  "guard skip 1 does not equal guarded instruction length 2");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1, {oc(EventOpcode::Arena)})});
        rejectsAt(image, {0, 0}, 5, 4, "truncated operands for arena");
        // Arena id operand stays inside 0..7.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Arena), 8, oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "arena id 8 is outside 0..7");
        // Global hook and battle hook reject arenas.
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Arena), 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0,
                  "arena is only legal in on face or on stand");
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::Arena), 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2054, 0, "not legal in battle");
        // Path rules: arena after queued text and after unconditional arena.
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::Arena), 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 5, 8, "after a queued message");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Arena), 0,
                              oc(EventOpcode::Heal), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 6, "follows an unconditional arena");
    }

    // FF-1/FF-2 field sources: 2-byte Field=24 (24, source id), local face or
    // stand only, id 0..15.
    {
        Bytes image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Field), 0,
                              oc(EventOpcode::End)})});
        require(accepts(image), "FF-1 face field rejected");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(1, 41, 1,
                             {oc(EventOpcode::Field), 15,
                              oc(EventOpcode::End)})});
        require(accepts(image), "FF-1 stand field max source rejected");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 1, 2,
                              oc(EventOpcode::Field), 3,
                              oc(EventOpcode::End)})});
        require(accepts(image), "FF-1 guarded field rejected");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 1, 1,
                              oc(EventOpcode::Field), 3,
                              oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4,
                  "guard skip 1 does not equal guarded instruction length 2");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1, {oc(EventOpcode::Field)})});
        rejectsAt(image, {0, 0}, 5, 4, "truncated operands for field");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Field), 16,
                              oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4,
                  "field source 16 is outside packed field source count 16");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Field), 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0,
                  "field is only legal in on face or on stand");
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::Field), 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2054, 0, "not legal in battle");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Say), 1, 0, 0,
                              oc(EventOpcode::Field), 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 5, 8, "after a queued message");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Field), 0,
                              oc(EventOpcode::Heal), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 6, "follows an unconditional field");

        // Packed count integration: the generated fieldSources.txt count
        // bounds every compiled Field operand, not merely the 16-id cap.
        Bytes atCount = templateImage();
        putLocal(atCount, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Field), 4,
                              oc(EventOpcode::End)})});
        std::string diagnostic;
        require(!validateWorldScriptProfile(atCount, {0, 0}, diagnostic,
                                            kFlagCount, 4),
                "field source at packed count accepted");
        require(diagnostic.find(
                    "field source 4 is outside packed field source count 4") !=
                    std::string::npos,
                "packed field count diagnostic mismatch");
        Bytes inCount = templateImage();
        putLocal(inCount, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Field), 3,
                              oc(EventOpcode::End)})});
        require(validateWorldScriptProfile(inCount, {0, 0}, diagnostic,
                                           kFlagCount, 4),
                "field source 3 within packed count rejected");
        require(!validateWorldScriptProfile(inCount, {0, 0}, diagnostic,
                                            kFlagCount, 0),
                "zero packed field sources accepted a Field operand");
        std::size_t parsedCount = 0;
        std::string parseError;
        require(parseFieldSourceCount(
                    "namespace FieldSources {\nuint8_t count[] = { 4 };\n}\n",
                    parsedCount, parseError) && parsedCount == 4,
                "packed fieldSources.txt count parse failed");
        require(!parseFieldSourceCount(
                    "uint8_t count[] = { 4, 5 };\n", parsedCount, parseError),
                "invalid packed fieldSources.txt count accepted");
        require(!parseFieldSourceCount(
                    "uint8_t count[] = { 17 };\n", parsedCount, parseError),
                "over-cap packed fieldSources.txt count accepted");
        require(!parseFieldSourceCount(
                    "uint8_t count[] = { 0x4 };\n", parsedCount, parseError),
                "non-decimal packed fieldSources.txt count accepted");
    }

    // fsgc.6: the six-entry queue accepts two-byte page IDs through the
    // 1536-page bank (last permitted 1535, first rejected 1536).
    {
        Bytes image = templateImage();
        const Bytes full = makeTextTable(1536);
        for (uint16_t page : {uint16_t(0), uint16_t(1023), uint16_t(1024),
                              uint16_t(1535)}) {
            putBody(image, 2048, sayBody(page));
            require(accepts(image, full), "permitted page rejected");
        }
        std::string diagnostic;
        require(!accepts(image, makeTextTable(1537), &diagnostic),
                "1537-page text table accepted");
        require(diagnostic.find("maximum 1536") != std::string::npos,
                "missing 1536-page bound");
        putBody(image, 2048, sayBody(1536));
        rejectsAt(image, full, 2048, 0, "Say text index 1536");
        // Offset overflow: corrupting the wrapped last offset breaks the
        // checked 38-byte stride sequence and must be rejected.
        Bytes overflow = makeTextTable(1536);
        const std::size_t lastOffsetAt = 2 + 2 * 1535;
        overflow[lastOffsetAt] = 0;
        overflow[lastOffsetAt + 1] = 0;
        require(!accepts(image, overflow, &diagnostic),
                "offset-overflow text table accepted");
        require(diagnostic.find("text.bin string 1535 offset") !=
                    std::string::npos,
                "offset overflow diagnostic mismatch");
        // Six-page Say span (queue capacity) with the boundary page in both
        // continuing and terminal positions is accepted; a seventh page is not.
        Bytes six = {oc(EventOpcode::Say), 6};
        for (uint16_t page : {uint16_t(0), uint16_t(1023), uint16_t(1024),
                              uint16_t(1535), uint16_t(1535), uint16_t(0)}) {
            six.push_back(static_cast<uint8_t>(page >> 8));
            six.push_back(static_cast<uint8_t>(page));
        }
        six.push_back(oc(EventOpcode::End));
        putBody(image, 2048, six);
        require(accepts(image, full), "six-page Say rejected");
    }

    // Battle text bodies fit the 24-byte reader buffer including End.
    // 24 bytes (four one-page says, two flag sets, stop, end) is accepted;
    // the same content plus one extra say (25 bytes) is rejected.
    {
        Bytes body24 = {oc(EventOpcode::Say), 1, 0, 0,
                        oc(EventOpcode::Say), 1, 0, 1,
                        oc(EventOpcode::Say), 1, 0, 2,
                        oc(EventOpcode::Say), 1, 0, 3,
                        oc(EventOpcode::SetFlag), 0, 1,
                        oc(EventOpcode::ClearFlag), 0, 1,
                        oc(EventOpcode::Stop), oc(EventOpcode::End)};
        require(body24.size() == 24, "battle 24-byte fixture size");
        Bytes image = templateImage();
        putBody(image, 2054, body24);
        require(accepts(image, makeTextTable(4)),
                "24-byte battle body rejected");
        Bytes body25 = {oc(EventOpcode::Say), 1, 0, 0,
                        oc(EventOpcode::Say), 1, 0, 1,
                        oc(EventOpcode::Say), 1, 0, 2,
                        oc(EventOpcode::Say), 1, 0, 3,
                        oc(EventOpcode::Say), 1, 0, 4,
                        oc(EventOpcode::SetFlag), 0, 1,
                        oc(EventOpcode::Stop), oc(EventOpcode::End)};
        require(body25.size() == 25, "battle 25-byte fixture size");
        image = templateImage();
        putBody(image, 2054, body25);
        rejectsAt(image, makeTextTable(5), 2054, 24, "exceeds the 24-byte bound");
    }

    // Battle text guards are limited to IfFlag/IfNotFlag; IfOk/IfNotOk and
    // IfTrainer are rejected as non-battle guards.
    {
        Bytes image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::IfOk), 4, oc(EventOpcode::Say), 1, 0, 0,
                 oc(EventOpcode::End)});
        rejectsAt(image, makeTextTable(1), 2054, 0, "not legal in battle text");
        image = templateImage();
        putBody(image, 2055,
                {oc(EventOpcode::IfNotOk), 4, oc(EventOpcode::Say), 1, 0, 0,
                 oc(EventOpcode::End)});
        rejectsAt(image, makeTextTable(1), 2055, 0, "not legal in battle text");
        // IfTrainer is trainer_win-only; even a well-formed guard skip is
        // rejected in a battle text hook.
        image = templateImage();
        putBody(image, 2054,
                {oc(EventOpcode::IfTrainer), 0, 4, oc(EventOpcode::Say), 1, 0,
                 0, oc(EventOpcode::End)});
        rejectsAt(image, oneText, 2054, 0, "if trainer is only legal");
    }
    // Every ordinary opcode outside say/set/clear/stop is rejected in a
    // battle body, even as the only instruction before End.
    {
        struct Case {
            EventOpcode op;
            std::vector<uint8_t> payload;
        };
        const std::vector<Case> cases = {
            {EventOpcode::Warp, {1, 2}},
            {EventOpcode::Heal, {}},
            {EventOpcode::Picker, {}},
            {EventOpcode::Train, {1}},
            {EventOpcode::ClearLure, {}},
            {EventOpcode::Heals, {}},
            {EventOpcode::Xp, {}},
            {EventOpcode::GiveLure, {1}},
            {EventOpcode::GrantCompanion, {91}},
            {EventOpcode::PickerStarter, {}},
            {EventOpcode::PickerRegular, {}},
            {EventOpcode::Move, {1, 1}},
            {EventOpcode::Field, {0}},
            {EventOpcode::Shop, {0}},
            {EventOpcode::Arena, {0}},
            {EventOpcode::Station, {0}},
        };
        for (const Case& testCase : cases) {
            Bytes image = templateImage();
            Bytes body = {oc(testCase.op)};
            body.insert(body.end(), testCase.payload.begin(),
                        testCase.payload.end());
            body.push_back(oc(EventOpcode::End));
            putBody(image, 2054, body);
            rejectsAt(image, {0, 0}, 2054, 0, "not legal in battle text");
        }
        // A legal flag/say prefix does not hide a following non-battle op:
        // the whole image is rejected at the illegal opcode's offset.
        for (EventOpcode op : {EventOpcode::Warp, EventOpcode::Heal,
                               EventOpcode::Picker, EventOpcode::Train,
                               EventOpcode::ClearLure, EventOpcode::Heals,
                               EventOpcode::Xp}) {
            Bytes image = templateImage();
            Bytes body = {oc(EventOpcode::SetFlag), 0, 4,
                          oc(EventOpcode::Say), 1, 0, 0, oc(op), 0, 0,
                          oc(EventOpcode::End)};
            putBody(image, 2054, body);
            rejectsAt(image, oneText, 2054, 7,
                      "not legal in battle text");
        }
        // A battle span that queues a seventh page is rejected even though
        // the body fits the 24-byte reader bound.
        Bytes image = templateImage();
        Bytes seven = {oc(EventOpcode::Say), 6, 0, 0, 0, 1, 0, 2, 0, 3,
                       0, 4, 0, 5, oc(EventOpcode::Say), 1, 0, 6,
                       oc(EventOpcode::End)};
        putBody(image, 2054, seven);
        rejectsAt(image, makeTextTable(7), 2054, 14, "seventh page");
    }

    // Local records must order stand before face (runLocal scans canonical
    // order and stops at the first exact match).
    {
        Bytes image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1, {oc(EventOpcode::Heal),
                                        oc(EventOpcode::End)}),
                  makeRecord(1, 41, 1, {oc(EventOpcode::Heal),
                                        oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 6, "canonical stand, face, y, x order");
    }

    for (auto retired : {EventOpcode::Plant, EventOpcode::Harvest, EventOpcode::IfStage}) {
        auto image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1, {oc(retired), 0, oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "unsupported opcode");
    }

    // Sparse generated flag headers (reserved base/arena bit holes) are valid
    // when ids are unique and ascending; the active range is max index + 1.
    {
        std::size_t count = 0;
        std::string error;
        const std::string sparse =
            "uint16_t flag_a = 0;\nuint16_t flag_b = 8;\n"
            "uint16_t flag_arena = 12;\nuint16_t flag_arena1 = 14;\n";
        require(parseFlagCountHeader(sparse, count, error),
                "sparse flag header rejected");
        require(count == 15, "sparse flag header must validate through max bit");
        const std::string duplicate =
            "uint16_t flag_a = 0;\nuint16_t flag_b = 0;\n";
        require(!parseFlagCountHeader(duplicate, count, error),
                "duplicate flag ids accepted");
        const std::string descending =
            "uint16_t flag_a = 12;\nuint16_t flag_b = 0;\n";
        require(!parseFlagCountHeader(descending, count, error),
                "descending flag ids accepted");
    }

    // Shipping cart profile (fsgc.2): Picker, PickerRegular, IfStation,
    // ClearLure and Heals have no handler in the CGFX_VM_CART_PROFILE
    // shipping VM, so the packed cart must fail closed at build time even
    // in contexts where the full profile accepts them. The preserved
    // commands (PickerStarter, Station, Heal, Xp, Move) stay usable.
    {
        auto cartValid = [](const Bytes& image, const Bytes& text,
                            std::string& error) {
            return validateWorldScriptProfile(image, text, error, kFlagCount,
                                              kMaxFieldSources, true);
        };
        std::string cartError;
        auto cartRejects = [&](const Bytes& image, const Bytes& text,
                               const char* needle) {
            require(!cartValid(image, text, cartError),
                    "cart profile accepted a disabled opcode");
            require(cartError.find(needle) != std::string::npos,
                    "cart-profile rejection diagnostic mismatch");
            std::cout << "  rejects (cart): " << cartError << '\n';
        };
        // Disabled commands in otherwise legal contexts (and behind a guard).
        Bytes image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1,
                                       {oc(EventOpcode::Picker),
                                        oc(EventOpcode::End)})});
        require(accepts(image), "full profile rejected picker fixture");
        cartRejects(image, {0, 0}, "picker is disabled in the shipping cart profile");
        image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1,
                                       {oc(EventOpcode::PickerRegular),
                                        oc(EventOpcode::End)})});
        cartRejects(image, {0, 0},
                    "picker regular is disabled in the shipping cart profile");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStation), 0, 4, 1,
                              oc(EventOpcode::Stop), oc(EventOpcode::Station), 0,
                              oc(EventOpcode::End)})});
        cartRejects(image, {0, 0},
                    "if station is disabled in the shipping cart profile");
        image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1,
                                       {oc(EventOpcode::ClearLure),
                                        oc(EventOpcode::End)})});
        cartRejects(image, {0, 0},
                    "clear_lure is disabled in the shipping cart profile");
        image = templateImage();
        putBody(image, 2049,
                {oc(EventOpcode::Heals), oc(EventOpcode::Xp),
                 oc(EventOpcode::End)});
        require(accepts(image), "full profile rejected wild_win heals/xp");
        cartRejects(image, {0, 0},
                    "heals is disabled in the shipping cart profile");
        image = templateImage();
        putBody(image, 2049,
                {oc(EventOpcode::IfFlag), 0, 1, 1, oc(EventOpcode::Heals),
                 oc(EventOpcode::Xp), oc(EventOpcode::End)});
        cartRejects(image, {0, 0},
                    "heals is disabled in the shipping cart profile");
        // Preserved commands remain usable under the cart profile.
        image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1,
                                       {oc(EventOpcode::PickerStarter),
                                        oc(EventOpcode::End)})});
        require(cartValid(image, {0, 0}, cartError),
                "cart profile rejected picker starter");
        image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1,
                                       {oc(EventOpcode::Station), 0,
                                        oc(EventOpcode::End)})});
        require(cartValid(image, {0, 0}, cartError),
                "cart profile rejected station");
        image = templateImage();
        putLocal(image, 5, {makeRecord(2, 41, 1, healEnd)});
        require(cartValid(image, {0, 0}, cartError),
                "cart profile rejected heal");
        image = templateImage();
        putBody(image, 2049, {oc(EventOpcode::Xp), oc(EventOpcode::End)});
        require(cartValid(image, {0, 0}, cartError),
                "cart profile rejected xp");
        image = templateImage();
        putBody(image, 2058,
                {oc(EventOpcode::Move), 1, 8, oc(EventOpcode::End)});
        require(cartValid(image, {0, 0}, cartError),
                "cart profile rejected move");
    }

    std::cout << "world-script-profile-test: event records, guards, contexts, "
                 "references, padding and text framing cases passed\n";
}
