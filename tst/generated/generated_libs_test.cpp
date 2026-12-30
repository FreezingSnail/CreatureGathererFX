// Integration test for the cgfx-tools generated FX libraries.
//
// Contract under test: for every entry in fxlayout.toml, the bytes of its
// source appear in the packed image at exactly the address src/fxdata.h
// publishes, in the encoding the firmware's read path assumes:
//
//   * carray entries  - uint8_t initializers, literal byte order
//   * symbol entries  - typed tables (uint8_t / uint24_t / uint32_t) whose
//                       symbolic items are packed big-endian, which is the
//                       order FX::readIndexedUInt24() reassembles
//   * raw entries     - byte-for-byte copies of the generated .bin
//
// The decoders here are written from the binary format, independent of the
// packer's own encoders, so a codegen or packer regression shows up as a
// mismatch instead of two implementations agreeing on the same mistake.
//
// Usage: generated_libs_test <repo-root> [layout] [header] [image]

#include "../../fxdata/generated/flags.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../../src/engine/world/Chunk.hpp"
#include "../../src/creature/LevelCurve.hpp"
#include "../../src/engine/world/TileProps.hpp"

namespace {

struct Failure {
    std::string label;
    std::string detail;
};

class Report {
  public:
    void pass() { ++passes_; }

    void fail(const std::string &label, const std::string &detail) {
        failures_.push_back({label, detail});
    }

    int finish(const char *suite) const {
        for (const Failure &failure : failures_) {
            std::cout << "FAIL " << failure.label << "\n     " << failure.detail << "\n";
        }
        std::cout << suite << ": " << passes_ << " passed, " << failures_.size() << " failed\n";
        if (!failures_.empty()) {
            std::cout << "remedy: run make gen; a persistent mismatch is a codegen or packer defect\n";
            return 1;
        }
        std::cout << suite << ": PASS\n";
        return 0;
    }

  private:
    std::size_t passes_ = 0;
    std::vector<Failure> failures_;
};

std::optional<std::string> readFile(const std::string &path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return std::nullopt;
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

std::map<std::string, uint8_t> canonicalIds(const std::string &path, bool moves) {
    const auto contents = readFile(path);
    if (!contents) return {};
    std::map<std::string, uint8_t> result;
    int depth = 0;
    bool inString = false, escaped = false;
    std::size_t start = 0;
    for (std::size_t i = 0; i < contents->size(); ++i) {
        const char c = (*contents)[i];
        if (inString) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') inString = false;
            continue;
        }
        if (c == '"') { inString = true; continue; }
        if (c == '{') {
            if (depth++ == 0) start = i;
        } else if (c == '}' && --depth == 0) {
            const std::string object = contents->substr(start, i - start + 1);
            std::smatch name, id;
            const std::regex namePattern("\\\"name\\\"\\s*:\\s*\\\"([^\\\"]+)\\\"");
            const std::regex idPattern("\\\"id\\\"\\s*:\\s*([0-9]+)");
            if (std::regex_search(object, name, namePattern) &&
                std::regex_search(object, id, idPattern)) {
                result.emplace(name[1].str(), static_cast<uint8_t>(std::stoul(id[1].str())));
            }
        }
    }
    (void)moves;
    return result;
}

std::vector<std::vector<std::string>> csvRows(const std::string &path) {
    const auto contents = readFile(path);
    std::vector<std::vector<std::string>> rows;
    if (!contents) return rows;
    std::istringstream lines(*contents);
    std::string line;
    while (std::getline(lines, line)) {
        std::vector<std::string> row;
        std::istringstream columns(line);
        std::string cell;
        while (std::getline(columns, cell, ',')) row.push_back(cell);
        rows.push_back(std::move(row));
    }
    return rows;
}

std::optional<uint8_t> canonicalLookup(const std::map<std::string, uint8_t> &ids,
                                       const std::string &name, bool species) {
    auto exact = ids.find(name);
    if (exact != ids.end()) return exact->second;
    if (!species) return std::nullopt;
    for (const auto &[canonical, id] : ids) {
        if (canonical.size() != name.size()) continue;
        bool same = true;
        for (std::size_t i = 0; i < name.size(); ++i)
            if (std::tolower(static_cast<unsigned char>(canonical[i])) !=
                std::tolower(static_cast<unsigned char>(name[i]))) same = false;
        if (same) return id;
    }
    return std::nullopt;
}

struct AddressTable;
std::optional<uint32_t> resolve(const AddressTable &table, const std::string &name,
                                const std::string &space);

template <typename DecoderT>
void checkArenaCatalog(Report &report, const std::string &root, const AddressTable &addresses,
                       const std::string &image) {
    const auto descriptor = readFile(root + "/fxdata/generated/arena_demo.txt");
    const auto idsHeader = readFile(root + "/fxdata/generated/arena_demo_ids.hpp");
    if (!descriptor || !idsHeader) {
        report.fail("arena catalog", "missing generated descriptor or symbolic IDs; run make gen");
        return;
    }
    DecoderT decoder(*descriptor);
    const auto creatures = canonicalIds(root + "/data/json/creatures.json", false);
    if (creatures.empty()) {
        report.fail("arena catalog", "canonical creature source is missing/empty");
        return;
    }
    // Fold authored duel type names to the 5-bit attack mask bit order
    // [spirit, water, earth, fire, plant]; unknown/empty names are dropped.
    auto foldMask = [](const std::vector<std::string> &types) -> uint8_t {
        uint8_t mask = 0;
        for (const auto &t : types) {
            if (t == "spirit" || t == "elder") mask |= 1u;
            else if (t == "water" || t == "wind") mask |= 2u;
            else if (t == "earth") mask |= 4u;
            else if (t == "fire" || t == "lightning") mask |= 8u;
            else if (t == "plant") mask |= 16u;
        }
        return mask;
    };
    auto idConstant = [&](const std::string &name) -> std::optional<uint8_t> {
        std::smatch match;
        const std::regex pattern("constexpr uint8_t " + name + " = ([0-9]+);");
        if (!std::regex_search(*idsHeader, match, pattern)) return std::nullopt;
        return static_cast<uint8_t>(std::stoul(match[1].str()));
    };
    auto getArray = [&](const std::string &name) -> std::optional<std::vector<uint8_t>> {
        return decoder.carrayBytes(name);
    };
    auto checkImageRecord = [&](const std::string &symbol, const std::vector<uint8_t> &bytes) {
        const auto address = resolve(addresses, symbol, "ArenaDemoData");
        if (!address || *address + bytes.size() > image.size()) {
            report.fail("arena packed " + symbol, "missing address or record runs past payload");
            return;
        }
        if (!std::equal(bytes.begin(), bytes.end(), image.begin() + *address,
                        [](uint8_t expected, char actual) {
                            return expected == static_cast<uint8_t>(actual);
                        })) {
            report.fail("arena packed " + symbol, "descriptor bytes differ from packed image");
            return;
        }
        report.pass();
    };
    const std::array<std::string, 3> playerKeys{"blitz", "bulwark", "utility"};
    struct AuthoredPlayer { const char *species; const char *types[2]; };
    const std::array<std::array<AuthoredPlayer, 3>, 3> players{{
        {{{"ScrambleSnail", {"water", "plant"}}, {"ScatterCrab", {"earth", ""}}, {"bigsquid", {"water", ""}}}},
        {{{"rock", {"earth", "spirit"}}, {"ShatterCrab", {"earth", "fire"}}, {"item2", {"spirit", "water"}}}},
        {{{"bell", {"spirit", ""}}, {"hedge", {"plant", ""}}, {"cloud", {"water", "fire"}}}}
    }};
    std::vector<uint8_t> playerBytes;
    for (std::size_t t = 0; t < playerKeys.size(); ++t) {
        const auto symbolic = idConstant("player_" + playerKeys[t]);
        if (!symbolic || *symbolic != t) report.fail("arena player IDs", "symbolic player IDs are not contiguous");
        for (const auto &member : players[t]) {
            const auto species = canonicalLookup(creatures, member.species, true);
            if (!species) { report.fail("arena roster", "unknown canonical species " + std::string(member.species)); continue; }
            std::vector<std::string> types;
            for (const char *ty : member.types) if (ty[0] != '\0') types.push_back(ty);
            playerBytes.push_back(*species);
            playerBytes.push_back(24);
            playerBytes.push_back(foldMask(types));
        }
    }
    if (playerBytes.size() != 3 * 9) report.fail("arena player shape", "expected exactly three nine-byte player records");
    auto packedPlayers = getArray("playerMembers");
    if (!packedPlayers || *packedPlayers != playerBytes) report.fail("arena player order", "authored species/mask/level order differs from three-byte records");
    else report.pass();
    checkImageRecord("playerMembers", playerBytes);

    const std::array<std::string, 5> opponentKeys{"starter", "speed", "fortress", "tricks", "champion"};
    const std::array<std::array<const char *, 3>, 5> opponentSpecies{{
        {{"SkitterCrab","squid","SquibbleSnail"}}, {{"skimray","waggleworm","flitfly"}},
        {{"rock","ShatterCrab","BiggestSquid"}}, {{"bell","hedge","cloud"}},
        {{"ardu","dragon","skull"}}
    }};
    // biug.8: arena opponent teams bind keyed library entries in the map;
    // expected packed records derive from maps/world_map.json team_library.
    const auto mapText = readFile(root + "/maps/world_map.json");
    const std::array<std::string, 5> libraryKeys{"demo-starter", "demo-speed", "demo-fortress", "demo-tricks", "demo-champion"};
    auto libraryTeam = [&](const std::string &key) {
        std::vector<std::array<std::string, 3>> members;
        if (!mapText) return members;
        const auto at = mapText->find("\"" + key + "\"");
        if (at == std::string::npos) return members;
        // The demo teams share the library with presets and Tower opponents.
        // Limit the member scan to this entry regardless of which team follows.
        const auto start = mapText->find('{', at);
        if (start == std::string::npos) return members;
        std::size_t endAt = start + 1;
        int depth = 1;
        while (depth && endAt < mapText->size()) {
            const char c = (*mapText)[endAt++];
            if (c == '{') ++depth;
            if (c == '}') --depth;
        }
        const std::string slice = mapText->substr(start, endAt - start);
        const std::regex memberRe(R"regex(\{\s*"creature"\s*:\s*"([^"]+)",\s*"level"\s*:\s*(\d+),\s*"custom"\s*:\s*\[([^\]]*)\]\s*\})regex");
        const std::regex typeRe(R"regex("([^"]+)")regex");
        std::string rest = slice;
        std::smatch m;
        while (std::regex_search(rest, m, memberRe)) {
            const std::string creature = m[1].str();
            const std::string level = m[2].str();
            std::string joined;
            std::string typeRest = m[3].str();
            std::smatch tm;
            while (std::regex_search(typeRest, tm, typeRe)) {
                if (!joined.empty()) joined += ",";
                joined += tm[1].str();
                typeRest = tm.suffix().str();
            }
            members.push_back({creature, level, joined});
            rest = m.suffix().str();
        }
        return members;
    };
    const auto opponentsDescriptor = readFile(root + "/fxdata/generated/opponents.txt");
    std::optional<DecoderT> opponentDecoder;
    if (opponentsDescriptor) opponentDecoder.emplace(*opponentsDescriptor);
    const auto opts = opponentDecoder ? opponentDecoder->symbolBytes("opts", "", addresses) : std::nullopt;
    const auto packedTrainerIds = getArray("opponentTrainerIds");
    std::vector<uint8_t> trainers, speciesRows;
    for (std::size_t t = 0; t < opponentKeys.size(); ++t) {
        const auto teamId = idConstant("opponent_" + opponentKeys[t]);
        const auto trainerId = idConstant("trainer_" + opponentKeys[t]);
        if (!teamId || *teamId != t || !trainerId) report.fail("arena opponent IDs", "missing/noncontiguous generated symbolic opponent IDs");
        const uint8_t trainer = trainerId.value_or(255);
        trainers.push_back(trainer);
        std::array<uint8_t, 3> speciesIds{};
        for (std::size_t s = 0; s < 3; ++s) {
            const auto id = canonicalLookup(creatures, opponentSpecies[t][s], true);
            if (!id) report.fail("arena opponent species", "unknown canonical species " + std::string(opponentSpecies[t][s]));
            speciesIds[s] = id.value_or(0);
            speciesRows.push_back(speciesIds[s]);
        }
        const auto team = libraryTeam(libraryKeys[t]);
        if (team.size() != 3) {
            report.fail("arena trainer row", "catalog species triple has no authored team_library row");
            continue;
        }
        std::vector<uint8_t> expected;
        for (std::size_t s = 0; s < 3; ++s) {
            const auto id = canonicalLookup(creatures, team[s][0], true);
            if (!id || *id != speciesIds[s]) report.fail("arena trainer species", "team_library species differs from catalog order");
            expected.push_back(speciesIds[s]);
            if (team[s][1] != "24") report.fail("arena trainer level", "arena opponent is not level 24");
            expected.push_back(24);
            std::vector<std::string> types;
            std::stringstream stream(team[s][2]);
            std::string type;
            while (std::getline(stream, type, ',')) if (!type.empty()) types.push_back(type);
            expected.push_back(foldMask(types));
        }
        const auto seed = opponentDecoder ? opponentDecoder->carrayBytes(trainer == 0 ? "opponent_seeds" : "opponent_seed_" + std::to_string(trainer)) : std::nullopt;
        if (!seed || *seed != expected) report.fail("arena trainer record", "resolved opts row differs from canonical team_library records");
        else report.pass();
        if (opts && (static_cast<std::size_t>(trainer) + 1) * 3 <= opts->size()) {
            const std::size_t at = static_cast<std::size_t>(trainer) * 3;
            const uint32_t packedAddress = (uint32_t((*opts)[at]) << 16) | (uint32_t((*opts)[at + 1]) << 8) | (*opts)[at + 2];
            const std::string target = trainer == 0 ? "opponent_seeds" : "opponent_seed_" + std::to_string(trainer);
            const auto expectedAddress = resolve(addresses, target, "");
            if (!expectedAddress || packedAddress != *expectedAddress) report.fail("arena opts resolution", "trainer ID does not resolve the existing opts address table");
            else report.pass();
        } else report.fail("arena opts resolution", "trainer index exceeds existing opts table");
    }
    if (!packedTrainerIds || *packedTrainerIds != trainers) report.fail("arena trainer IDs", "catalog trainer IDs differ from symbolic IDs");
    else report.pass();
    if (speciesRows.size() != 15) report.fail("arena species shape", "expected five three-species opponent rows");
    auto packedSpecies = getArray("opponentSpecies");
    if (!packedSpecies || *packedSpecies != speciesRows) report.fail("arena species rows", "opponentSpecies does not match canonical roster rows");
    else report.pass();
    checkImageRecord("opponentTrainerIds", trainers);
    checkImageRecord("opponentSpecies", speciesRows);

    const std::array<std::string, 3> playerLabels{"Blitz", "Bulwark", "Utility"};
    const std::array<std::string, 5> opponentLabels{"Starter", "Speed", "Fortress", "Tricks", "Champion"};
    auto checkLabels = [&](const std::string &table, const std::vector<std::string> &labels,
                           const std::string &widthTable) {
        const auto addressTable = decoder.symbolBytes(table, "ArenaDemoData", addresses);
        const auto widths = getArray(widthTable);
        if (!addressTable || addressTable->size() != labels.size() * 3 || !widths || widths->size() != labels.size()) {
            report.fail("arena labels " + table, "label address/width table cardinality mismatch");
            return;
        }
        for (std::size_t i = 0; i < labels.size(); ++i) {
            const std::string key = (table == "playerLabels" ? "player_" : "opponent_") +
                                    (table == "playerLabels" ? playerKeys[i] : opponentKeys[i]);
            const auto labelAddress = resolve(addresses, key, "ArenaDemoData");
            const uint32_t encoded = (uint32_t((*addressTable)[i * 3]) << 16) |
                                     (uint32_t((*addressTable)[i * 3 + 1]) << 8) |
                                     (*addressTable)[i * 3 + 2];
            const std::string labelSymbol = (table == "playerLabels" ? "player_" : "opponent_") +
                                            (table == "playerLabels" ? playerKeys[i] : opponentKeys[i]);
            const auto bitmap = getArray(labelSymbol);
            const uint8_t expectedWidth = static_cast<uint8_t>(labels[i].size() * 5);
            if (!labelAddress || encoded != *labelAddress || (*widths)[i] != expectedWidth ||
                !bitmap || bitmap->size() != static_cast<std::size_t>(expectedWidth) * 2) {
                report.fail("arena label " + labels[i], "symbol address, 5-pixel glyph width, or two headerless 8px frames mismatch");
                continue;
            }
            if (*labelAddress + bitmap->size() > image.size() ||
                !std::equal(bitmap->begin(), bitmap->end(), image.begin() + *labelAddress,
                            [](uint8_t expected, char actual) {
                                return expected == static_cast<uint8_t>(actual);
                            })) {
                std::size_t mismatch = 0;
                while (mismatch < bitmap->size() && *labelAddress + mismatch < image.size() &&
                       (*bitmap)[mismatch] == static_cast<uint8_t>(image[*labelAddress + mismatch])) ++mismatch;
                report.fail("arena label " + labels[i], "bitmap mismatch at " + std::to_string(mismatch) +
                    " address=" + std::to_string(*labelAddress) + " bytes=" + std::to_string(bitmap->size()) +
                    " image=" + std::to_string(image.size()));
                continue;
            }
            report.pass();
        }
        checkImageRecord(table, *addressTable);
        checkImageRecord(widthTable, *widths);
    };
    checkLabels("playerLabels", {playerLabels.begin(), playerLabels.end()}, "playerLabelWidths");
    checkLabels("opponentLabels", {opponentLabels.begin(), opponentLabels.end()}, "opponentLabelWidths");
}

// ---------------------------------------------------------------------------
// src/fxdata.h address table
// ---------------------------------------------------------------------------

// Keys match what the packer resolves against: namespaced fields are joined
// with "::", top-level fields stay bare.
struct AddressTable {
    std::map<std::string, uint32_t> qualified;
    // The packer (inherited from fxdata-build.py) resolves an unqualified
    // reference to the *first* declaration with that name even when that
    // declaration is namespaced, so `attackText` in a table means
    // MenuFXData::attackText rather than the later top-level attackText.
    std::map<std::string, uint32_t> firstByName;
};

AddressTable parseAddresses(const std::string &header) {
    AddressTable table;
    std::vector<std::string> scope;
    std::istringstream lines(header);
    std::string line;
    while (std::getline(lines, line)) {
        std::istringstream tokens(line);
        std::string first;
        tokens >> first;
        if (first == "namespace") {
            std::string name;
            tokens >> name;
            if (!name.empty()) scope.push_back(name);
            continue;
        }
        if (first == "}" && !scope.empty()) {
            scope.pop_back();
            continue;
        }
        if (first != "constexpr") continue;

        std::string type, name, equals, value;
        tokens >> type >> name >> equals >> value;
        if (type != "uint24_t" || equals != "=") continue;
        if (!value.empty() && value.back() == ';') value.pop_back();
        // FX_* are section sizes and save_* are save-relative offsets.
        if (name.rfind("FX_", 0) == 0 || name.rfind("save_", 0) == 0) continue;

        std::string key;
        for (const std::string &component : scope) key += component + "::";
        key += name;
        const auto address = static_cast<uint32_t>(std::stoul(value, nullptr, 0));
        table.qualified[key] = address;
        table.firstByName.emplace(name, address);
    }
    return table;
}

// Mirrors the packer's lookup order: qualified, namespace-local, first
// declaration of that name, then a unique unqualified suffix.
std::optional<uint32_t> resolve(const AddressTable &table, const std::string &name,
                                const std::string &space) {
    if (name.find("::") != std::string::npos) {
        auto found = table.qualified.find(name);
        if (found != table.qualified.end()) return found->second;
        return std::nullopt;
    }
    if (!space.empty()) {
        auto found = table.qualified.find(space + "::" + name);
        if (found != table.qualified.end()) return found->second;
    }
    auto found = table.firstByName.find(name);
    if (found != table.firstByName.end()) return found->second;

    std::optional<uint32_t> unique;
    for (const auto &[key, value] : table.qualified) {
        const std::size_t separator = key.rfind("::");
        const std::string suffix = separator == std::string::npos ? key : key.substr(separator + 2);
        if (suffix != name) continue;
        if (unique) return std::nullopt; // ambiguous
        unique = value;
    }
    return unique;
}

// ---------------------------------------------------------------------------
// fxlayout.toml entries
// ---------------------------------------------------------------------------

struct Entry {
    std::string name;
    std::string space;
    std::string kind; // raw | carray | symbol | image
    std::string path;
    std::string symbol;

    std::string key() const { return space.empty() ? name : space + "::" + name; }
};

std::vector<std::string> quotedValues(const std::string &line) {
    std::vector<std::string> values;
    std::size_t position = 0;
    while ((position = line.find('"', position)) != std::string::npos) {
        const std::size_t end = line.find('"', position + 1);
        if (end == std::string::npos) break;
        values.push_back(line.substr(position + 1, end - position - 1));
        position = end + 1;
    }
    return values;
}

std::vector<Entry> parseLayout(const std::string &layout) {
    std::vector<Entry> entries;
    bool inEntry = false;
    Entry current;
    auto flush = [&]() {
        if (!current.name.empty()) entries.push_back(current);
        current = Entry{};
    };

    std::istringstream lines(layout);
    std::string line;
    while (std::getline(lines, line)) {
        const std::size_t start = line.find_first_not_of(" \t");
        const std::string trimmed = start == std::string::npos ? "" : line.substr(start);
        if (trimmed.rfind("[[entry]]", 0) == 0) {
            flush();
            inEntry = true;
            continue;
        }
        if (!trimmed.empty() && trimmed[0] == '[') {
            flush();
            inEntry = false;
            continue;
        }
        if (!inEntry) continue;

        const std::vector<std::string> values = quotedValues(trimmed);
        if (trimmed.rfind("name", 0) == 0 && trimmed.rfind("namespace", 0) != 0) {
            if (!values.empty()) current.name = values[0];
            continue;
        }
        if (trimmed.rfind("namespace", 0) == 0) {
            if (!values.empty()) current.space = values[0];
            continue;
        }
        if (trimmed.rfind("source", 0) != 0) continue;

        if (trimmed.find("carray") != std::string::npos) {
            current.kind = "carray";
        } else if (trimmed.find("symbol") != std::string::npos) {
            current.kind = "symbol";
        } else if (trimmed.find("image") != std::string::npos) {
            current.kind = "image";
        } else if (trimmed.find("raw") != std::string::npos) {
            current.kind = "raw";
        }
        if (!values.empty()) current.path = values[0];
        if (values.size() > 1) current.symbol = values[1];
    }
    flush();
    return entries;
}

// ---------------------------------------------------------------------------
// Source decoders
// ---------------------------------------------------------------------------

class Decoder {
  public:
    explicit Decoder(const std::string &source) : source_(source) {}

    const std::string &error() const { return error_; }

    // All uint8_t initializers, or just the named one.
    std::optional<std::vector<uint8_t>> carrayBytes(const std::string &symbol) {
        bytes_.clear();
        position_ = 0;
        found_ = false;
        while (position_ < source_.size()) {
            skipBlanks();
            if (position_ >= source_.size()) break;
            if (current() == '"') {
                if (!skipString()) return std::nullopt;
                continue;
            }
            if (isIdentifierStart(current())) {
                const std::string identifier = readIdentifier();
                if (identifier == "uint8_t") {
                    if (!carrayDeclaration(symbol)) return std::nullopt;
                    if (!symbol.empty() && found_) return bytes_;
                }
                continue;
            }
            ++position_;
        }
        if (!symbol.empty() && !found_) {
            error_ = "symbol " + symbol + " not found";
            return std::nullopt;
        }
        return bytes_;
    }

    // One typed declaration, packed big-endian at its declaration width.
    std::optional<std::vector<uint8_t>> symbolBytes(const std::string &symbol,
                                                    const std::string &space,
                                                    const AddressTable &addresses) {
        bytes_.clear();
        position_ = 0;
        found_ = false;
        while (position_ < source_.size()) {
            skipBlanks();
            if (position_ >= source_.size()) break;
            if (current() == '"') {
                if (!skipString()) return std::nullopt;
                continue;
            }
            if (!isIdentifierStart(current())) {
                ++position_;
                continue;
            }
            const std::size_t identifierStart = position_;
            const std::string identifier = readQualifiedIdentifier();

            // An untyped assignment is packed as a uint24_t table.
            if (identifier == symbol) {
                skipBlanks();
                if (position_ < source_.size() && current() == '=') {
                    ++position_;
                    found_ = true;
                    if (!typedInitializer(3, space, addresses)) return std::nullopt;
                    return bytes_;
                }
                continue;
            }

            const std::size_t width = declarationWidth(identifier);
            if (width == 0) continue;

            skipBlanks();
            while (position_ < source_.size() && (current() == '[' || current() == ']')) {
                ++position_;
                skipBlanks();
            }
            if (position_ >= source_.size() || !isIdentifierStart(current())) {
                position_ = identifierStart + identifier.size();
                continue;
            }
            const std::string name = readIdentifier();
            if (name != symbol) continue;

            while (position_ < source_.size() && current() != '=') ++position_;
            if (position_ >= source_.size()) {
                error_ = "symbol " + symbol + " has no initializer";
                return std::nullopt;
            }
            ++position_;
            found_ = true;
            if (!typedInitializer(width, space, addresses)) return std::nullopt;
            return bytes_;
        }
        error_ = "symbol " + symbol + " not found";
        return std::nullopt;
    }

  private:
    static bool isIdentifierStart(char c) {
        return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    }
    static bool isIdentifier(char c) { return isIdentifierStart(c) || (c >= '0' && c <= '9'); }
    static bool isDigit(char c) { return c >= '0' && c <= '9'; }
    static bool isHex(char c) {
        return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    }

    char current() const { return source_[position_]; }
    bool starts(const char *text) const { return source_.compare(position_, strlenOf(text), text) == 0; }
    static std::size_t strlenOf(const char *text) {
        std::size_t length = 0;
        while (text[length] != '\0') ++length;
        return length;
    }

    void skipBlanks() {
        while (position_ < source_.size()) {
            while (position_ < source_.size() &&
                   (current() == ' ' || current() == '\t' || current() == '\n' ||
                    current() == '\r' || current() == '\f' || current() == '\v')) {
                ++position_;
            }
            if (starts("//")) {
                position_ += 2;
                while (position_ < source_.size() && current() != '\n') ++position_;
                continue;
            }
            if (starts("/*")) {
                position_ += 2;
                while (position_ < source_.size() && !starts("*/")) ++position_;
                position_ = std::min(position_ + 2, source_.size());
                continue;
            }
            return;
        }
    }

    // Skip spaces, tabs, and comments only. Returns true when the line ends
    // first, leaving the position on the newline.
    bool skipBlanksToLineEnd() {
        while (position_ < source_.size()) {
            const char byte = current();
            if (byte == '\n') return true;
            if (byte == ' ' || byte == '\t' || byte == '\r' || byte == '\f' || byte == '\v') {
                ++position_;
                continue;
            }
            if (starts("//")) {
                position_ += 2;
                while (position_ < source_.size() && current() != '\n') ++position_;
                return true;
            }
            if (starts("/*")) {
                position_ += 2;
                while (position_ < source_.size() && !starts("*/")) ++position_;
                position_ = std::min(position_ + 2, source_.size());
                continue;
            }
            return false;
        }
        return true;
    }

    std::string readIdentifier() {        const std::size_t start = position_;
        ++position_;
        while (position_ < source_.size() && isIdentifier(current())) ++position_;
        return source_.substr(start, position_ - start);
    }

    std::string readQualifiedIdentifier() {
        std::string name = readIdentifier();
        while (position_ + 1 < source_.size() && current() == ':' && source_[position_ + 1] == ':') {
            position_ += 2;
            if (position_ >= source_.size() || !isIdentifierStart(current())) return name;
            name += "::" + readIdentifier();
        }
        return name;
    }

    std::optional<uint32_t> readNumber() {
        const bool hexadecimal = starts("0x") || starts("0X");
        const bool binary = starts("0b") || starts("0B");
        const std::size_t start = position_;
        if (hexadecimal || binary) position_ += 2;
        const std::size_t digits = position_;
        while (position_ < source_.size() &&
               (hexadecimal ? isHex(current()) : isDigit(current()))) {
            ++position_;
        }
        if (position_ == digits) {
            error_ = "invalid numeric literal";
            return std::nullopt;
        }
        const std::string literal = source_.substr(digits, position_ - digits);
        const int base = hexadecimal ? 16 : (binary ? 2 : 10);
        (void)start;
        return static_cast<uint32_t>(std::stoul(literal, nullptr, base));
    }

    bool skipString() {
        ++position_;
        while (position_ < source_.size()) {
            const char byte = source_[position_++];
            if (byte == '"') return true;
            if (byte == '\\') ++position_;
        }
        error_ = "unterminated string literal";
        return false;
    }

    bool decodeString() {
        ++position_;
        while (position_ < source_.size()) {
            const char byte = source_[position_++];
            if (byte == '"') return true;
            if (byte != '\\') {
                bytes_.push_back(static_cast<uint8_t>(byte));
                continue;
            }
            if (position_ >= source_.size()) break;
            const char escape = source_[position_++];
            switch (escape) {
                case '0': bytes_.push_back(0); break;
                case 'n': bytes_.push_back('\n'); break;
                case 'r': bytes_.push_back('\r'); break;
                case 't': bytes_.push_back('\t'); break;
                case '\\': bytes_.push_back('\\'); break;
                case '"': bytes_.push_back('"'); break;
                case 'x': {
                    if (position_ + 1 >= source_.size() || !isHex(source_[position_]) ||
                        !isHex(source_[position_ + 1])) {
                        error_ = "invalid \\x escape";
                        return false;
                    }
                    const std::string digits = source_.substr(position_, 2);
                    position_ += 2;
                    bytes_.push_back(static_cast<uint8_t>(std::stoul(digits, nullptr, 16)));
                    break;
                }
                default:
                    error_ = std::string("unknown string escape \\") + escape;
                    return false;
            }
        }
        error_ = "unterminated string literal";
        return false;
    }

    bool carrayDeclaration(const std::string &symbol) {
        skipBlanks();
        if (position_ >= source_.size() || !isIdentifierStart(current())) {
            error_ = "uint8_t declaration must name an identifier";
            return false;
        }
        const std::string name = readIdentifier();
        while (true) {
            skipBlanks();
            if (position_ >= source_.size() || current() == ';') return true;
            if (current() == '=') {
                ++position_;
                skipBlanks();
                // A non-matching declaration is skipped without inspecting its
                // initializer, so unrelated forms in the same file cannot fail
                // the lookup (e.g. `uint8_t m1submapcount = 1`).
                if (!symbol.empty() && name != symbol) return true;
                found_ = true;
                if (position_ >= source_.size()) {
                    error_ = "unterminated uint8_t declaration";
                    return false;
                }
                if (current() == '{') return bracedBytes(true);
                if (current() == '"') return stringInitializer(true);
                error_ = "uint8_t initializer must start with '{' or a string literal";
                return false;
            }
            if (current() == '"') {
                if (!skipString()) return false;
            } else {
                ++position_;
            }
        }
    }

    bool bracedBytes(bool keep) {
        std::size_t depth = 0;
        while (true) {
            skipBlanks();
            if (position_ >= source_.size()) {
                error_ = "unterminated uint8_t initializer";
                return false;
            }
            const char byte = current();
            if (byte == '{') {
                ++depth;
                ++position_;
                continue;
            }
            if (byte == '}') {
                --depth;
                ++position_;
                if (depth == 0) return true;
                continue;
            }
            if (byte == '"') {
                if (!(keep ? decodeString() : skipString())) return false;
                continue;
            }
            if (isDigit(byte)) {
                const std::optional<uint32_t> value = readNumber();
                if (!value) return false;
                if (*value > 0xff) {
                    error_ = "value out of byte range in uint8_t initializer";
                    return false;
                }
                if (keep) bytes_.push_back(static_cast<uint8_t>(*value));
                continue;
            }
            if (byte == ',') {
                ++position_;
                continue;
            }
            if (isIdentifierStart(byte)) {
                error_ = "unsupported symbolic value " + readIdentifier() + " in uint8_t initializer";
                return false;
            }
            error_ = std::string("invalid byte '") + byte + "' in uint8_t initializer";
            return false;
        }
    }

    bool stringInitializer(bool keep) {
        if (!(keep ? decodeString() : skipString())) return false;
        while (true) {
            skipBlanks();
            if (position_ >= source_.size() || current() == ';') return true;
            if (current() != '"') return true;
            if (!(keep ? decodeString() : skipString())) return false;
        }
    }

    bool typedInitializer(std::size_t width, const std::string &space,
                          const AddressTable &addresses) {
        std::size_t depth = 0;
        bool braced = false;
        while (true) {
            // Outside braces the declaration ends at the newline, matching the
            // packer, so `uint8_t m1submapcount = 1` takes only its own value.
            if (!braced && skipBlanksToLineEnd()) return true;
            skipBlanks();
            if (position_ >= source_.size()) {
                if (!braced) return true;
                error_ = "unterminated typed initializer";
                return false;
            }
            const char byte = current();
            if (byte == '{') {
                braced = true;
                ++depth;
                ++position_;
                continue;
            }
            if (byte == '}') {
                --depth;
                ++position_;
                if (depth == 0) return true;
                continue;
            }
            if (byte == ';') {
                if (!braced) return true;
                ++position_;
                continue;
            }
            if (byte == ',') {
                ++position_;
                continue;
            }
            if (isDigit(byte)) {
                const std::optional<uint32_t> value = readNumber();
                if (!value) return false;
                pushBigEndian(*value, width);
                continue;
            }
            if (isIdentifierStart(byte)) {
                const std::string name = readQualifiedIdentifier();
                const std::optional<uint32_t> value = resolve(addresses, name, space);
                if (!value) {
                    error_ = "unresolved symbolic offset " + name;
                    return false;
                }
                pushBigEndian(*value, width);
                continue;
            }
            error_ = std::string("unexpected '") + byte + "' in typed initializer";
            return false;
        }
    }

    void pushBigEndian(uint32_t value, std::size_t width) {
        for (std::size_t index = width; index >= 1; --index) {
            bytes_.push_back(static_cast<uint8_t>((value >> ((index - 1) * 8)) & 0xff));
        }
    }

    static std::size_t declarationWidth(const std::string &identifier) {
        if (identifier == "uint8_t") return 1;
        if (identifier == "uint24_t") return 3;
        if (identifier == "uint32_t") return 4;
        return 0;
    }

    const std::string &source_;
    std::size_t position_ = 0;
    std::vector<uint8_t> bytes_;
    std::string error_;
    bool found_ = false;
};

std::string describeMismatch(const std::vector<uint8_t> &expected, const std::string &image,
                             uint32_t address) {
    std::ostringstream detail;
    detail << expected.size() << " bytes at 0x" << std::hex << std::uppercase << address
           << std::dec << " differ:";
    std::size_t reported = 0;
    for (std::size_t index = 0; index < expected.size() && reported < 4; ++index) {
        const auto actual = static_cast<uint8_t>(image[address + index]);
        if (actual == expected[index]) continue;
        detail << " [+" << index << "] image=" << static_cast<int>(actual)
               << " source=" << static_cast<int>(expected[index]);
        ++reported;
    }
    return detail.str();
}

// Byte parity alone cannot detect a generator dropping authored properties
// from both the raw source and the image. Pin real map cells independently
// of their generated values, just as the device tile suite does.
void checkAuthoredTiles(Report &report, const std::vector<uint8_t> &source,
                       const std::string &image, uint32_t address) {
    struct Cell {
        const char *name;
        uint16_t x, y, gid;
        uint8_t properties;
    };
    const Cell cells[] = {
        {"north floor", 78, 75, 59, TileProps::PROP_WALKABLE},
        {"spawn floor", 78, 76, 57, TileProps::PROP_WALKABLE},
        {"west wall", 74, 73, 45, 0},
        {"Gran Dot", 77, 73, 1008, 0},
        {"trail grass", 67, 76, 338, TileProps::PROP_WALKABLE | TileProps::PROP_ENCOUNTER},
    };
    for (const Cell &cell : cells) {
        const std::string label = std::string("authored tile ") + cell.name;
        const std::size_t offset =
            (static_cast<std::size_t>(cell.y) * Chunk::MAP_WIDTH_TILES + cell.x) * 2;
        if (offset + 2 > source.size() || address + offset + 2 > image.size()) {
            report.fail(label, "tile word runs past raw map or packed image");
            continue;
        }
        const uint16_t raw = source[offset] | (uint16_t(source[offset + 1]) << 8);
        const uint16_t packed = static_cast<uint8_t>(image[address + offset]) |
            (uint16_t(static_cast<uint8_t>(image[address + offset + 1])) << 8);
        const uint16_t authored = TileProps::packTile(cell.gid, cell.properties);
        if (raw == packed && TileProps::tileId(packed) == cell.gid &&
            TileProps::tileProps(packed) == cell.properties) {
            report.pass();
        } else {
            std::ostringstream detail;
            detail << "(" << cell.x << ',' << cell.y << ") expected=0x" << std::hex
                   << authored << " raw=0x" << raw << " packed=0x" << packed;
            report.fail(label, detail.str());
        }
    }
}

// Decode the packed ground without warps. The guide, box and clue sign should
// be approachable safely. The lower Trail skirts the grass by the box.
void checkSpawnReachability(Report &report, const std::string &image, uint32_t address) {
    constexpr int START_X = 78, START_Y = 76;
    constexpr int BOX_X = 68, BOX_Y = 75;
    constexpr int SIGN_X = 81, SIGN_Y = 73;
    constexpr int WIDTH = Chunk::MAP_WIDTH_TILES, HEIGHT = Chunk::MAP_HEIGHT_TILES;
    constexpr std::size_t TOWN_CELLS = 205; // Includes the two new path tiles south of the west box.
    const int neighbours[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};

    auto wordAt = [&](int x, int y) -> uint16_t {
        const std::size_t offset = (static_cast<std::size_t>(y) * WIDTH + x) * 2;
        return static_cast<uint8_t>(image[address + offset]) |
               (uint16_t(static_cast<uint8_t>(image[address + offset + 1])) << 8);
    };
    // Same predicate WorldCollision::canEnter derives: an empty GID is blocked
    // even if a walkable property bit is present.
    auto walkableAt = [&](int x, int y) -> bool {
        const uint16_t word = wordAt(x, y);
        return TileProps::tileId(word) != 0 &&
               TileProps::hasTileProp(word, TileProps::PROP_WALKABLE);
    };

    // Each house connects directly to a lookout. Check the path in both
    // directions, the side inspections and the only approach to its guide.
    for (const auto &landing : std::vector<std::pair<int,int>>{
            {11,177}, {27,177}, {11,193}, {27,193}, {43,193}, {59,193}, {83,193}}) {
        const int x = landing.first + 8, y = landing.second;
        auto safe = [&](int col, int row) {
            return walkableAt(col, row) &&
                   !TileProps::hasTileProp(wordAt(col, row), TileProps::PROP_ENCOUNTER);
        };
        bool clear = !walkableAt(x, y+1) && !walkableAt(x-1, y+1) &&
                     !walkableAt(x+1, y+1) && !walkableAt(x, y+2);
        for (int col = x-8; col <= x; ++col) clear &= safe(col, y);
        for (int row = y-3; row < y; ++row) clear &= safe(x, row);
        for (int col = x-2; col <= x+2; ++col) clear &= safe(col, y-3);
        if (clear) report.pass();
        else report.fail("House lookout", "unsafe path near x=" + std::to_string(x) +
                         " y=" + std::to_string(y));
    }

    // Fishing uses an on-face script. Only the end of the pier should
    // touch the fish, so a player on the bank cannot cast from the side.
    int fishingSpots = 0;
    for (int y = 1; y < HEIGHT - 1; ++y) {
        for (int x = 1; x < WIDTH - 1; ++x) {
            if (TileProps::tileId(wordAt(x, y)) != 119) continue;
            ++fishingSpots;
            if (TileProps::tileId(wordAt(x, y + 1)) == 998 && walkableAt(x, y + 1) &&
                !TileProps::hasTileProp(wordAt(x, y + 1), TileProps::PROP_ENCOUNTER) &&
                !walkableAt(x, y) && !walkableAt(x, y - 1) &&
                !walkableAt(x - 1, y) && !walkableAt(x + 1, y))
                report.pass();
            else
                report.fail("fishing pier approach", std::to_string(x) + "," + std::to_string(y));
        }
    }
    if (fishingSpots == 6) report.pass();
    else report.fail("fishing spots", "expected six fish tiles");

    const uint16_t spawn = wordAt(START_X, START_Y);
    if (TileProps::tileId(spawn) == 57 &&
        TileProps::hasTileProp(spawn, TileProps::PROP_WALKABLE) &&
        !TileProps::hasTileProp(spawn, TileProps::PROP_ENCOUNTER))
        report.pass();
    else
        report.fail("town spawn", "(78,76) must be the walkable safe floor");

    int openNeighbours = 0;
    for (const auto &n : neighbours)
        if (walkableAt(START_X + n[0], START_Y + n[1])) ++openNeighbours;
    if (openNeighbours > 0)
        report.pass();
    else
        report.fail("town spawn neighbour", "(78,76) has no walkable neighbour");

    const uint16_t box = wordAt(BOX_X, BOX_Y);
    if (TileProps::tileId(box) == 545 &&
        TileProps::hasTileProp(box, TileProps::PROP_SPARE) &&
        !TileProps::hasTileProp(box, TileProps::PROP_WALKABLE) &&
        walkableAt(BOX_X, BOX_Y + 1))
        report.pass();
    else
        report.fail("meadow lure box", "(68,75) spare prop or its (68,76) approach changed");

    const uint16_t sign = wordAt(SIGN_X, SIGN_Y);
    if (TileProps::tileId(sign) == 776 &&
        !walkableAt(SIGN_X, SIGN_Y) &&
        walkableAt(SIGN_X, SIGN_Y + 1))
        report.pass();
    else
        report.fail("town clue sign", "(81,73) sign or its (81,74) approach changed");

    const uint16_t boarding = wordAt(41, 74);
    if (TileProps::tileId(boarding) == 56 &&
        TileProps::hasTileProp(boarding, TileProps::PROP_WALKABLE) &&
        !TileProps::hasTileProp(boarding, TileProps::PROP_ENCOUNTER) &&
        walkableAt(42, 74))
        report.pass();
    else
        report.fail("town boarding mark", "(41,74) bridge or its (42,74) approach changed");

    auto search = [&](int sx, int sy, bool safeOnly) {
        std::vector<char> visited(static_cast<std::size_t>(WIDTH) * HEIGHT, 0);
        std::vector<uint16_t> queue;
        queue.reserve(TOWN_CELLS + 1);
        auto key = [&](int x, int y) { return static_cast<std::size_t>(y) * WIDTH + x; };
        auto push = [&](int x, int y) {
            visited[key(x, y)] = 1;
            queue.push_back(static_cast<uint16_t>((y << 8) | x));
        };
        push(sx, sy);
        for (std::size_t head = 0; head < queue.size(); ++head) {
            const int x = queue[head] & 0xFF;
            const int y = queue[head] >> 8;
            for (const auto &n : neighbours) {
                const int nx = x + n[0], ny = y + n[1];
                if (nx < 0 || ny < 0 || nx >= WIDTH || ny >= HEIGHT) continue;
                if (visited[key(nx, ny)] || !walkableAt(nx, ny)) continue;
                if (safeOnly && TileProps::hasTileProp(wordAt(nx, ny), TileProps::PROP_ENCOUNTER))
                    continue;
                push(nx, ny);
            }
        }
        return queue;
    };
    auto reached = [](const std::vector<uint16_t> &visited, int x, int y) {
        return std::find(visited.begin(), visited.end(),
                         static_cast<uint16_t>((y << 8) | x)) != visited.end();
    };

    const std::vector<uint16_t> fromStart = search(START_X, START_Y, false);
    if (fromStart.size() == TOWN_CELLS)
        report.pass();
    else
        report.fail("town and Trail cell count",
                    "reachable cells from (78,76) = " + std::to_string(fromStart.size()) +
                    " expected " + std::to_string(TOWN_CELLS));
    const auto safe = search(START_X, START_Y, true);
    if (reached(safe, BOX_X, BOX_Y + 1) && reached(safe, SIGN_X, SIGN_Y + 1) &&
        reached(safe, 81, 76) && reached(safe, 85, 69))
        report.pass();
    else
        report.fail("town approaches", "guide, pier, box and clue sign must be reachable without grass");

    if (reached(safe, 44, 74) && reached(safe, 41, 74) && reached(safe, 47, 70) &&
        reached(fromStart, 67, 76) && reached(fromStart, 66, 76) &&
        !reached(safe, 67, 76) && !reached(safe, 66, 76))
        report.pass();
    else
        report.fail("Trail grass", "keep optional grass north of a safe way to the club, clinic and bridge");

    if (!reached(fromStart, 39, 74) && !reached(fromStart, 38, 74))
        report.pass();
    else
        report.fail("Bay crossing", "ordinary steps bypass the locked bridge");

    const std::vector<uint16_t> fromBox = search(BOX_X, BOX_Y + 1, true);
    if (reached(fromBox, START_X, START_Y))
        report.pass();
    else
        report.fail("town return path", "(68,76) cannot reach the (78,76) spawn");

    // Map word ABI: GID 0 stays the empty sentinel and GID 255 stays a real id.
    const uint16_t emptyWord = TileProps::packTile(0, TileProps::PROP_WALKABLE);
    const uint16_t id255Word = TileProps::packTile(255, TileProps::PROP_ENCOUNTER);
    if (TileProps::tileId(emptyWord) == 0 && TileProps::tileId(id255Word) == 255 &&
        TileProps::tileProps(id255Word) == TileProps::PROP_ENCOUNTER)
        report.pass();
    else
        report.fail("map word abi", "GID 0/255 edge behavior or the packed word encoding changed");
}

// ---------------------------------------------------------------------------
// Open Bay packed runtime/roster coverage (mirrors the surviving live JS
// roster/contract checks on the packed cart; missing/duplicated entries fail).
// ---------------------------------------------------------------------------
bool checkOpenBayCoverage(const std::vector<uint8_t> &data,
                          const AddressTable &addresses, std::string &error) {
    auto address = [&](const char *name) -> std::optional<uint32_t> {
        return resolve(addresses, name, "");
    };
    const auto mapData = address("map_data");
    const auto tables = address("EncounterFXData::tables");
    const auto drawPair = address("Rewards::drawPair");
    const auto encounterRows = address("encounter_rows");
    const auto siteId = address("Stations::siteId");
    const auto siteX = address("Stations::siteX");
    const auto siteY = address("Stations::siteY");
    const auto groupMask = address("Stations::groupMask");
    const auto scripts = address("scripts");
    const auto routes = address("lureRoutes");
    const auto fieldDefs = address("FieldSources::fieldSourceDefs");
    const auto fieldTables = address("FieldSources::fieldSourceTables");
    const auto fieldChoices = address("FieldSources::fieldChoices");
    if (!scripts || !mapData || !tables || !drawPair || !encounterRows || !siteId ||
        !siteX || !siteY || !groupMask || !routes || !fieldDefs ||
        !fieldTables || !fieldChoices) {
        error = "Open Bay packed symbols missing from fxdata.h";
        return false;
    }
    auto inside = [&](uint32_t at, std::size_t length) {
        return static_cast<std::size_t>(at) + length <= data.size();
    };
    auto tile = [&](uint16_t x, uint16_t y) -> uint16_t {
        const uint32_t chunk = (static_cast<uint32_t>(y) >> 2) * 32u +
                               (static_cast<uint32_t>(x) >> 3);
        const uint32_t offset = chunk * 64u +
            ((static_cast<uint32_t>(y) & 3u) * 8u +
             (static_cast<uint32_t>(x) & 7u)) * 2u;
        const uint32_t at = *mapData + offset;
        return static_cast<uint16_t>((static_cast<uint16_t>(data[at]) << 8) |
                                     data[at + 1]);
    };
    if (!inside(*encounterRows, 2048u * 16u) || !inside(*tables, 7u * 5u * 12u) ||
        !inside(*drawPair, 256) || !inside(*routes, 38 * 5) ||
        !inside(*fieldDefs, 44) || !inside(*fieldTables, 192) || !inside(*fieldChoices, 11 * 16)) {
        error = "Open Bay packed table runs past image";
        return false;
    }

    std::set<uint8_t> lures;
    for (uint8_t i = 0; i < 10; ++i) {
        const uint8_t id = data[*tables + i];
        if (id >= 128) continue;
        const uint32_t draw = *drawPair + static_cast<uint32_t>(id) * 2u;
        if (data[draw + 1] > 0) lures.insert(data[draw]);
    }
    const std::set<uint8_t> expectedLures{2, 5, 8, 11};
    if (lures != expectedLures) {
        error = "base table draw-pair materials are not the four common lures";
        return false;
    }

    std::set<std::string> wild;
    for (uint16_t chunk = 0; chunk < 2048; ++chunk) {
        const uint32_t row = *encounterRows + static_cast<uint32_t>(chunk) * 16u;
        if (data[row + 13] != 1) continue;
        for (uint8_t slot = 0; slot < 32; ++slot) {
            const uint32_t at = *mapData + static_cast<uint32_t>(chunk) * 64u +
                                static_cast<uint32_t>(slot) * 2u;
            const uint16_t word = static_cast<uint16_t>(
                (static_cast<uint16_t>(data[at]) << 8) | data[at + 1]);
            if ((word & 0x4400u) != 0x4400u) continue;
            wild.insert(std::string(reinterpret_cast<const char *>(&data[row]), 12));
            break;
        }
    }

    const std::vector<std::vector<uint8_t>> regional = {
        {},
        {40, 41, 42, 43, 44},
        {32, 33, 34, 39},
        {35, 36, 37, 38, 60, 61},
        {53, 54, 55, 56, 57},
        {48, 49, 50, 51, 52},
        {45, 46, 47, 58, 59, 62, 63},
    };
    // Some wild species are now recruited at special stations or by fishing.
    const std::vector<std::vector<uint8_t>> local = {
        {}, {40, 41, 42, 43, 44}, {32, 33, 39}, {35, 37, 60},
        {53, 54, 55, 56, 57}, {48, 49, 50, 51}, {58, 59, 62, 63},
    };
    std::set<uint8_t> available;
    for (uint8_t site = 0; site < 7; ++site) {
        const uint32_t base = *tables + static_cast<uint32_t>(site) * 60u;
        const std::string row(reinterpret_cast<const char *>(&data[base]), 10);
        if (!wild.count(std::string(reinterpret_cast<const char *>(&data[base]), 12))) {
            error = "region " + std::to_string(site) + " wild row absent from live tiles";
            return false;
        }
        if (data[*siteId + site] != site) {
            error = "station site id row mismatch";
            return false;
        }
        const uint16_t sx = data[*siteX + site];
        const uint16_t sy = data[*siteY + site];
        if (!inside(*mapData, 131072)) { error = "map_data unavailable"; return false; }
        if ((tile(sx, sy) & 0x8000u) == 0 || (tile(sx, sy + 1) & 0x0400u) == 0) {
            error = "station " + std::to_string(site) + " lacks prop or walkable approach";
            return false;
        }
        std::set<uint8_t> choices;
        for (uint8_t lure : lures) {
            const uint8_t type = lure / 3u;
            if ((data[*groupMask + site] & (1u << type)) == 0) {
                error = "station " + std::to_string(site) + " mask excludes lure type";
                return false;
            }
            const uint32_t start = *routes + static_cast<uint32_t>(site) * 20u +
                                   static_cast<uint32_t>(type) * 5u;
            for (uint8_t k = 0; k < 3; ++k) choices.insert(data[start + k]);
        }
        if (site == 4) {
            for (uint8_t id : {21, 22}) {
                if (row.find(static_cast<char>(id)) != std::string::npos || !choices.count(id)) {
                    error = "Market species must remain at the station and off the base row: " + std::to_string(id);
                    return false;
                }
            }
        }
        for (uint8_t id : regional[site]) {
            if (std::find(row.begin(), row.end(), static_cast<char>(id)) == row.end()) {
                error = "missing wild species " + std::to_string(id);
                return false;
            }
        }
        for (uint8_t id : local[site]) {
            if (!choices.count(id)) {
                error = "missing station species " + std::to_string(id);
                return false;
            }
        }
        for (uint8_t id : choices) available.insert(id);
    }

    // Ten special routes follow the seven sets of four common routes.
    for (uint8_t route = 28; route < 38; ++route) {
        const auto start = data.begin() + *routes + route * 5u;
        available.insert(start, start + 3);
    }
    uint8_t nextTable = 0;
    for (uint8_t source = 0; source < 11; ++source) {
        const auto def = data.begin() + *fieldDefs + source * 4u;
        const auto site = data.begin() + *fieldChoices + source * 16u;
        if (def[0] > 1 || def[1] != nextTable || def[2] < 1 || def[2] > 2 ||
            nextTable + def[2] > 16 || site[0] == site[1]) {
            error = "invalid field definition " + std::to_string(source);
            return false;
        }
        for (unsigned i = 0; i < 2; ++i) {
            const auto pool = site + 2 + 7 * i;
            if (i >= def[2]) {
                if (site[i] != 255 || pool[4] != 0) {
                    error = "unlisted field pool";
                    return false;
                }
                continue;
            }
            const auto row = data.begin() + *fieldTables + 12 * nextTable++;
            const unsigned count = pool[4];
            if (site[i] > 21 || !count || count > 4 || pool[5] != row[10] ||
                pool[6] != row[11] || pool[5] > pool[6]) {
                error = "invalid bait, count or field levels";
                return false;
            }
            for (unsigned j = 0; j < 10; ++j) {
                if (row[j] != pool[j < count ? j : count - 1] || row[j] >= 128 ||
                    (j >= count && j < 4 && pool[j] != 255)) {
                    error = "field visitors or padding differ from authored row";
                    return false;
                }
                available.insert(row[j]);
            }
        }
    }
    if (nextTable != 16) {
        error = "missing field pool";
        return false;
    }
    const std::set<uint8_t> trainingOnly{
        1, 2, 4, 5, 7, 8, 69, 71, 73, 76, 78, 79,
        82, 85, 88, 90, 93, 97, 106, 109, 110, 119, 120, 122, 126
    };
    for (uint8_t id = 0; id < 128; ++id) {
        if (id == 91 || id == 67 || id == 104 || id == 116) continue; // Check companions after evolution.
        if (available.count(id) == trainingOnly.count(id)) {
            error = (trainingOnly.count(id) ? "training-only visitor " : "missing direct recruit ") +
                    std::to_string(id);
            return false;
        }
    }
    // Renewable recruits include descendants reachable at the level cap.
    const auto from = address("Evolution::evolutionSource");
    const auto to = address("Evolution::evolutionTarget");
    const auto level = address("Evolution::evolutionLevel");
    if (!from || !to || !level || *to <= *from || *level - *to != *to - *from ||
        !inside(*level, *to - *from)) {
        error = "invalid packed evolution columns";
        return false;
    }
    std::size_t previous;
    do {
        previous = available.size();
        for (uint32_t i = 0; i < *to - *from; ++i) {
            if (data[*level + i] <= 24 && available.count(data[*from + i]))
                available.insert(data[*to + i]);
        }
    } while (available.size() != previous);
    // Count only an on-face grant behind the claim and delivery guards.
    auto companion = [&](uint8_t x, uint8_t y, uint8_t id, int approach,
                         uint8_t required, uint8_t claimed) {
        const auto slot = *scripts + ((y >> 2) * 32u + (x >> 3)) * 128u;
        if (available.count(id) || !inside(slot, 128) || !(tile(x, y + approach) & 0x0400))
            return false;
        for (uint32_t at = slot; at + 4 <= slot + 128 && data[at]; ) {
            const auto end = at + 4 + data[at + 3];
            if (end > slot + 128) return false;
            if (data[at] == 2 && data[at + 1] == x && data[at + 2] == y) {
                auto pos = at + 4;
                if (id == 91) {
                    const uint8_t start = flag_quest_start_06;
                    if (pos + 3 > end || data[pos] != 2 || data[pos + 1] != (start >> 3) ||
                        data[pos + 2] != (1 << (start & 7))) return false;
                    pos += 3;
                }
                auto guard = [&](uint8_t op, uint8_t flag) {
                    if (pos + 5 <= end && data[pos + 4] == 1)
                        pos += 4 + data[pos + 3]; // optional hint
                    const uint8_t stop[] = {op, uint8_t(flag >> 3), uint8_t(1 << (flag & 7)), 1, 4};
                    if (pos + sizeof(stop) > end ||
                        !std::equal(stop, stop + sizeof(stop), data.begin() + pos))
                        return false;
                    pos += sizeof(stop);
                    return true;
                };
                const uint8_t grant[] = {32, id, 16, 3, 2, uint8_t(claimed >> 3), uint8_t(1 << (claimed & 7))};
                if (!guard(14, claimed) || !guard(15, required) || pos + sizeof(grant) > end ||
                    !std::equal(grant, grant + sizeof(grant), data.begin() + pos))
                    return false;
                available.insert(id);
                return true;
            }
            at = end;
        }
        return false;
    };
    if (!companion(27, 77, 91, -1, flag_zz_beacon, flag_zz_buoy) ||
        !companion(22, 53, 67, -1, flag_zzz_cider_caramel, flag_zzz_cider_sugar) ||
        !companion(152, 142, 104, 1, flag_zzzz_moon_dawn, flag_zzzz_moon_lily) ||
        !companion(149, 165, 116, 1, flag_zzzzz_voice_chime, flag_zzzzz_voice_song)) {
        error = "companion has a renewable source or invalid quest grant";
        return false;
    }
    if (available.size() != 128) {
        error = "renewable and companion coverage has " + std::to_string(available.size()) +
                " species, expected 128";
        return false;
    }
    for (uint8_t id = 0; id < 128; ++id) {
        if (!available.count(id)) {
            error = "missing recruit " + std::to_string(id);
            return false;
        }
    }
    return true;
}

bool checkOpenBayRoster(const std::vector<uint8_t> &data,
                        const AddressTable &addresses, std::string &error) {
    auto address = [&](const char *name) -> std::optional<uint32_t> {
        return resolve(addresses, name, "");
    };
    const auto creatureData = address("CreatureData::creatureData");
    const auto attackMask = address("AttackMasks::attackMask");
    const auto sprites = address("battleSprites48");
    const auto evoSource = address("Evolution::evolutionSource");
    const auto evoTarget = address("Evolution::evolutionTarget");
    const auto evoLevel = address("Evolution::evolutionLevel");
    if (!creatureData || !attackMask || !sprites || !evoSource || !evoTarget ||
        !evoLevel) {
        error = "roster packed symbols missing from fxdata.h";
        return false;
    }
    auto inside = [&](uint32_t at, std::size_t length) {
        return static_cast<std::size_t>(at) + length <= data.size();
    };
    if (!inside(*sprites, 4 + 256u * 576u) || !inside(*creatureData, 128u * 6u) ||
        !inside(*attackMask, 128) || *evoTarget <= *evoSource) {
        error = "roster packed ranges invalid";
        return false;
    }
    if (!(data[*sprites] == 0 && data[*sprites + 1] == 48 &&
          data[*sprites + 2] == 0 && data[*sprites + 3] == 48)) {
        error = "48px sprite header is not 48x48";
        return false;
    }
    for (uint8_t id = 0; id < 128; ++id) {
        const uint32_t record = *creatureData + static_cast<uint32_t>(id) * 6u;
        if (data[record] != id || data[record + 5] != data[*attackMask + id]) {
            error = "creature record/mask mismatch for species " + std::to_string(id);
            return false;
        }
    }
    std::set<std::string> poses;
    for (uint8_t id = 0; id < 128; ++id) {
        for (uint8_t side = 0; side < 2; ++side) {
            const uint32_t start = *sprites + 4u +
                (static_cast<uint32_t>(id) * 2u + side) * 576u;
            poses.insert(std::string(reinterpret_cast<const char *>(&data[start]), 576));
        }
    }
    if (poses.size() != 256) {
        error = "unique 48px poses = " + std::to_string(poses.size()) + ", expected 256";
        return false;
    }
    const std::size_t edgeCount = *evoTarget - *evoSource;
    if (!inside(*evoSource, edgeCount) || !inside(*evoTarget, edgeCount) ||
        !inside(*evoLevel, edgeCount)) {
        error = "evolution span out of range";
        return false;
    }
    bool capsule = false;
    for (std::size_t i = 0; i < edgeCount; ++i) {
        if (data[*evoSource + i] == 21) {
            capsule = data[*evoTarget + i] == 22 && data[*evoLevel + i] == 14;
        }
    }
    if (!capsule) {
        error = "capsule evolution 21->22 at level 14 missing";
        return false;
    }
    return true;
}

// Follow the same three-byte trainer pointers as BattleSession, including
// those above the world trainer flag range. A traded species must fight with
// the same moves before and after it joins the player's rental team.
bool checkTowerRoster(const std::vector<uint8_t> &data, const AddressTable &addresses,
                      std::string &error) {
    constexpr unsigned first = 122, teams = 16;
    const auto opts = resolve(addresses, "opts", "");
    const auto personas = resolve(addresses, "DuelData::duelTrainerPersona", "");
    const auto rates = resolve(addresses, "DuelData::duelTrainerRate", "");
    const auto masks = resolve(addresses, "AttackMasks::attackMask", "");
    const auto trades = resolve(addresses, "Tower::trades", "");
    const auto deck = resolve(addresses, "Tower::deck", "");
    const auto pages = resolve(addresses, "Tower::pages", "");
    const auto labels = resolve(addresses, "Tower::species", "");
    const auto end = resolve(addresses, "music_shellstone_bay", "");
    auto fits = [&](std::optional<uint32_t> at, unsigned length) {
        return at && *at + length <= data.size();
    };
    if (!fits(opts, (first + teams) * 3) || !fits(personas, first + teams) ||
        !fits(rates, first + teams) || !fits(masks, 128) ||
        !fits(trades, teams * 3) || !fits(deck, 64 * 6) || !fits(pages, 5 * 1024) ||
        !fits(labels, 6 * 128 * 1024) || *pages != *labels + 6 * 128 * 1024 ||
        !end || *pages + 5 * 1024 != *end) {
        error = "missing or incomplete Tower tables";
        return false;
    }
    std::set<uint8_t> pool;
    for (unsigned team = 0; team < teams; ++team) {
        const unsigned row = first + team;
        const auto at = *opts + row * 3;
        const uint32_t seed = (uint32_t(data[at]) << 16) |
                              (uint32_t(data[at + 1]) << 8) | data[at + 2];
        if (seed + 9 > data.size() || data[*personas + row] != 2 ||
            data[*rates + row] != 74) {
            error = "invalid team pointer or AI at row " + std::to_string(row);
            return false;
        }
        for (unsigned slot = 0; slot < 3; ++slot) {
            const auto member = seed + slot * 3;
            const uint8_t id = data[member];
            if (id >= 128 || id != data[*trades + team * 3 + slot] ||
                data[member + 1] != 24 || data[member + 2] != data[*masks + id]) {
                error = "battle/trade mismatch at row " + std::to_string(row) +
                        " slot " + std::to_string(slot);
                return false;
            }
            pool.insert(id);
        }
    }
    for (const auto id : pool) {
        for (unsigned phase = 0; phase < 6; ++phase) {
            const auto panel = data.begin() + *labels + (128U * phase + id) * 1024;
            // One frame per phase and species, including move names and actions.
            for (const unsigned strip : {0u, 2u, 3u, 5u, 7u}) {
                const auto line = panel + strip * 128;
                if (std::all_of(line, line + 128, [](uint8_t byte) { return byte == 0; })) {
                    error = "incomplete rental panel for species " + std::to_string(id);
                    return false;
                }
            }
        }
    }
    for (unsigned draft = 0; draft < 64; ++draft) {
        const auto start = data.begin() + *deck + draft * 6;
        const std::set<uint8_t> offered(start, start + 6);
        if (offered.size() != 6 ||
            !std::includes(pool.begin(), pool.end(), offered.begin(), offered.end())) {
            error = "invalid or duplicate rental in draft " + std::to_string(draft);
            return false;
        }
    }
    return true;
}

// Exhaustively replay the former native rules against packed columns. The
// lookup banks must agree for every species, level and initial five-bit kit.
bool checkGrowthOutcomes(const std::vector<uint8_t> &data,
                         const AddressTable &addresses, std::string &error) {
    auto address = [&](const char *name) { return resolve(addresses, name, ""); };
    const auto source = address("Evolution::evolutionSource");
    const auto target = address("Evolution::evolutionTarget");
    const auto threshold = address("Evolution::evolutionLevel");
    const auto species = address("Evolution::learnSpecies");
    const auto level = address("Evolution::learnLevel");
    const auto bit = address("Evolution::learnMask");
    const auto targets = address("growthTargets");
    const auto masks = address("growthMasks");
    if (!source || !target || !threshold || !species || !level || !bit || !targets || !masks ||
        *target <= *source || *threshold <= *target || *species <= *threshold ||
        *level <= *species || *bit <= *level || *threshold - *target != *target - *source ||
        *species - *threshold != *target - *source || *bit - *level != *level - *species ||
        *bit + (*level - *species) > data.size() || *masks != *targets + 25 * 128 ||
        *masks + 25 * 128 * 32 > data.size()) {
        error = "invalid growth columns or bank extents";
        return false;
    }
    for (unsigned id = 0; id < 128; ++id) {
        for (unsigned lv = 0; lv < 25; ++lv) {
            const unsigned cell = lv * 128 + id;
            unsigned expected = 255;
            for (unsigned i = 0; i < *target - *source; ++i) {
                if (data[*source + i] == id && lv >= data[*threshold + i])
                    expected = data[*target + i];
            }
            if (data[*targets + cell] != expected) {
                error = "wrong evolution for species " + std::to_string(id) +
                        " level " + std::to_string(lv);
                return false;
            }
            for (unsigned initial = 0; initial < 32; ++initial) {
                unsigned mask = initial;
                for (unsigned i = 0; i < *level - *species; ++i) {
                    if (data[*species + i] != id || data[*level + i] > lv) continue;
                    const unsigned added = data[*bit + i] & ~mask;
                    if (!added) continue;
                    unsigned bits = mask;
                    for (unsigned j = 0; j < 3; ++j) bits &= bits - 1;
                    if (bits) mask &= mask - 1;
                    mask |= added;
                }
                if (data[*masks + cell * 32 + initial] != mask) {
                    error = "wrong learn result for species " + std::to_string(id) +
                            " level " + std::to_string(lv) + " mask " + std::to_string(initial);
                    return false;
                }
            }
        }
    }
    return true;
}

bool checkWildXp(const std::vector<uint8_t> &data, const AddressTable &addresses,
                 std::string &error) {
    const auto base = resolve(addresses, "wildXp", "");
    if (!base || *base + 25u * 32u * 32u * 2u > data.size()) {
        error = "invalid wild XP bank";
        return false;
    }
    // All legal tuples, every padded cell and each endpoint beyond the cap.
    for (unsigned frontier = 0; frontier <= 32; ++frontier) {
        for (unsigned foe = 0; foe <= 32; ++foe) {
            for (unsigned level = 0; level <= 32; ++level) {
                const uint8_t f = frontier == 32 ? 255 : frontier;
                const uint8_t opponent = foe == 32 ? 255 : foe;
                const uint8_t current = level == 32 ? 255 : level;
                const uint32_t row = clampLevel(f) * 32u + (foe == 32 ? clampLevel(opponent) : foe);
                const uint32_t cell = row * 32u + (level == 32 ? clampLevel(current) : level);
                const uint32_t at = *base + cell * 2u;
                const uint16_t gain = (data[at] << 8) | data[at + 1];
                if (gain != scaledWildXpGain(opponent, current, f)) {
                    error = "mismatch for frontier " + std::to_string(f) +
                            " foe " + std::to_string(opponent) +
                            " current " + std::to_string(current);
                    return false;
                }
            }
        }
    }
    return true;
}

void checkOpenBayPacked(Report &report, const std::string &image,
                        const AddressTable &addresses) {
    const std::vector<uint8_t> data(image.begin(), image.end());
    std::string error;
    if (checkWildXp(data, addresses, error)) report.pass();
    else report.fail("wild XP parity", error);
    if (checkGrowthOutcomes(data, addresses, error)) report.pass();
    else report.fail("growth outcome parity", error);
    if (checkTowerRoster(data, addresses, error)) report.pass();
    else report.fail("Market Tower roster", error);
    if (checkOpenBayCoverage(data, addresses, error)) report.pass();
    else report.fail("Open Bay acquisition coverage", error);

    {
        std::vector<uint8_t> mutated = data;
        const auto groups = resolve(addresses, "lureRoutes", "");
        if (!groups || *groups + 6u * 20u + 3u > mutated.size()) {
            report.fail("Open Bay missing station negative", "address unavailable");
        } else {
            std::fill(mutated.begin() + *groups + 6u * 20u,
                      mutated.begin() + *groups + 6u * 20u + 3u, 9);
            if (!checkOpenBayCoverage(mutated, addresses, error)) report.pass();
            else report.fail("Open Bay missing station negative",
                             "removing the site-6 group choice still passed");
        }
    }
    {
        std::vector<uint8_t> mutated = data;
        const auto routes = resolve(addresses, "lureRoutes", "");
        if (!routes || *routes + 5u >= mutated.size()) {
            report.fail("Training-only visitor negative", "address unavailable");
        } else {
            mutated[*routes + 5u] = 7; // replace a duplicate starter with its evolution
            if (!checkOpenBayCoverage(mutated, addresses, error) &&
                error == "training-only visitor 7") report.pass();
            else report.fail("Training-only visitor negative", "evolved starter leaked into a route");
        }
    }
    {
        std::vector<uint8_t> mutated = data;
        const auto rows = resolve(addresses, "FieldSources::fieldSourceTables", "");
        if (!rows || *rows + 7u * 12u + 2u > mutated.size()) {
            report.fail("Open Bay missing recruit negative", "address unavailable");
        } else {
            mutated[*rows + 7u * 12u + 1u] = 14;
            if (!checkOpenBayCoverage(mutated, addresses, error)) report.pass();
            else report.fail("Open Bay missing recruit negative",
                             "removing the fossil recruit still passed");
        }
    }
    {
        std::vector<uint8_t> mutated = data;
        const auto choices = resolve(addresses, "FieldSources::fieldChoices", "");
        if (!choices || *choices + 16 > mutated.size()) {
            report.fail("Open Bay bait pool negative", "address unavailable");
        } else {
            mutated[*choices + 3] = mutated[*choices + 2];
            if (!checkOpenBayCoverage(mutated, addresses, error)) report.pass();
            else report.fail("Open Bay bait pool negative", "duplicate replaced a unique fish");
        }
    }
    if (checkOpenBayRoster(data, addresses, error)) report.pass();
    else report.fail("Open Bay packed roster", error);

    {
        std::vector<uint8_t> mutated = data;
        const auto mask = resolve(addresses, "AttackMasks::attackMask", "");
        if (!mask || *mask >= mutated.size()) {
            report.fail("Open Bay mask negative", "address unavailable");
        } else {
            mutated[*mask] ^= 0xFF;
            if (!checkOpenBayRoster(mutated, addresses, error)) report.pass();
            else report.fail("Open Bay mask negative",
                             "corrupting the species-0 mask still passed");
        }
    }
    {
        std::vector<uint8_t> mutated = data;
        const auto sprites = resolve(addresses, "battleSprites48", "");
        if (!sprites || *sprites + 4u + 2u * 576u > mutated.size()) {
            report.fail("Open Bay duplicate pose negative", "address unavailable");
        } else {
            std::copy(mutated.begin() + *sprites + 4u,
                      mutated.begin() + *sprites + 4u + 576u,
                      mutated.begin() + *sprites + 4u + 576u);
            if (!checkOpenBayRoster(mutated, addresses, error)) report.pass();
            else report.fail("Open Bay duplicate pose negative",
                             "duplicating a front pose still passed");
        }
    }
}

std::string compactJsonWhitespace(const std::string &text) {
    std::string out;
    bool inString = false;
    bool escaped = false;
    for (const char ch : text) {
        if (inString) {
            out.push_back(ch);
            if (escaped) escaped = false;
            else if (ch == '\\') escaped = true;
            else if (ch == '"') inString = false;
            continue;
        }
        if (ch == '"') {
            inString = true;
            out.push_back(ch);
        } else if (!std::isspace(static_cast<unsigned char>(ch))) {
            out.push_back(ch);
        }
    }
    return out;
}

void checkOpenBayAuthoringContract(Report &report, const std::string &root) {
    const auto authoring = readFile(root + "/data/world-authoring.json");
    if (!authoring) {
        report.fail("Open Bay authoring config", "missing data/world-authoring.json");
        return;
    }
    const std::string compact = compactJsonWhitespace(*authoring);
    const std::regex keyPattern("\"([A-Za-z_]+)\":");
    std::set<std::string> keys;
    for (std::sregex_iterator it(compact.begin(), compact.end(), keyPattern), end;
         it != end; ++it) {
        keys.insert((*it)[1].str());
    }
    const std::set<std::string> expectedKeys{
        "schema_version", "profile", "catalog", "encounters_source",
        "script_profile", "mutable_region", "locked_landmarks", "gate_scenarios",
    };
    if (keys == expectedKeys) report.pass();
    else report.fail("Open Bay authoring keys",
                     "data/world-authoring.json key set differs from the pinned config");

    struct Pin {
        const char *label;
        const char *fragment;
    };
    const Pin pins[] = {
        {"Open Bay authoring schema", "\"schema_version\":1"},
        {"Open Bay authoring profile", "\"profile\":\"first-beta\""},
        {"Open Bay authoring catalog", "\"catalog\":\"world-assets.json\""},
        {"Open Bay authoring encounters",
         "\"encounters_source\":\"../fxdata/data/encounters.txt\""},
        {"Open Bay authoring script profile", "\"script_profile\":\"compact_warp\""},
        {"Open Bay authoring region", "\"mutable_region\":\"beta\""},
        {"Open Bay authoring landmarks",
         "\"locked_landmarks\":[\"start\",\"box\",\"rest\",\"boss\"]"},
        {"Open Bay authoring gate scenarios", "\"gate_scenarios\":[]"},
    };
    for (const Pin &pin : pins) {
        if (compact.find(pin.fragment) != std::string::npos) report.pass();
        else report.fail(pin.label, "pinned authoring value changed");
    }
    const auto project = readFile(root + "/cgfx-project.json");
    if (!project) {
        report.fail("Open Bay project config", "missing cgfx-project.json");
    } else {
        const std::string projectCompact = compactJsonWhitespace(*project);
        if (projectCompact.find("\"beta_area\":\"data/beta-area.toml\"") != std::string::npos)
            report.pass();
        else
            report.fail("Open Bay project beta_area",
                        "cgfx-project.json no longer pins data/beta-area.toml");
    }
    for (const char *relative : {"data/world-assets.json", "data/beta-area.toml",
                                 "fxdata/data/encounters.txt"}) {
        if (readFile(root + "/" + relative)) report.pass();
        else report.fail(std::string("Open Bay authored file ") + relative, "missing file");
    }
}

std::optional<std::map<std::string, std::string>>
loadAuthoredStrings(const std::string &root) {
    const auto contents = readFile(root + "/data/text/strings.txt");
    if (!contents) return std::nullopt;
    std::map<std::string, std::string> strings;
    std::string ns;
    std::istringstream lines(*contents);
    std::string line;
    while (std::getline(lines, line)) {
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos) continue;
        const std::string trimmed = line.substr(first);
        if (trimmed.rfind("namespace ", 0) == 0) {
            const auto space = trimmed.find(' ');
            const auto brace = trimmed.find('{');
            if (space != std::string::npos && brace != std::string::npos) {
                ns = trimmed.substr(space + 1, brace - space - 1);
                while (!ns.empty() && std::isspace(static_cast<unsigned char>(ns.back())))
                    ns.pop_back();
            }
            continue;
        }
        const auto eq = trimmed.find('=');
        const auto open = trimmed.find('"');
        const auto close = trimmed.rfind('"');
        if (eq == std::string::npos || open == std::string::npos ||
            close == std::string::npos || close <= open) continue;
        std::string key = trimmed.substr(0, eq);
        while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back()))) key.pop_back();
        strings[ns + "." + key] = trimmed.substr(open + 1, close - open - 1);
    }
    return strings;
}

void checkAuthoredLabelWidths(Report &report, const std::string &root) {
    const auto loaded = loadAuthoredStrings(root);
    if (!loaded) {
        report.fail("Open Bay label widths", "missing data/text/strings.txt");
        return;
    }
    const auto &strings = *loaded;
    auto widthOf = [&](const std::string &name) -> std::optional<uint8_t> {
        const auto it = strings.find(name);
        if (it == strings.end()) return std::nullopt;
        return static_cast<uint8_t>((it->second.size() + 1) * 5);
    };
    for (const auto &entry : strings) {
        if (entry.first.rfind("LureTierNames.", 0) == 0) {
            const auto width = static_cast<uint8_t>((entry.second.size() + 1) * 5);
            if (17 + width <= 66) report.pass();
            else report.fail("label width " + entry.first, "tier name overruns its column");
        } else if (entry.first.rfind("LureTypeNames.", 0) == 0) {
            const auto width = static_cast<uint8_t>((entry.second.size() + 1) * 5);
            if (66 + width <= 128) report.pass();
            else report.fail("label width " + entry.first, "type name overruns its column");
        } else if (entry.first.rfind("ConsumableNames.", 0) == 0) {
            const auto width = static_cast<uint8_t>((entry.second.size() + 1) * 5);
            if (17 + width <= 128) report.pass();
            else report.fail("label width " + entry.first, "bag name overruns its row");
        } else if (entry.first.rfind("BattleFeedbackStrings.", 0) == 0) {
            const auto width = static_cast<uint8_t>((entry.second.size() + 1) * 5);
            if (2 + width <= 126) report.pass();
            else report.fail("label width " + entry.first, "feedback caption overruns its row");
        }
    }
    const std::pair<const char *, uint8_t> pinned[] = {
        {"BattleActionText.items", 30},
        {"LureText.lureTextPrompt", 45},
        {"LureText.lureTextEmpty", 45},
        {"LureText.lureTextSet", 45},
        {"LureText.lureTextFooter", 65},
        {"LureText.lureTextExpired", 50},
        {"LureText.lureTextBetaComplete", 125},
        {"MenuStrings.gather", 35},
        {"MenuStrings.escape", 35},
    };
    for (const auto &[name, expected] : pinned) {
        const auto width = widthOf(name);
        if (width && *width == expected) report.pass();
        else report.fail(std::string("label width ") + name,
                         "text width no longer matches the pinned label width");
    }
    for (const auto &[name, expected] : {std::pair<const char *, uint8_t>{"DuelText.duelSwap", 20},
                                         std::pair<const char *, uint8_t>{"DuelText.duelWait", 20}}) {
        const auto it = strings.find(name);
        if (it != strings.end() && it->second.size() * 5 == expected) report.pass();
        else report.fail(std::string("label width ") + name,
                         "duel caption width no longer matches authored text length");
    }
    // Battle action rows draw at x4 inside the 80px three-row strip.
    for (const char *name : {"MenuStrings.gather", "BattleActionText.items", "MenuStrings.escape"}) {
        const auto width = widthOf(name);
        if (width && 4 + *width <= 80) report.pass();
        else report.fail(std::string("battle action row bound ") + name,
                         "label overruns the 80px action strip");
    }
}

void checkDuelRasters(Report &report, const std::string &root, const std::string &image,
                      const AddressTable &addresses) {
    const auto authored = loadAuthoredStrings(root);
    if (!authored) { report.fail("duel rasters", "missing strings.txt"); return; }
    const auto slice = [&](const std::string &name, size_t skip, size_t count) {
        const auto it = addresses.qualified.find(name);
        if (it == addresses.qualified.end() || it->second + skip + count > image.size())
            return std::string();
        return image.substr(it->second + skip, count);
    };
    const char *captions[] = {nullptr,
        "duelBonusWin", "duelBonusLose", "duelWeakWin", "duelWeakLose", "duelRpsWin",
        "duelRpsLose", "duelTrade", "duelDefaultWin", "duelSwap", "duelWait", "gather",
        "battleGathered", "battleFled", "battleWin", "battleDefeat", "duelDraw", "battleEscaped"};
    for (unsigned frame = 0; frame < 18; ++frame) {
        std::string expected(256, '\0');
        if (frame) {
            const std::string name = captions[frame];
            const std::string key = (name == "gather" ? "MenuStrings." :
                name.rfind("duel", 0) == 0 ? "DuelText." : "BattleFeedbackStrings.") + name;
            const auto text = authored->find(key);
            if (text == authored->end()) { report.fail(name, "missing caption"); continue; }
            const size_t width = (text->second.size() + 1) * 5;
            const auto glyphs = slice(name, 0, width);
            if (glyphs.size() != width || width > 86) { report.fail(name, "invalid caption"); continue; }
            expected.replace(42, width, glyphs);
        }
        if (slice("duelFooters", frame * 256, 256) == expected) report.pass();
        else report.fail("duel footer " + std::to_string(frame), "differs from live glyph pixels");
    }
    for (unsigned type = 0; type < 5; ++type) {
        const auto icon = slice("duelIcons", 4 + type * 16, 16);
        const auto badge = slice("duelBadges", type * 24, 24);
        bool match = icon.size() == 16 && badge.size() == 24;
        for (unsigned y = 0; match && y < 16; ++y) for (unsigned x = 0; x < 12; ++x) {
            bool expected = y < 12 && (x == 0 || y == 0 || x == 11 || y == 11);
            if (x >= 2 && x < 10 && y >= 2 && y < 10) {
                const unsigned at = 2 * (x - 2);
                expected = (icon[at] & icon[at + 1]) & (1 << (y - 2));
            }
            if (bool(uint8_t(badge[y / 8 * 12 + x]) & (1 << (y % 8))) != expected) match = false;
        }
        if (match) report.pass();
        else report.fail("duel badge " + std::to_string(type), "differs from framed masked icon");
    }
}

void checkOpenBayShippingBoot(Report &report, const std::string &root) {
    const auto ino = readFile(root + "/CreatureGathererFX.ino");
    if (!ino) {
        report.fail("Open Bay shipping boot", "missing CreatureGathererFX.ino");
        return;
    }
    const std::string marker = "Ordinary new game";
    const auto at = ino->find(marker);
    if (at == std::string::npos) {
        report.fail("Open Bay shipping boot", "ordinary new-game marker missing");
        return;
    }
    const auto guard = ino->rfind("if (!restored)", at);
    if (guard == std::string::npos || at - guard >= 200) {
        report.fail("Open Bay shipping boot",
                    "ordinary new-game marker is not guarded by if (!restored)");
        return;
    }
    const auto seedAt = ino->find("SaveController::seedEmptyParty();", at);
    if (seedAt == std::string::npos) {
        report.fail("Open Bay shipping boot", "ordinary boot no longer seeds empty party");
        return;
    }
    const auto end = ino->find("#endif", seedAt);
    if (end == std::string::npos) {
        report.fail("Open Bay shipping boot", "ordinary boot branch is unterminated");
        return;
    }
    const std::string branch = ino->substr(guard, end - guard);
    if (branch.find("item::setBattleInventory(&player.inventory)") != std::string::npos)
        report.pass();
    else
        report.fail("Open Bay shipping boot", "ordinary boot lost the battle bag wiring");
    if (branch.find("WorldEngine::fireStart();") != std::string::npos) report.pass();
    else report.fail("Open Bay shipping boot", "ordinary boot lost the one-time start cue");
    if (branch.find("battle::applyPlayerPreset") == std::string::npos &&
        branch.find("player.basic()") == std::string::npos)
        report.pass();
    else
        report.fail("Open Bay shipping boot",
                    "ordinary boot reinstalled a starting party preset/default");
}

} // namespace

int main(int argc, char **argv) {
    const std::string root = argc > 1 ? argv[1] : ".";
    const std::string layoutPath = argc > 2 ? argv[2] : root + "/fxlayout.toml";
    const std::string headerPath = argc > 3 ? argv[3] : root + "/src/fxdata.h";
    const std::string imagePath = argc > 4 ? argv[4] : root + "/dist/fxdata-data.bin";

    const auto layout = readFile(layoutPath);
    const auto header = readFile(headerPath);
    const auto image = readFile(imagePath);
    for (const auto &[path, contents] : {std::pair{layoutPath, &layout},
                                         std::pair{headerPath, &header},
                                         std::pair{imagePath, &image}}) {
        if (!*contents) {
            std::cerr << "generated-libs: cannot read " << path << "\nremedy: run make gen\n";
            return 2;
        }
    }

    const AddressTable addresses = parseAddresses(*header);
    const std::vector<Entry> entries = parseLayout(*layout);
    if (addresses.qualified.empty() || entries.empty()) {
        std::cerr << "generated-libs: parsed " << addresses.qualified.size() << " addresses and "
                  << entries.size() << " entries; expected both to be non-empty\n";
        return 2;
    }

    Report report;
    for (const Entry &entry : entries) {
        if (entry.kind == "image") continue;
        const std::string label = "entry " + entry.key();

        // An entry's own address is always its exact qualified name; the
        // first-declaration alias applies only to references inside tables.
        const auto published = addresses.qualified.find(entry.key());
        if (published == addresses.qualified.end()) {
            report.fail(label, "no uint24_t address published in " + headerPath);
            continue;
        }
        const uint32_t address = published->second;

        std::vector<uint8_t> expected;
        if (entry.key() == "musicDirectory") {
            // Reconstruct the packed index independently from the catalog,
            // so layout omissions and enum-order changes fail the host gate.
            const auto catalog = readFile(root + "/data/music/catalog.tsv");
            if (!catalog) {
                report.fail(label, "missing music catalog");
                continue;
            }
            std::istringstream rows(*catalog);
            std::string heading, theme, symbol, path;
            std::getline(rows, heading);
            uint32_t bytes;
            while (rows >> theme >> symbol >> bytes >> path) {
                const auto field = addresses.qualified.find(symbol);
                if (field == addresses.qualified.end() || bytes == 0 || bytes > 65535) {
                    report.fail(label, "invalid track " + symbol);
                    break;
                }
                const uint32_t offset = field->second;
                for (unsigned shift : {0u, 8u, 16u})
                    expected.push_back(uint8_t(offset >> shift));
                expected.push_back(uint8_t(bytes));
                expected.push_back(uint8_t(bytes >> 8));
            }
            if (!rows.eof()) report.fail(label, "malformed music catalog");
        } else if (entry.kind == "raw") {
            const auto contents = readFile(root + "/" + entry.path);
            if (!contents) {
                report.fail(label, "raw source " + entry.path + " is missing");
                continue;
            }
            expected.assign(contents->begin(), contents->end());
        } else {
            const auto contents = readFile(root + "/" + entry.path);
            if (!contents) {
                report.fail(label, entry.kind + " source " + entry.path + " is missing");
                continue;
            }
            Decoder decoder(*contents);
            const auto decoded = entry.kind == "carray"
                                     ? decoder.carrayBytes(entry.symbol)
                                     : decoder.symbolBytes(entry.symbol, entry.space, addresses);
            if (!decoded) {
                report.fail(label, "decoding " + entry.path + " failed: " + decoder.error());
                continue;
            }
            expected = *decoded;
        }

        if (expected.empty()) {
            report.fail(label, "decoded zero bytes from " + entry.path);
            continue;
        }
        if (address + expected.size() > image->size()) {
            report.fail(label, "entry runs past the end of the packed image");
            continue;
        }
        if (entry.kind == "raw" && entry.key() == "raw_map_data") {
            checkAuthoredTiles(report, expected, *image, address);
            checkSpawnReachability(report, *image, address);
        }
        bool matches = true;
        for (std::size_t index = 0; index < expected.size(); ++index) {
            if (static_cast<uint8_t>((*image)[address + index]) == expected[index]) continue;
            matches = false;
            break;
        }
        if (matches) {
            report.pass();
            continue;
        }
        report.fail(label, describeMismatch(expected, *image, address));
    }

    checkArenaCatalog<Decoder>(report, root, addresses, *image);
    checkOpenBayPacked(report, *image, addresses);
    checkOpenBayAuthoringContract(report, root);
    checkAuthoredLabelWidths(report, root);
    checkDuelRasters(report, root, *image, addresses);
    checkOpenBayShippingBoot(report, root);

    return report.finish("generated-libs");
}
