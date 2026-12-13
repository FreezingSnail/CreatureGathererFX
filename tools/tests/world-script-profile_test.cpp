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

// Every global slot holds a context-free Heal body, so a test can mutate
// one slot (or add local records) against an otherwise valid image.
Bytes templateImage() {
    Bytes image(kImageSize, 0);
    for (std::size_t i = 0; i < kGlobalSlotCount; ++i) {
        putBody(image, kGlobalSlotBase + i,
                {oc(EventOpcode::Heal), oc(EventOpcode::End)});
    }
    return image;
}

Bytes sayBody(uint16_t index) {
    return {oc(EventOpcode::Say), static_cast<uint8_t>(index >> 8),
            static_cast<uint8_t>(index), oc(EventOpcode::End)};
}

void rejectsAt(const Bytes& image, const Bytes& text, std::size_t slot,
               std::size_t offset, const char* needle) {
    std::string diagnostic;
    require(!accepts(image, text, &diagnostic),
            "invalid event image accepted");
    const std::string prefix = "slot " + std::to_string(slot) + " offset " +
                               std::to_string(offset);
    require(diagnostic.find(prefix) != std::string::npos,
            "rejection diagnostic lacks slot/offset");
    require(diagnostic.find(needle) != std::string::npos,
            "rejection diagnostic mismatch");
    std::cout << "  rejects: " << diagnostic << '\n';
}
} // namespace

int main() {
    const Bytes oneText = {1, 0, 0, 0, 2, 0, 'H', 'i'};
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
        require(prefix == Bytes({0x02, 0x10, 0x04, 0x04, 0x01, 0x00, 0x00,
                                 0x00, 0x00}),
                "guide golden-vector prefix mismatch");
        Bytes diagonal = templateImage();
        putLocal(diagonal, 1, {guide});
        rejectsAt(diagonal, oneText, 1, 0, "cannot be addressed");
    }
    {
        Bytes image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, oc(EventOpcode::Stop),
                 oc(EventOpcode::Heal), oc(EventOpcode::End)});
        require(accepts(image), "guarded-stop golden vector rejected");
    }

    // Fail first on a guard addressing an operand (also: overshoot, a
    // guard before a guard, and a guard before End).
    {
        Bytes image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 2, oc(EventOpcode::Say), 0, 0,
                 oc(EventOpcode::End)});
        rejectsAt(image, oneText, 2048, 0, "guard addresses an operand");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 4, oc(EventOpcode::Say), 0, 0,
                 oc(EventOpcode::End)});
        rejectsAt(image, oneText, 2048, 0, "guard addresses an operand");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, oc(EventOpcode::IfGuided), 1,
                 oc(EventOpcode::Heal), oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "guard before another guard");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 1, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "guard before End");
    }

    // Unsupported opcode behind a false guard, and in the last global.
    {
        Bytes image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 0, 2, 23, 0, oc(EventOpcode::Heal),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 3, "unsupported opcode 23");
        image = templateImage();
        putBody(image, 2055, {255, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2055, 0, "unsupported opcode 255");
    }

    // Invalid handler kinds and mid-record lengths.
    {
        Bytes image = templateImage();
        putBody(image, 5, {3, 41, 1, 2, oc(EventOpcode::Heal),
                           oc(EventOpcode::End), 0});
        rejectsAt(image, {0, 0}, 5, 0, "invalid handler kind 3");
        image = templateImage();
        putBody(image, 5, {2, 41, 1, 200, oc(EventOpcode::Heal),
                           oc(EventOpcode::End), 0});
        rejectsAt(image, {0, 0}, 5, 0, "exceeds the slot");
        image = templateImage();
        putBody(image, 5, {2, 41, 1, 0, 0});
        rejectsAt(image, {0, 0}, 5, 0, "body length 0");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1, {oc(EventOpcode::Say), 0, 0})});
        rejectsAt(image, oneText, 5, 7, "missing End terminator");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1, {oc(EventOpcode::Say), 0})});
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
        putBody(image, 2048,
                {oc(EventOpcode::SetFlag), 4, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "declared flag count 4");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfFlag), 99, 1, oc(EventOpcode::Stop),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "flag index 99");
    }

    // Global truncation and high-offset arithmetic: the image size names
    // the first missing slot byte, a zeroed global is missing, and a
    // truncated operand in slot 2054 is named at its own offset.
    {
        Bytes image = templateImage();
        image.pop_back();
        rejectsAt(image, {0, 0}, 2055, 127, "truncated slot");
        image = templateImage();
        image.resize(kImageSize + kSlotSize, 0);
        rejectsAt(image, {0, 0}, 2056, 0, "expected exactly");
        image = templateImage();
        putBody(image, 2053, Bytes(kSlotSize, 0));
        rejectsAt(image, {0, 0}, 2053, 0, "missing global handler 'on missed'");
        image = templateImage();
        Bytes body;
        for (int i = 0; i < 42; ++i) {
            body.push_back(oc(EventOpcode::Say));
            body.push_back(0);
            body.push_back(0);
        }
        body.push_back(oc(EventOpcode::Say));
        body.push_back(0);
        putBody(image, 2054, body);
        rejectsAt(image, oneText, 2054, 126, "truncated operands");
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
                             {oc(EventOpcode::IfFlag), 0, 1,
                              oc(EventOpcode::Material), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 7, "material is only legal");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(1, 41, 1,
                             {oc(EventOpcode::Picker), oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "picker is only legal");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Wild), 9, 3, 1, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "wild is only legal");
        image = templateImage();
        putBody(image, 2050,
                {oc(EventOpcode::Warp), 1, 2, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2050, 0, "warp is only legal");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::IfGuided), 1, oc(EventOpcode::ClearLure),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 0, "if guided is only legal");
        image = templateImage();
        putBody(image, 2049,
                {oc(EventOpcode::IfTrainer), 24, 2, oc(EventOpcode::SetFlag),
                 0, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2049, 0, "if trainer is only legal");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Wild), 9, 0, 0, oc(EventOpcode::End)});
        // Wild level is checked in decode, before deposit context.
        rejectsAt(image, {0, 0}, 2048, 0, "wild level 0");
        image = templateImage();
        putBody(image, 2049,
                {oc(EventOpcode::Wild), 9, 3, 2, oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2049, 0, "wild cue 2");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfStage), 0, 3, 2,
                              oc(EventOpcode::Plant), 0, oc(EventOpcode::End)})});
        rejectsAt(image, {0, 0}, 5, 4, "stage 3 exceeds");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::Say), 0, 0, oc(EventOpcode::Train),
                              24, oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 5, 7, "after a queued message");
        image = templateImage();
        putLocal(image, 5,
                 {makeRecord(2, 41, 1,
                             {oc(EventOpcode::IfFlag), 0, 3, oc(EventOpcode::Say),
                              0, 0, oc(EventOpcode::IfFlag), 0, 1,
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
                             {oc(EventOpcode::IfFlag), 0, 2,
                              oc(EventOpcode::Harvest), 0, oc(EventOpcode::IfOk),
                              3, oc(EventOpcode::Say), 0, 0,
                              oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 5, 9, "has no result on this path");
        image = templateImage();
        putBody(image, 2050,
                {oc(EventOpcode::Material), oc(EventOpcode::IfOk), 3,
                 oc(EventOpcode::Say), 0, 0, oc(EventOpcode::End)});
        require(accepts(image, oneText), "material then if-ok rejected");
        image = templateImage();
        Bytes seven;
        for (int i = 0; i < 7; ++i) {
            seven.insert(seven.end(), {oc(EventOpcode::Say), 0, 0});
        }
        seven.push_back(oc(EventOpcode::End));
        putBody(image, 2048, seven);
        rejectsAt(image, oneText, 2048, 18, "seventh message");
        image = templateImage();
        Bytes six(seven.begin(), seven.begin() + 18);
        six.push_back(oc(EventOpcode::End));
        putBody(image, 2048, six);
        require(accepts(image, oneText), "six queued messages rejected");
        image = templateImage();
        putBody(image, 2050,
                {oc(EventOpcode::Material), oc(EventOpcode::Material),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2050, 1, "duplicates an earlier grant");
        image = templateImage();
        putBody(image, 2048,
                {oc(EventOpcode::Stop), oc(EventOpcode::Heal),
                 oc(EventOpcode::End)});
        rejectsAt(image, {0, 0}, 2048, 1, "follows an unconditional stop");
    }

    // Canonical record order, duplicates and stand placement.
    {
        Bytes image = templateImage();
        const Bytes guide = makeRecord(2, 16, 4, sayBody(0));
        const Bytes rest = makeRecord(2, 10, 4, healEnd);
        putLocal(image, 33, {guide, rest});
        rejectsAt(image, oneText, 33, 8, "canonical");
        image = templateImage();
        putLocal(image, 33, {guide, guide});
        rejectsAt(image, oneText, 33, 8, "duplicate local handler");
        image = templateImage();
        putLocal(image, 33,
                 {guide,
                  makeRecord(1, 12, 7,
                             {oc(EventOpcode::Warp), 12, 9,
                              oc(EventOpcode::End)})});
        rejectsAt(image, oneText, 33, 8, "canonical");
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
        Bytes gapText = {2, 0, 0, 0, 9, 0, 2, 0, 'H', 'i', 2, 0, 'B', 'y', 'e'};
        for (const Bytes& text : {Bytes{}, Bytes{0}, Bytes{0, 0, 0}, longText,
                                  Bytes{1, 0, 0, 0, 1, 0, 0x01}, gapText}) {
            require(!accepts(image, text, &diagnostic),
                    "invalid text framing accepted");
            require(diagnostic.find("text.bin") != std::string::npos,
                    "text framing diagnostic omits text.bin");
            std::cout << "  rejects: " << diagnostic << '\n';
        }
    }

    std::cout << "world-script-profile-test: event records, guards, contexts, "
                 "references, padding and text framing cases passed\n";
}
