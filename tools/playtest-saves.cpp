// Host-only generator for labeled test-only current-v9 FX save sections.
//
// Every checkpoint is built through the real host save code (storeFresh,
// storeAdd, storeAssign, saveBegin/saveStepAdvance) against a 32 KiB fake
// flash, then reloaded from the raw 32 KiB image through the real boot path
// (flashFakeSetBytes + storeBoot) and verified before it is reported.
//
// Usage:
//   tools/playtest-saves [--out DIR] [--data-bin PATH]

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <initializer_list>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "src/lib/uint24.h"
using __uint24 = uint32_t;
#include "src/fxdata.h"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/world/TileProps.hpp"
#include "src/flags/flags.hpp"
#include "src/item/ItemIds.hpp"
#include "src/item/Inventory.hpp"
#include "src/lib/DataTypes.hpp"
#include "src/lib/ReadData.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/Journal.hpp"
#include "src/save/SaveFile.hpp"
#include "src/save/StoreRecord.hpp"

namespace {

constexpr size_t SAVE_BYTES = 32768;
constexpr uint16_t MAP_WIDTH = 256;
constexpr uint16_t MAP_HEIGHT = 256;
constexpr uint8_t CREATURE_ROW_BYTES = 6;

const char *const kCreatureNames[128] = {
    "SquibbleSnail", "SquableSnail", "ScrambleSnail", "SkitterCrab",
    "ScatterCrab", "ShatterCrab", "squid", "bigsquid",
    "BiggestSquid", "bell", "ember", "cuircuit",
    "hedge", "cloud", "rock", "wiggleworm",
    "waggleworm", "skimskate", "skimray", "billow",
    "howl", "item1", "item2", "zip",
    "zap", "suculent", "cactus", "flickerfly",
    "flitfly", "dragon", "skull", "ardu",
    "NibWeevil", "HuskWeevil", "GranaryWeevil", "DewBud",
    "NectarBloom", "Sporeling", "SporeKeeper", "MossMole",
    "Conelet", "SpireSquid", "Horseshoe", "Shieldshoe",
    "SiltSkorp", "ReefReaper", "Platefin", "AncientJaw",
    "CoalGrub", "CinderCocoon", "FurnaceBeetle", "Flintling",
    "GeodeGuard", "Tuftling", "GustTuft", "StaticMite",
    "ChimeSeed", "BoughBell", "ShardWisp", "Reliquary",
    "SaplingSage", "GroveKeeper", "FossilBloom", "OrbitRelic",
    "Syrupip", "HoneyPot", "Staglet", "SugarGlass",
    "DustBun", "VelvetBee", "Rollip", "Lockpill",
    "Twiglet", "Forktwig", "Barkeft", "Puffpin",
    "Poofball", "Inkcap", "Quillcap", "CrownTwig",
    "SporeKing", "GlassGill", "MoonVeil", "SaltSkip",
    "RentClaw", "SuiteClaw", "EchoPearl", "Knotkin",
    "Rootwake", "BorerBit", "Vaultbug", "BuoyBud",
    "Chiplet", "PrismPeep", "Stopper", "TearDrop",
    "LensLimpet", "WinkTile", "Garnip", "OpalEye",
    "Amethistle", "JadeBud", "StarCut", "TriloBit",
    "LilyStar", "SunSpeck", "TimeFly", "FernPrint",
    "Filing", "IronFuzz", "PolePair", "NorthPin",
    "Pyrite", "Coilbug", "GlowDiode", "DialTone",
    "Carillon", "Thimble", "KeyCurl", "Wicklet",
    "Dripwick", "SootDot", "ShadeMoth", "MatchTwig",
    "Snuffer", "Whiff", "Twizzle", "KiteTail",
};

const std::vector<uint8_t> *gPackedData = nullptr;

struct PartyMember {
    uint8_t species;
    uint8_t level;
};

struct CheckpointSpec {
    std::string id;
    std::string label;
    std::string goal;
    std::string region;
    std::string category;
    uint8_t x = 0;
    uint8_t y = 0;
    uint64_t flagBits = 0;
    uint8_t lastDefeatedRow = 0;
    std::vector<PartyMember> party;
    std::vector<PartyMember> extraCollection;
    std::array<uint8_t, item::LURE_COUNT> lures{};
    std::array<uint8_t, item::CONSUMABLE_COUNT> consumables{};
    uint8_t coins = 0;
};

struct CheckpointResult {
    const CheckpointSpec *spec = nullptr;
    std::array<uint8_t, SAVE_BYTES> bytes{};
    std::string sha256;
    std::array<uint8_t, STORY_FLAG_BYTES> flags{};
    std::array<uint8_t, 16> defeated{};
};

void appendEscaped(std::ostringstream &out, const std::string &value)
{
    out << '"';
    for (unsigned char c : value) {
        switch (c) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (c < 0x20) {
                out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                    << static_cast<int>(c) << std::dec << std::setfill(' ');
            } else {
                out << static_cast<char>(c);
            }
        }
    }
    out << '"';
}

std::string hexBytes(const uint8_t *bytes, size_t count)
{
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (size_t i = 0; i < count; ++i) {
        out << std::setw(2) << static_cast<unsigned>(bytes[i]);
    }
    return out.str();
}

class Sha256 {
  public:
    Sha256()
    {
        state_ = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                  0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    }

    void update(const uint8_t *data, size_t length)
    {
        for (size_t i = 0; i < length; ++i) {
            buffer_[bufferLen_++] = data[i];
            if (bufferLen_ == 64) {
                transform(buffer_);
                bitLength_ += 512;
                bufferLen_ = 0;
            }
        }
    }

    std::string finishHex()
    {
        const uint64_t totalBits = bitLength_ + static_cast<uint64_t>(bufferLen_) * 8;
        buffer_[bufferLen_++] = 0x80;
        if (bufferLen_ > 56) {
            while (bufferLen_ < 64) buffer_[bufferLen_++] = 0;
            transform(buffer_);
            bufferLen_ = 0;
        }
        while (bufferLen_ < 56) buffer_[bufferLen_++] = 0;
        for (int i = 7; i >= 0; --i) {
            buffer_[bufferLen_++] = static_cast<uint8_t>(totalBits >> (i * 8));
        }
        transform(buffer_);
        std::ostringstream out;
        out << std::hex << std::setfill('0');
        for (uint32_t word : state_) out << std::setw(8) << word;
        return out.str();
    }

  private:
    static uint32_t rotr(uint32_t value, uint32_t count)
    {
        return (value >> count) | (value << (32 - count));
    }

    void transform(const uint8_t block[64])
    {
        static constexpr uint32_t k[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
            0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
            0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
            0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
            0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
            0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
            0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
            0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
            0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
        };
        uint32_t w[64] = {};
        for (size_t i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(block[i * 4]) << 24) |
                   (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(block[i * 4 + 2]) << 8) |
                   static_cast<uint32_t>(block[i * 4 + 3]);
        }
        for (size_t i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = state_[0], b = state_[1], c = state_[2], d = state_[3];
        uint32_t e = state_[4], f = state_[5], g = state_[6], h = state_[7];
        for (size_t i = 0; i < 64; ++i) {
            const uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const uint32_t ch = (e & f) ^ (~e & g);
            const uint32_t temp1 = h + s1 + ch + k[i] + w[i];
            const uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t temp2 = s0 + maj;
            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }
        state_[0] += a; state_[1] += b; state_[2] += c; state_[3] += d;
        state_[4] += e; state_[5] += f; state_[6] += g; state_[7] += h;
    }

    std::array<uint32_t, 8> state_{};
    uint8_t buffer_[64] = {};
    size_t bufferLen_ = 0;
    uint64_t bitLength_ = 0;
};

std::string sha256Hex(const uint8_t *data, size_t length)
{
    Sha256 sha;
    sha.update(data, length);
    return sha.finishHex();
}

bool readFile(const std::string &path, std::vector<uint8_t> &out, std::string &err)
{
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        err = "not found or unreadable: " + path;
        return false;
    }
    const std::streamoff size = input.tellg();
    if (size < 0) {
        err = "unable to determine size: " + path;
        return false;
    }
    out.resize(static_cast<size_t>(size));
    input.seekg(0, std::ios::beg);
    if (size > 0 && !input.read(reinterpret_cast<char *>(out.data()), size)) {
        err = "read failed: " + path;
        return false;
    }
    return true;
}

bool writeFile(const std::string &path, const uint8_t *data, size_t length, std::string &err)
{
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        err = "unable to open for writing: " + path;
        return false;
    }
    if (length != 0) {
        out.write(reinterpret_cast<const char *>(data), static_cast<std::streamsize>(length));
    }
    if (!out) {
        err = "write failed: " + path;
        return false;
    }
    return true;
}

std::string maxHpError(uint8_t species, uint8_t level)
{
    std::ostringstream out;
    out << "max HP overflow for species " << static_cast<unsigned>(species)
        << " level " << static_cast<unsigned>(level);
    return out.str();
}

uint8_t maxHPFor(uint8_t species, uint8_t level)
{
    const CreatureData_t row = getCreatureFromStore(species);
    return levelHP(row.hpSeed, level);
}

uint16_t locationWord(const CheckpointSpec &spec)
{
    return static_cast<uint16_t>(spec.x) |
           static_cast<uint16_t>(static_cast<uint16_t>(spec.y) << 8);
}

std::array<uint8_t, STORY_FLAG_BYTES> flagsFromBits(uint64_t bits)
{
    std::array<uint8_t, STORY_FLAG_BYTES> flags{};
    for (uint16_t id = 0; id < STORY_FLAG_BYTES * 8; ++id) {
        if ((bits & (1ULL << id)) == 0) continue;
        flags[id >> 3] |= static_cast<uint8_t>(1u << (id & 7));
    }
    return flags;
}

// biug.8: captain dense rows in progression order (trail, shellstone,
// huskfield, dewcap, market, crystal, grotto); the argument is the count
// of defeated captains, not a packed row bound.
constexpr uint8_t CAPTAIN_DENSE_ROWS[] = {92, 88, 38, 15, 49, 10, 31};
std::array<uint8_t, 16> defeatedFromLastRow(uint8_t captainCount)
{
    std::array<uint8_t, 16> defeated{};
    for (uint8_t i = 0; i < captainCount && i < 7; ++i) {
        const uint8_t row = CAPTAIN_DENSE_ROWS[i];
        defeated[row >> 3] |= static_cast<uint8_t>(1u << (row & 7));
    }
    return defeated;
}

std::string partySummary(const CheckpointSpec &spec)
{
    if (spec.party.empty()) return "none";
    std::ostringstream out;
    for (size_t i = 0; i < spec.party.size(); ++i) {
        if (i != 0) out << ", ";
        const PartyMember &member = spec.party[i];
        if (member.species >= Creature::SPECIES_COUNT) return "unknown";
        out << kCreatureNames[member.species] << " Lv"
            << static_cast<unsigned>(member.level);
    }
    return out.str();
}

void setFlags(CheckpointSpec &spec, std::initializer_list<uint16_t> ids)
{
    spec.flagBits = 0;
    for (uint16_t id : ids) {
        if (id < STORY_FLAG_BYTES * 8) spec.flagBits |= (1ULL << id);
    }
}

void setParty(CheckpointSpec &spec, std::initializer_list<PartyMember> members)
{
    spec.party.assign(members.begin(), members.end());
}

void setLures(CheckpointSpec &spec, std::initializer_list<std::pair<uint8_t, uint8_t>> entries)
{
    spec.lures.fill(0);
    for (const auto &entry : entries) spec.lures[entry.first] = entry.second;
}

void setConsumables(CheckpointSpec &spec, std::initializer_list<std::pair<uint8_t, uint8_t>> entries)
{
    spec.consumables.fill(0);
    for (const auto &entry : entries) spec.consumables[entry.first] = entry.second;
}

CheckpointSpec makeSpec(const char *id, const char *label, const char *goal,
                        const char *region, const char *category, uint8_t x, uint8_t y)
{
    CheckpointSpec spec;
    spec.id = id;
    spec.label = label;
    spec.goal = goal;
    spec.region = region;
    spec.category = category;
    spec.x = x;
    spec.y = y;
    return spec;
}

std::vector<CheckpointSpec> buildSpecs()
{
    std::vector<CheckpointSpec> specs;

    {
        CheckpointSpec s = makeSpec("fresh_start", "Fresh Start",
            "At (78,76) with an empty bag and no party; follow the guide, open the starter box, and begin the first-beta route.",
            "starter", "fresh", 78, 76);
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("starter_gather", "Starter & First Gather",
            "At (78,74) with SquibbleSnail Lv3 and lure 1; challenge the first wild encounters.",
            "starter", "starter", 78, 74);
        setFlags(s, {flag_gift, flag_started});
        setParty(s, {{0, 3}});
        setLures(s, {{1, 1}});
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("region_starter", "Starter Town Captain",
            "At (44,74). Face the Trail trio. Try a Dandelion at the town box for Cloud.",
            "starter", "region", 44, 74);
        setFlags(s, {flag_gift, flag_started, flag_lesson});
        setParty(s, {{1, 9}, {4, 9}, {7, 9}});
        setLures(s, {{1, 2}, {4, 1}, {7, 2}});
        setConsumables(s, {{0, 1}});
        s.coins = 15;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("region_shellstone", "Shellstone Bay",
            "At (38,74). Ring the signal bell, then try Cloud against the Bay trio. Set an Acorn for BorerBit.",
            "shellstone", "region", 38, 74);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson});
        setParty(s, {{1, 11}, {4, 11}, {13, 10}});
        s.lastDefeatedRow = 1; // 1 captain(s) defeated
        setLures(s, {{1, 3}, {4, 2}, {10, 2}, {5, 3}});
        setConsumables(s, {{0, 2}});
        s.coins = 30;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("region_huskfield", "Huskfield Village",
            "At (28,34). Try BorerBit against the Huskfield trio. Use Bell or Sap for Syrupip.",
            "huskfield", "region", 28, 34);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_signal_bell});
        setParty(s, {{1, 13}, {4, 13}, {89, 12}});
        s.lastDefeatedRow = 2; // 2 captain(s) defeated
        setLures(s, {{1, 3}, {4, 2}, {10, 1}, {12, 1}});
        setConsumables(s, {{0, 2}, {1, 1}});
        s.coins = 45;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("region_dewcap", "Dewcap Grove",
            "At (66,30). Wake the Heartseed. Train Syrupip for the Dewcap trio and try a Dandelion for Billow.",
            "dewcap", "region", 66, 30);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_huskfield_complete,
                     flag_signal_bell});
        setParty(s, {{1, 15}, {4, 15}, {64, 12}});
        s.lastDefeatedRow = 3; // 3 captain(s) defeated
        setLures(s, {{1, 4}, {4, 2}, {7, 1}, {10, 2}, {14, 1}});
        setConsumables(s, {{0, 3}, {1, 1}});
        s.coins = 60;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("region_market", "Market City",
            "At (114,28). Train Billow for the Market trio. Use a Sponge for Cuircuit or DRAW a Battery.",
            "market", "region", 114, 28);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_huskfield_complete,
                     flag_dewcap_complete, flag_signal_bell, flag_heartseed});
        setParty(s, {{2, 17}, {5, 17}, {19, 12}});
        s.lastDefeatedRow = 4; // 4 captain(s) defeated
        setLures(s, {{1, 4}, {4, 3}, {7, 2}, {10, 2}, {13, 1}});
        setConsumables(s, {{0, 3}, {1, 2}});
        s.coins = 80;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("region_crystal", "Crystal Cavern",
            "At (150,41). Try Cuircuit against the Crystal trio. Set a Bell for Flickerfly or a Pearl for Quartz.",
            "crystal", "region", 150, 41);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_huskfield_complete,
                     flag_dewcap_complete, flag_market_complete,
                     flag_signal_bell, flag_heartseed});
        setParty(s, {{2, 19}, {5, 19}, {11, 18}});
        s.lastDefeatedRow = 5; // 5 captain(s) defeated
        setLures(s, {{1, 5}, {4, 3}, {7, 3}, {10, 2}, {13, 2}, {16, 1}});
        setConsumables(s, {{0, 4}, {1, 2}});
        s.coins = 100;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("region_fossil", "Fossil Grotto",
            "At (134,80). Align the Orrery and try Flickerfly against the Grotto trio. Try Scale at the box.",
            "fossil", "region", 134, 80);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_huskfield_complete,
                     flag_dewcap_complete, flag_market_complete,
                     flag_crystal_complete, flag_signal_bell, flag_heartseed});
        setParty(s, {{2, 21}, {5, 21}, {27, 13}});
        s.lastDefeatedRow = 6; // 6 captain(s) defeated
        setLures(s, {{1, 5}, {4, 4}, {7, 3}, {10, 3}, {13, 2}, {16, 1}, {19, 1}, {21, 1}, {5, 4}});
        setConsumables(s, {{0, 4}, {1, 3}, {3, 1}});
        s.coins = 120;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("dungeon_bell", "Shellstone Sunken Works",
            "At the Shellstone Sunken Works stair (21,72) with Lv9 party; solve the dungeon route and challenge the bell objective with beta completion set.",
            "shellstone", "dungeon", 21, 72);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson});
        setParty(s, {{1, 9}, {4, 9}, {7, 9}});
        s.lastDefeatedRow = 1; // 1 captain(s) defeated
        setLures(s, {{1, 3}, {4, 1}});
        setConsumables(s, {{0, 2}});
        s.coins = 30;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("dungeon_heartseed", "Dewcap Hollow Stump",
            "At the Dewcap hollow stump stair (78,24) with Lv13 party; descend to the Heartseed objective before heartseed is set.",
            "dewcap", "dungeon", 78, 24);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_huskfield_complete,
                     flag_signal_bell});
        setParty(s, {{1, 13}, {4, 13}, {7, 13}});
        s.lastDefeatedRow = 3; // 3 captain(s) defeated
        setLures(s, {{1, 4}, {7, 2}, {10, 1}});
        setConsumables(s, {{0, 3}, {1, 1}});
        s.coins = 60;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("dungeon_orrery", "Fossil Skull Arch",
            "At the Fossil skull arch stair (126,70) with Lv18 party; enter the Orrery before reliquary or fossil completion.",
            "fossil", "dungeon", 126, 70);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_huskfield_complete,
                     flag_dewcap_complete, flag_market_complete,
                     flag_crystal_complete, flag_signal_bell, flag_heartseed});
        setParty(s, {{2, 18}, {5, 18}, {8, 18}});
        s.lastDefeatedRow = 6; // 6 captain(s) defeated
        setLures(s, {{1, 5}, {4, 4}, {10, 2}, {16, 1}});
        setConsumables(s, {{0, 4}, {1, 2}});
        s.coins = 100;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("pre_final_captain", "Reliquary Steps",
            "At (117,73) before the Reliquary Steps final captain with Lv20 party; reliquary_complete is set and fossil_complete is still clear.",
            "reliquary", "pre_final", 117, 73);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_huskfield_complete,
                     flag_dewcap_complete, flag_market_complete,
                     flag_crystal_complete, flag_reliquary_complete,
                     flag_signal_bell, flag_heartseed});
        setParty(s, {{2, 20}, {5, 20}, {8, 20}});
        s.lastDefeatedRow = 6; // 6 captain(s) defeated
        setLures(s, {{1, 6}, {4, 5}, {7, 4}, {10, 3}, {13, 2}, {16, 2}, {19, 1}});
        setConsumables(s, {{0, 5}, {1, 3}, {2, 1}});
        s.coins = 140;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("postgame_bridge", "Postgame Bridge",
            "At the postgame bridge (12,138) with Lv22 party and all story flags set; cross to the postgame island and test ferry landings.",
            "postgame", "postgame", 12, 138);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_huskfield_complete,
                     flag_dewcap_complete, flag_market_complete,
                     flag_crystal_complete, flag_fossil_complete,
                     flag_reliquary_complete, flag_signal_bell, flag_heartseed});
        setParty(s, {{2, 22}, {5, 22}, {8, 22}});
        s.lastDefeatedRow = 7; // 7 captain(s) defeated
        setLures(s, {{1, 7}, {4, 6}, {7, 5}, {10, 4}, {13, 3}, {16, 2}, {19, 1}});
        setConsumables(s, {{0, 5}, {1, 4}, {2, 2}});
        s.coins = 160;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("postgame_west", "Postgame West",
            "At the postgame west landing (74,64) with Lv22 party and all flags set; test the west island chain and return ferry.",
            "postgame", "postgame", 74, 64);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_huskfield_complete,
                     flag_dewcap_complete, flag_market_complete,
                     flag_crystal_complete, flag_fossil_complete,
                     flag_reliquary_complete, flag_signal_bell, flag_heartseed});
        setParty(s, {{2, 22}, {5, 22}, {8, 22}});
        s.lastDefeatedRow = 7; // 7 captain(s) defeated
        setLures(s, {{1, 8}, {4, 6}, {7, 5}, {10, 4}, {13, 3}, {16, 3}, {19, 2}});
        setConsumables(s, {{0, 5}, {1, 4}, {2, 2}});
        s.coins = 175;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("postgame_east", "Postgame East",
            "At the postgame east landing (99,50) with Lv24 party and all flags set; test the east islands and all 14 lure designs.",
            "postgame", "postgame", 99, 50);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson,
                     flag_shellstone_complete, flag_huskfield_complete,
                     flag_dewcap_complete, flag_market_complete,
                     flag_crystal_complete, flag_fossil_complete,
                     flag_reliquary_complete, flag_signal_bell, flag_heartseed});
        setParty(s, {{2, 24}, {5, 24}, {8, 24}});
        s.lastDefeatedRow = 7; // 7 captain(s) defeated
        setLures(s, {{1, 8}, {4, 7}, {7, 6}, {10, 5}, {13, 4}, {16, 3}, {19, 2},
                     {5, 8}, {12, 3}, {14, 3}, {15, 3}, {17, 3}, {18, 3}, {20, 3}, {21, 3}});
        setConsumables(s, {{0, 6}, {1, 5}, {2, 3}, {3, 2}});
        s.coins = 200;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("field_fishing", "Shellstone Fishing Preview",
            "Face north and press A to fish. B declines for free. A keeps the fish for one Pure Sponge.",
            "shellstone", "field", 17, 74);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson});
        setParty(s, {{1, 8}, {4, 8}, {7, 8}});
        s.lastDefeatedRow = 1; // 1 captain(s) defeated
        setLures(s, {{1, 3}, {4, 2}, {5, 1}});
        setConsumables(s, {{0, 2}});
        s.coins = 30;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("field_fossil", "Shellstone Fossil Preview",
            "Face north and press A to inspect a fossil. A keeps it and B declines. No lure needed.",
            "shellstone", "field", 26, 82);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson});
        setParty(s, {{1, 8}, {4, 8}, {7, 8}});
        s.lastDefeatedRow = 1; // 1 captain(s) defeated
        setLures(s, {{1, 3}, {4, 2}, {5, 1}});
        setConsumables(s, {{0, 2}});
        s.coins = 30;
        specs.push_back(s);
    }
    {
        CheckpointSpec s = makeSpec("collection_release", "Shellstone Collection Release",
            "In COLLECTION select the fourth creature, a spare SquableSnail. Scroll past slot three and press A to release or B to cancel.",
            "shellstone", "collection", 38, 74);
        setFlags(s, {flag_beta_complete, flag_gift, flag_started, flag_lesson});
        setParty(s, {{1, 8}, {4, 8}, {7, 8}});
        s.extraCollection.push_back({1, 8});
        s.lastDefeatedRow = 1; // 1 captain(s) defeated
        setLures(s, {{1, 3}, {4, 2}, {5, 1}});
        setConsumables(s, {{0, 2}});
        s.coins = 30;
        specs.push_back(s);
    }
    return specs;
}

bool validatePackedInputs(const std::vector<uint8_t> &data, std::string &err)
{
    if (data.size() != static_cast<size_t>(FX_DATA_BYTES)) {
        err = "data bin size mismatch; run make gen or pass a current dist/fxdata-data.bin "
              "(expected FX_DATA_BYTES=" + std::to_string(static_cast<uint32_t>(FX_DATA_BYTES)) +
              ", got " + std::to_string(data.size()) + ")";
        return false;
    }
    const size_t creatureEnd = static_cast<size_t>(CreatureData::creatureData) +
                               static_cast<size_t>(Creature::SPECIES_COUNT) * CREATURE_ROW_BYTES;
    if (creatureEnd > data.size()) {
        err = "packed CreatureData table is out of range";
        return false;
    }
    const size_t maskEnd = static_cast<size_t>(AttackMasks::attackMask) +
                           static_cast<size_t>(Creature::SPECIES_COUNT);
    if (maskEnd > data.size()) {
        err = "packed AttackMasks table is out of range";
        return false;
    }
    const size_t mapBytes = static_cast<size_t>(MAP_WIDTH) * MAP_HEIGHT * 2u;
    if (static_cast<size_t>(raw_map_text) < static_cast<size_t>(raw_map_data) + mapBytes ||
        static_cast<size_t>(raw_map_data) + mapBytes > data.size()) {
        err = "packed raw map region is out of range";
        return false;
    }
    return true;
}

bool validateCheckpointCell(const CheckpointSpec &spec,
                            const std::vector<uint8_t> &data, std::string &err)
{
    if (spec.x >= MAP_WIDTH || spec.y >= MAP_HEIGHT) {
        err = spec.id + ": coordinate out of map bounds";
        return false;
    }
    const size_t offset = static_cast<size_t>(raw_map_data) +
        (static_cast<size_t>(spec.y) * MAP_WIDTH + spec.x) * 2u;
    if (offset + 2 > static_cast<size_t>(raw_map_text) || offset + 2 > data.size()) {
        err = spec.id + ": map cell offset out of raw_map_data";
        return false;
    }
    const uint16_t word = static_cast<uint16_t>(data[offset]) |
                          static_cast<uint16_t>(static_cast<uint16_t>(data[offset + 1]) << 8);
    if (TileProps::tileId(word) == 0) {
        err = spec.id + ": map cell is void at (" + std::to_string(spec.x) +
              "," + std::to_string(spec.y) + ")";
        return false;
    }
    if (!TileProps::hasTileProp(word, TileProps::PROP_WALKABLE)) {
        err = spec.id + ": map cell is not walkable at (" + std::to_string(spec.x) +
              "," + std::to_string(spec.y) + ")";
        return false;
    }
    return true;
}

std::vector<PartyMember> collectionRecords(const CheckpointSpec &spec)
{
    auto records = spec.party;
    records.insert(records.end(), spec.extraCollection.begin(), spec.extraCollection.end());
    return records;
}

bool buildCheckpoint(const CheckpointSpec &spec, std::array<uint8_t, SAVE_BYTES> &raw,
                     std::string &err)
{
    if (spec.party.size() > PARTY_MAX) {
        err = spec.id + ": too many party members";
        return false;
    }
    for (uint8_t i = 0; i < item::LURE_COUNT; ++i) {
        if (spec.lures[i] > item::COUNT_MAX) {
            err = spec.id + ": lure count exceeds COUNT_MAX";
            return false;
        }
    }
    for (uint8_t i = 0; i < item::CONSUMABLE_COUNT; ++i) {
        if (spec.consumables[i] > item::COUNT_MAX) {
            err = spec.id + ": consumable count exceeds COUNT_MAX";
            return false;
        }
    }

    flashFakeReset();

    SaveFile state = {};
    state.playerLocation = locationWord(spec);
    const std::array<uint8_t, STORY_FLAG_BYTES> flags = flagsFromBits(spec.flagBits);
    std::memcpy(state.flags, flags.data(), flags.size());
    // stationIdentity/stationProgress stay zero (no active station).
    for (uint8_t i = 0; i < item::LURE_COUNT; ++i) {
        state.lures[i] = spec.lures[i];
        if (spec.lures[i]) {
            const uint8_t design = i < 12 ? i / 3 : i - 8;
            state.lureBookReserved[design >> 3] |= 1u << (design & 7);
        }
    }
    for (uint8_t i = 0; i < item::CONSUMABLE_COUNT; ++i) state.consumables[i] = spec.consumables[i];
    state.coins = spec.coins;
    const std::array<uint8_t, 16> defeated = defeatedFromLastRow(spec.lastDefeatedRow);
    std::memcpy(state.progress.defeated, defeated.data(), defeated.size());

    const auto records = collectionRecords(spec);
    if (records.size() > STORE_CAPACITY) {
        err = spec.id + ": too many collection records";
        return false;
    }
    for (size_t i = 0; i < records.size(); ++i) {
        const PartyMember &member = records[i];
        if (member.species >= Creature::SPECIES_COUNT) {
            err = spec.id + ": species out of packed range";
            return false;
        }
        const CreatureData_t row = getCreatureFromStore(member.species);
        if (row.id != member.species) {
            err = spec.id + ": packed creature row id mismatch";
            return false;
        }
        const uint16_t hpCalc = levelHP(row.hpSeed, member.level);
        if (hpCalc >= 255) {
            err = spec.id + ": " + maxHpError(member.species, member.level);
            return false;
        }
        const uint8_t maxHP = static_cast<uint8_t>(hpCalc);
        StoreRecord record = {};
        record.id = member.species;
        record.exp = levelExpThreshold(member.level);
        record.attackMask = readCreatureMask(member.species);
        record.hpEncoded = static_cast<uint8_t>(maxHP + 1);
        uint8_t slot = 255;
        if (!storeAdd(record, slot)) {
            err = spec.id + ": storeAdd failed";
            return false;
        }
        if (slot != static_cast<uint8_t>(i)) {
            err = spec.id + ": collection record did not land in stable slot";
            return false;
        }
        if (i < spec.party.size() && !storeAssign(static_cast<uint8_t>(i), slot, maxHP)) {
            err = spec.id + ": storeAssign failed";
            return false;
        }
    }
    std::memcpy(state.progress.species, worldProgress().species, sizeof(state.progress.species));
    saveBegin();
    SaveStep step = SaveStep::Idle;
    for (int guard = 0; guard < 64 && saveInProgress(); ++guard) {
        step = saveStepAdvance(state);
    }
    if (saveInProgress() || step != SaveStep::Done) {
        err = spec.id + ": save sequence did not reach Done";
        return false;
    }
    const uint8_t *flashBytes = flashFakeData();
    std::memcpy(raw.data(), flashBytes, raw.size());
    return true;
}

bool checkField(std::string &err, bool condition, const std::string &message)
{
    if (!condition) {
        err = message;
        return false;
    }
    return true;
}

bool verifySave(const CheckpointSpec &spec, const std::array<uint8_t, SAVE_BYTES> &raw,
                std::string &err)
{
    const std::array<uint8_t, STORY_FLAG_BYTES> expectedFlags = flagsFromBits(spec.flagBits);
    const std::array<uint8_t, 16> expectedDefeated = defeatedFromLastRow(spec.lastDefeatedRow);

    // Raw wire checks: committed current-version (SAVE_VERSION 9) checkpoint, all-HP records, erased journal,
    // and untouched sectors/gaps.
    const uint32_t sector = static_cast<uint32_t>(save_store_a);
    if (!checkField(err, sector + 4096 <= raw.size(), spec.id + ": store_a outside save")) return false;
    if (!checkField(err, raw[sector + 0] == 0x43 && raw[sector + 1] == 0x47,
                    spec.id + ": checkpoint magic mismatch")) return false;
    if (!checkField(err, raw[sector + 2] == SAVE_VERSION,
                    spec.id + ": checkpoint is not current save version")) return false;
    if (!checkField(err, raw[sector + 3] == 16 && raw[sector + 6] == STORE_CAPACITY &&
                    raw[sector + 7] == SAVE_SNAPSHOT_BYTES,
                    spec.id + ": checkpoint header geometry mismatch")) return false;
    const uint16_t generation = static_cast<uint16_t>(raw[sector + 4]) |
                                static_cast<uint16_t>(static_cast<uint16_t>(raw[sector + 5]) << 8);
    if (!checkField(err, generation == 1, spec.id + ": expected generation 1")) return false;
    for (uint8_t i = 8; i < 14; ++i) {
        if (!checkField(err, raw[sector + i] == 0, spec.id + ": header reserved byte nonzero")) return false;
    }
    if (!checkField(err, raw[sector + 14] == 0xa5 && raw[sector + 15] == 0x5a,
                    spec.id + ": commit marker missing")) return false;

    // Main and journal sectors plus store_b/reserved sectors stay erased.
    for (size_t i = 0; i < sector; ++i) {
        if (!checkField(err, raw[i] == 0xff, spec.id + ": pre-store sector not erased")) return false;
    }
    for (size_t i = sector + 4096; i < raw.size(); ++i) {
        if (!checkField(err, raw[i] == 0xff, spec.id + ": unused save region not erased")) return false;
    }
    const size_t snapshot = sector + 16;
    for (size_t i = snapshot + SAVE_SNAPSHOT_BYTES; i < sector + 192; ++i) {
        if (!checkField(err, raw[i] == 0xff, spec.id + ": snapshot gap not erased")) return false;
    }

    // Wire snapshot fields.
    if (!checkField(err, raw[snapshot + 0] == spec.x && raw[snapshot + 1] == spec.y,
                    spec.id + ": snapshot location bytes mismatch")) return false;
    for (uint8_t i = 0; i < STORY_FLAG_BYTES; ++i) {
        if (!checkField(err, raw[snapshot + 2 + i] == expectedFlags[i],
                        spec.id + ": snapshot flags bytes mismatch")) return false;
    }
    if (!checkField(err, raw[snapshot + 8] == 0 && raw[snapshot + 9] == 0,
                    spec.id + ": snapshot station fields not zero")) return false;
    for (size_t i = 0; i < spec.party.size(); ++i) {
        const PartyMember &member = spec.party[i];
        const uint8_t maxHP = maxHPFor(member.species, member.level);
        if (!checkField(err, raw[snapshot + 10 + i] == static_cast<uint8_t>(i),
                        spec.id + ": snapshot party slot mismatch")) return false;
        if (!checkField(err, raw[snapshot + 13 + i] == maxHP,
                        spec.id + ": snapshot party HP mismatch")) return false;
    }
    for (size_t i = spec.party.size(); i < PARTY_MAX; ++i) {
        if (!checkField(err, raw[snapshot + 10 + i] == 255 && raw[snapshot + 13 + i] == 0,
                        spec.id + ": snapshot vacancy not encoded")) return false;
    }
    for (uint8_t i = 0; i < item::LURE_COUNT; ++i) {
        if (!checkField(err, raw[snapshot + 27 + i] == spec.lures[i],
                        spec.id + ": snapshot lure inventory mismatch")) return false;
    }
    for (uint8_t i = 0; i < item::CONSUMABLE_COUNT; ++i) {
        if (!checkField(err, raw[snapshot + 51 + i] == spec.consumables[i],
                        spec.id + ": snapshot consumable inventory mismatch")) return false;
    }
    for (uint8_t i = 0; i < 4; ++i) {
        if (!checkField(err, raw[snapshot + 59 + i] == 0,
                        spec.id + ": snapshot key items nonzero")) return false;
    }
    if (!checkField(err, raw[snapshot + 63] == spec.coins,
                    spec.id + ": snapshot coins mismatch")) return false;
    for (size_t i = 0; i < expectedDefeated.size(); ++i) {
        if (!checkField(err, raw[snapshot + 64 + i] == expectedDefeated[i],
                        spec.id + ": snapshot defeated progress mismatch")) return false;
    }
    for (size_t i = 0; i < 8; ++i) {
        if (!checkField(err, raw[snapshot + 80 + i] == 0,
                        spec.id + ": snapshot opened chest bits nonzero")) return false;
    }

    const auto records = collectionRecords(spec);
    for (uint8_t id = 0; id < 64; ++id) {
        uint8_t history = 0;
        for (const PartyMember &member : records) {
            if (member.species == id) history |= 'O';
            if (member.species == static_cast<uint8_t>(id + 64)) history |= 0x80;
        }
        if (!checkField(err, raw[snapshot + 88 + id] == history,
                        spec.id + ": compendium mismatch")) return false;
    }

    // Raw store records: exact slots, real packed mask/exp, full HP encoding,
    // reserved zero, tombstones zeroed, rest of sector erased.
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        const size_t at = static_cast<size_t>(sector) + 192u + static_cast<size_t>(slot) * STORE_RECORD_BYTES;
        if (slot < records.size()) {
            const PartyMember &member = records[slot];
            const uint16_t exp = levelExpThreshold(member.level);
            const uint8_t mask = readCreatureMask(member.species);
            const uint8_t maxHP = maxHPFor(member.species, member.level);
            if (!checkField(err, raw[at] == member.species, spec.id + ": raw record species mismatch")) return false;
            if (!checkField(err, raw[at + 1] == static_cast<uint8_t>(exp & 0xff) &&
                            raw[at + 2] == static_cast<uint8_t>(exp >> 8),
                            spec.id + ": raw record exp mismatch")) return false;
            if (!checkField(err, raw[at + 3] == mask, spec.id + ": raw record attack mask mismatch")) return false;
            if (!checkField(err, raw[at + 4] == 0 && raw[at + 5] == 0 && raw[at + 6] == 0,
                            spec.id + ": raw record reserved bytes nonzero")) return false;
            if (!checkField(err, raw[at + 7] == static_cast<uint8_t>(maxHP + 1),
                            spec.id + ": raw record HP encoding mismatch")) return false;
        } else {
            if (!checkField(err, raw[at] == 0xff, spec.id + ": raw empty slot not tombstone")) return false;
            for (size_t j = 1; j < STORE_RECORD_BYTES; ++j) {
                if (!checkField(err, raw[at + j] == 0,
                                spec.id + ": raw empty slot payload nonzero")) return false;
            }
        }
    }
    for (size_t i = sector + 192 + STORE_CAPACITY * STORE_RECORD_BYTES; i < sector + 4096; ++i) {
        if (!checkField(err, raw[i] == 0xff, spec.id + ": store sector tail not erased")) return false;
    }

    // Real boot path from the raw 32 KiB image, never trusting in-memory state.
    flashFakeReset();
    flashFakeSetBytes(0, raw.data(), static_cast<uint16_t>(raw.size()));
    SaveFile loaded = {};
    if (!checkField(err, storeBoot(loaded), spec.id + ": storeBoot failed")) return false;
    if (!checkField(err, saveFileValid(loaded), spec.id + ": saveFileValid failed")) return false;
    if (!checkField(err, journalLength() == 0 && journalCount() == 0,
                    spec.id + ": journal not erased after boot")) return false;

    if (!checkField(err, loaded.playerLocation == locationWord(spec),
                    spec.id + ": booted location mismatch")) return false;
    for (uint8_t i = 0; i < STORY_FLAG_BYTES; ++i) {
        if (!checkField(err, loaded.flags[i] == expectedFlags[i],
                        spec.id + ": booted flags mismatch")) return false;
    }
    if (!checkField(err, loaded.stationIdentity == 0 && loaded.stationProgress == 0,
                    spec.id + ": booted station fields nonzero")) return false;
    for (uint8_t i = 0; i < item::LURE_COUNT; ++i) {
        if (!checkField(err, loaded.lures[i] == spec.lures[i],
                        spec.id + ": booted lure inventory mismatch")) return false;
    }
    for (uint8_t i = 0; i < item::CONSUMABLE_COUNT; ++i) {
        if (!checkField(err, loaded.consumables[i] == spec.consumables[i],
                        spec.id + ": booted consumable inventory mismatch")) return false;
    }
    for (uint8_t i = 0; i < 4; ++i) {
        if (!checkField(err, loaded.keyItems[i] == 0,
                        spec.id + ": booted key items nonzero")) return false;
    }
    if (!checkField(err, loaded.coins == spec.coins, spec.id + ": booted coins mismatch")) return false;
    for (size_t i = 0; i < expectedDefeated.size(); ++i) {
        if (!checkField(err, loaded.progress.defeated[i] == expectedDefeated[i],
                        spec.id + ": booted defeated progress mismatch")) return false;
    }
    for (size_t i = 0; i < 8; ++i) {
        if (!checkField(err, loaded.progress.opened[i] == 0,
                        spec.id + ": booted opened chest bits nonzero")) return false;
    }

    // Booted party snapshot and live store arrays.
    for (size_t i = 0; i < PARTY_MAX; ++i) {
        const uint8_t expectedSlot = i < spec.party.size() ? static_cast<uint8_t>(i) : 255;
        const uint8_t expectedHP = i < spec.party.size()
            ? maxHPFor(spec.party[i].species, spec.party[i].level) : 0;
        if (!checkField(err, loaded.partySlots[i] == expectedSlot &&
                        loaded.partyHP[i] == expectedHP,
                        spec.id + ": booted party snapshot slot/HP mismatch")) return false;
        if (!checkField(err, storePartySlot(static_cast<uint8_t>(i)) == expectedSlot &&
                        storePartyHP(static_cast<uint8_t>(i)) == expectedHP,
                        spec.id + ": booted live party slot/HP mismatch")) return false;
    }

    // Every store slot through the real booted read path.
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record = {};
        if (!checkField(err, storeRead(slot, record), spec.id + ": storeRead failed")) return false;
        if (slot < records.size()) {
            const PartyMember &member = records[slot];
            const uint16_t exp = levelExpThreshold(member.level);
            const uint8_t mask = readCreatureMask(member.species);
            const uint8_t maxHP = maxHPFor(member.species, member.level);
            if (!checkField(err, record.id == member.species, spec.id + ": booted record species mismatch")) return false;
            if (!checkField(err, record.exp == exp, spec.id + ": booted record exp mismatch")) return false;
            if (!checkField(err, levelFromExp(record.exp) == member.level,
                            spec.id + ": booted record derived level mismatch")) return false;
            if (!checkField(err, record.attackMask == mask, spec.id + ": booted record mask mismatch")) return false;
            if (!checkField(err, record.hpEncoded == static_cast<uint8_t>(maxHP + 1),
                            spec.id + ": booted record full HP encoding mismatch")) return false;
            if (!checkField(err, storeInstanceHP(record) == maxHP,
                            spec.id + ": booted record HP not full")) return false;
            if (!checkField(err, record.reserved[0] == 0 && record.reserved[1] == 0 &&
                            record.reserved[2] == 0,
                            spec.id + ": booted record reserved bytes nonzero")) return false;
        } else {
            if (!checkField(err, record.id == 255, spec.id + ": booted empty slot not tombstone")) return false;
            if (!checkField(err, record.exp == 0 && record.attackMask == 0 &&
                            record.hpEncoded == 0,
                            spec.id + ": booted empty slot payload nonzero")) return false;
        }
    }
    return true;
}

void appendInventoryJson(std::ostringstream &out,
                         const std::array<uint8_t, item::LURE_COUNT> &lures,
                         const std::array<uint8_t, item::CONSUMABLE_COUNT> &consumables,
                         uint8_t coins)
{
    out << "{\"lures\":[";
    bool first = true;
    for (uint8_t id = 0; id < item::LURE_COUNT; ++id) {
        if (lures[id] == 0) continue;
        if (!first) out << ',';
        first = false;
        out << "{\"id\":" << static_cast<unsigned>(id)
            << ",\"count\":" << static_cast<unsigned>(lures[id]) << '}';
    }
    out << "],\"consumables\":[";
    first = true;
    for (uint8_t id = 0; id < item::CONSUMABLE_COUNT; ++id) {
        if (consumables[id] == 0) continue;
        if (!first) out << ',';
        first = false;
        out << "{\"id\":" << static_cast<unsigned>(id)
            << ",\"count\":" << static_cast<unsigned>(consumables[id]) << '}';
    }
    out << "],\"coins\":" << static_cast<unsigned>(coins) << '}';
}

std::string buildCatalog(const std::vector<CheckpointResult> &results,
                         size_t fxdataBytes, const std::string &fxdataSha)
{
    std::ostringstream out;
    out << "{\n";
    out << "\"format\":\"cgfx-playtest-saves\",\n";
    out << "\"version\":1,\n";
    out << "\"save_bytes\":" << SAVE_BYTES << ",\n";
    out << "\"fxdata_bytes\":" << fxdataBytes << ",\n";
    appendEscaped(out, "fxdata_sha256");
    out << ':';
    appendEscaped(out, fxdataSha);
    out << ",\n";
    out << "\"checkpoint_count\":" << results.size() << ",\n";
    out << "\"checkpoints\":[\n";
    for (size_t index = 0; index < results.size(); ++index) {
        const CheckpointResult &result = results[index];
        const CheckpointSpec &spec = *result.spec;
        out << "{\"id\":";
        appendEscaped(out, spec.id);
        out << ",\"label\":";
        appendEscaped(out, spec.label);
        out << ",\"goal\":";
        appendEscaped(out, spec.goal);
        out << ",\"region\":";
        appendEscaped(out, spec.region);
        out << ",\"category\":";
        appendEscaped(out, spec.category);
        out << ",\"x\":" << static_cast<unsigned>(spec.x);
        out << ",\"y\":" << static_cast<unsigned>(spec.y);
        out << ",\"party\":";
        appendEscaped(out, partySummary(spec));
        out << ",\"save\":";
        appendEscaped(out, spec.id + ".bin");
        out << ",\"save_sha256\":";
        appendEscaped(out, result.sha256);
        out << ",\"flags_hex\":";
        appendEscaped(out, hexBytes(result.flags.data(), result.flags.size()));
        out << ",\"defeated_rows\":[";
        bool firstRow = true;
        for (uint8_t ci = 0; ci < spec.lastDefeatedRow && ci < 7; ++ci) {
            const uint8_t row = CAPTAIN_DENSE_ROWS[ci];
            const uint8_t bit = static_cast<uint8_t>(1u << (row & 7));
            if ((result.defeated[row >> 3] & bit) == 0) continue;
            if (!firstRow) out << ',';
            firstRow = false;
            out << static_cast<unsigned>(row);
        }
        out << "],\"inventory\":";
        appendInventoryJson(out, spec.lures, spec.consumables, spec.coins);
        out << '}';
        if (index + 1 != results.size()) out << ',';
        out << '\n';
    }
    out << "]\n}\n";
    return out.str();
}

class JsonSyntaxValidator {
  public:
    explicit JsonSyntaxValidator(const std::string &text) : text_(text) {}

    bool valid()
    {
        skipWhitespace();
        if (!parseValue()) return false;
        skipWhitespace();
        return pos_ == text_.size();
    }

  private:
    void skipWhitespace()
    {
        while (pos_ < text_.size()) {
            const char c = text_[pos_];
            if (c != ' ' && c != '\n' && c != '\r' && c != '\t') break;
            ++pos_;
        }
    }

    bool parseValue()
    {
        if (pos_ >= text_.size()) return false;
        const char c = text_[pos_];
        if (c == '{') return parseObject();
        if (c == '[') return parseArray();
        if (c == '"') return parseString();
        if (c == '-' || (c >= '0' && c <= '9')) return parseNumber();
        if (text_.compare(pos_, 4, "true") == 0) { pos_ += 4; return true; }
        if (text_.compare(pos_, 5, "false") == 0) { pos_ += 5; return true; }
        if (text_.compare(pos_, 4, "null") == 0) { pos_ += 4; return true; }
        return false;
    }

    bool parseObject()
    {
        ++pos_;
        skipWhitespace();
        if (pos_ < text_.size() && text_[pos_] == '}') { ++pos_; return true; }
        for (;;) {
            skipWhitespace();
            if (pos_ >= text_.size() || text_[pos_] != '"' || !parseString()) return false;
            skipWhitespace();
            if (pos_ >= text_.size() || text_[pos_] != ':') return false;
            ++pos_;
            skipWhitespace();
            if (!parseValue()) return false;
            skipWhitespace();
            if (pos_ >= text_.size()) return false;
            if (text_[pos_] == ',') { ++pos_; continue; }
            if (text_[pos_] == '}') { ++pos_; return true; }
            return false;
        }
    }

    bool parseArray()
    {
        ++pos_;
        skipWhitespace();
        if (pos_ < text_.size() && text_[pos_] == ']') { ++pos_; return true; }
        for (;;) {
            skipWhitespace();
            if (!parseValue()) return false;
            skipWhitespace();
            if (pos_ >= text_.size()) return false;
            if (text_[pos_] == ',') { ++pos_; continue; }
            if (text_[pos_] == ']') { ++pos_; return true; }
            return false;
        }
    }

    bool parseString()
    {
        ++pos_;
        while (pos_ < text_.size()) {
            const unsigned char c = static_cast<unsigned char>(text_[pos_++]);
            if (c == '"') return true;
            if (c < 0x20) return false;
            if (c == '\\') {
                if (pos_ >= text_.size()) return false;
                const char esc = text_[pos_++];
                if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' ||
                    esc == 'f' || esc == 'n' || esc == 'r' || esc == 't') continue;
                if (esc == 'u') {
                    if (pos_ + 4 > text_.size()) return false;
                    for (int i = 0; i < 4; ++i) {
                        const char h = text_[pos_++];
                        const bool hex = (h >= '0' && h <= '9') ||
                                         (h >= 'a' && h <= 'f') ||
                                         (h >= 'A' && h <= 'F');
                        if (!hex) return false;
                    }
                    continue;
                }
                return false;
            }
        }
        return false;
    }

    bool parseNumber()
    {
        if (text_[pos_] == '-') ++pos_;
        if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') return false;
        if (text_[pos_] == '0') {
            ++pos_;
        } else {
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        if (pos_ < text_.size() && text_[pos_] == '.') {
            ++pos_;
            if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') return false;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
            if (pos_ >= text_.size() || text_[pos_] < '0' || text_[pos_] > '9') return false;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
        }
        return true;
    }

    const std::string &text_;
    size_t pos_ = 0;
};

std::string jsonQuote(const std::string &value)
{
    std::ostringstream out;
    appendEscaped(out, value);
    return out.str();
}

bool validateCatalog(const std::string &catalog,
                     const std::vector<CheckpointResult> &results,
                     size_t fxdataBytes, const std::string &fxdataSha, std::string &err)
{
    JsonSyntaxValidator syntax(catalog);
    if (!syntax.valid()) {
        err = "generated catalog is not valid JSON";
        return false;
    }
    auto contains = [&](const std::string &needle) {
        return catalog.find(needle) != std::string::npos;
    };
    if (!checkField(err, contains("\"format\":\"cgfx-playtest-saves\""),
                    "catalog format field missing")) return false;
    if (!checkField(err, contains("\"version\":1"), "catalog version field missing")) return false;
    if (!checkField(err, contains("\"save_bytes\":32768"), "catalog save_bytes field missing")) return false;
    if (!checkField(err, contains("\"fxdata_bytes\":" + std::to_string(fxdataBytes)),
                    "catalog fxdata_bytes field missing")) return false;
    if (!checkField(err, contains("\"fxdata_sha256\":" + jsonQuote(fxdataSha)),
                    "catalog fxdata_sha256 field missing")) return false;
    if (!checkField(err, contains("\"checkpoint_count\":" + std::to_string(results.size())),
                    "catalog checkpoint_count field missing")) return false;
    if (!checkField(err, contains("\"checkpoints\":["), "catalog checkpoints field missing")) return false;
    for (const CheckpointResult &result : results) {
        const CheckpointSpec &spec = *result.spec;
        if (!checkField(err, !spec.id.empty() && !spec.label.empty() && !spec.goal.empty() &&
                        !spec.region.empty() && !spec.category.empty(),
                        spec.id + ": catalog string field empty")) return false;
        if (!checkField(err, contains("\"id\":" + jsonQuote(spec.id)),
                        spec.id + ": catalog id missing")) return false;
        if (!checkField(err, contains("\"label\":" + jsonQuote(spec.label)),
                        spec.id + ": catalog label missing")) return false;
        if (!checkField(err, contains("\"goal\":" + jsonQuote(spec.goal)),
                        spec.id + ": catalog goal missing")) return false;
        if (!checkField(err, contains("\"region\":" + jsonQuote(spec.region)),
                        spec.id + ": catalog region missing")) return false;
        if (!checkField(err, contains("\"category\":" + jsonQuote(spec.category)),
                        spec.id + ": catalog category missing")) return false;
        if (!checkField(err, contains("\"x\":" + std::to_string(spec.x) +
                                     ",\"y\":" + std::to_string(spec.y) + ","),
                        spec.id + ": catalog coordinates missing")) return false;
        if (!checkField(err, contains("\"save\":" + jsonQuote(spec.id + ".bin")),
                        spec.id + ": catalog save filename missing")) return false;
        if (!checkField(err, contains("\"save_sha256\":" + jsonQuote(result.sha256)),
                        spec.id + ": catalog save_sha256 missing")) return false;
        if (!checkField(err, contains("\"party\":" + jsonQuote(partySummary(spec))),
                        spec.id + ": catalog party summary missing")) return false;
        if (!checkField(err, contains("\"flags_hex\":" + jsonQuote(
                            hexBytes(result.flags.data(), result.flags.size()))),
                        spec.id + ": catalog flags_hex missing")) return false;
    }
    size_t idCount = 0;
    size_t at = 0;
    while ((at = catalog.find("{\"id\":\"", at)) != std::string::npos) {
        ++idCount;
        at += 7;
    }
    if (!checkField(err, idCount == results.size(),
                    "catalog checkpoint object count mismatch")) return false;
    return true;
}

bool writeCatalogAndVerify(const std::string &outDir, const std::string &catalog,
                           const std::vector<CheckpointResult> &results,
                           size_t fxdataBytes, const std::string &fxdataSha, std::string &err)
{
    if (!validateCatalog(catalog, results, fxdataBytes, fxdataSha, err)) return false;
    const std::filesystem::path catalogPath = std::filesystem::path(outDir) / "catalog.json";
    if (!writeFile(catalogPath.string(), reinterpret_cast<const uint8_t *>(catalog.data()),
                   catalog.size(), err)) {
        return false;
    }
    std::vector<uint8_t> reread;
    if (!readFile(catalogPath.string(), reread, err)) return false;
    const std::string reloaded(reinterpret_cast<const char *>(reread.data()), reread.size());
    if (!checkField(err, reloaded == catalog, "catalog read-back mismatch")) return false;
    return validateCatalog(reloaded, results, fxdataBytes, fxdataSha, err);
}

void printUsage()
{
    std::cout << "Usage: playtest-saves [--out DIR] [--data-bin PATH]\n"
              << "  --out DIR       output directory (default build/playtest-saves)\n"
              << "  --data-bin PATH packed FX data image (default dist/fxdata-data.bin)\n";
}

} // namespace

CreatureData_t getCreatureFromStore(uint8_t id)
{
    CreatureData_t result{};
    if (gPackedData == nullptr || id >= Creature::SPECIES_COUNT) return result;
    const size_t offset = static_cast<size_t>(CreatureData::creatureData) +
                          static_cast<size_t>(id) * CREATURE_ROW_BYTES;
    if (offset + CREATURE_ROW_BYTES > gPackedData->size()) return result;
    const uint8_t *row = gPackedData->data() + offset;
    result.id = row[0];
    result.types = row[1];
    result.duelTypes = row[2];
    result.evoLevel = row[3];
    result.hpSeed = row[4];
    result.attackMask = row[5];
    return result;
}

uint8_t readCreatureMask(uint8_t id)
{
    if (gPackedData == nullptr || id >= Creature::SPECIES_COUNT) return 0;
    const size_t offset = static_cast<size_t>(AttackMasks::attackMask) + id;
    if (offset >= gPackedData->size()) return 0;
    return (*gPackedData)[offset];
}

int main(int argc, char **argv)
{
    std::string outDir = "build/playtest-saves";
    std::string dataPath = "dist/fxdata-data.bin";
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--out") {
            if (i + 1 >= argc) {
                std::cerr << "playtest-saves: --out requires a directory\n";
                printUsage();
                return 2;
            }
            outDir = argv[++i];
        } else if (arg == "--data-bin") {
            if (i + 1 >= argc) {
                std::cerr << "playtest-saves: --data-bin requires a path\n";
                printUsage();
                return 2;
            }
            dataPath = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        } else {
            std::cerr << "playtest-saves: unknown argument: " << arg << "\n";
            printUsage();
            return 2;
        }
    }
    if (outDir.empty()) {
        std::cerr << "playtest-saves: --out directory must not be empty\n";
        return 2;
    }

    std::vector<uint8_t> data;
    std::string err;
    if (!readFile(dataPath, data, err)) {
        std::cerr << "playtest-saves: data bin " << err
                  << "; run make gen or pass --data-bin dist/fxdata-data.bin\n";
        return 1;
    }
    if (data.size() != static_cast<size_t>(FX_DATA_BYTES)) {
        std::cerr << "playtest-saves: data bin size mismatch: " << dataPath
                  << " is " << data.size() << " bytes, expected FX_DATA_BYTES="
                  << static_cast<uint32_t>(FX_DATA_BYTES)
                  << "; run make gen or pass a current dist/fxdata-data.bin\n";
        return 1;
    }
    gPackedData = &data;
    if (!validatePackedInputs(data, err)) {
        std::cerr << "playtest-saves: " << err << "\n";
        return 1;
    }

    std::error_code ec;
    std::filesystem::create_directories(outDir, ec);
    if (ec || !std::filesystem::is_directory(outDir)) {
        std::cerr << "playtest-saves: unable to create output directory: " << outDir;
        if (ec) std::cerr << " (" << ec.message() << ")";
        std::cerr << "\n";
        return 1;
    }

    const std::vector<CheckpointSpec> specs = buildSpecs();
    std::vector<CheckpointResult> results;
    results.reserve(specs.size());
    for (const CheckpointSpec &spec : specs) {
        if (!validateCheckpointCell(spec, data, err)) {
            std::cerr << "playtest-saves: " << err << "\n";
            return 1;
        }
        CheckpointResult result;
        result.spec = &spec;
        if (!buildCheckpoint(spec, result.bytes, err)) {
            std::cerr << "playtest-saves: " << err << "\n";
            return 1;
        }
        const std::string savePath = (std::filesystem::path(outDir) / (spec.id + ".bin")).string();
        if (!writeFile(savePath, result.bytes.data(), result.bytes.size(), err)) {
            std::cerr << "playtest-saves: " << err << "\n";
            return 1;
        }
        // Self-verify from the bytes read back off disk through the real boot path.
        std::vector<uint8_t> diskBytes;
        if (!readFile(savePath, diskBytes, err)) {
            std::cerr << "playtest-saves: " << err << "\n";
            return 1;
        }
        if (diskBytes.size() != SAVE_BYTES) {
            std::cerr << "playtest-saves: " << spec.id << ": wrote " << diskBytes.size()
                      << " bytes, expected " << SAVE_BYTES << "\n";
            return 1;
        }
        std::array<uint8_t, SAVE_BYTES> verifiedBytes{};
        std::memcpy(verifiedBytes.data(), diskBytes.data(), verifiedBytes.size());
        if (!verifySave(spec, verifiedBytes, err)) {
            std::cerr << "playtest-saves: " << err << "\n";
            return 1;
        }
        result.bytes = verifiedBytes;
        result.sha256 = sha256Hex(verifiedBytes.data(), verifiedBytes.size());
        result.flags = flagsFromBits(spec.flagBits);
        result.defeated = defeatedFromLastRow(spec.lastDefeatedRow);
        results.push_back(result);
    }

    const std::string fxdataSha = sha256Hex(data.data(), data.size());
    const std::string catalog = buildCatalog(results, data.size(), fxdataSha);
    if (!writeCatalogAndVerify(outDir, catalog, results, data.size(), fxdataSha, err)) {
        std::cerr << "playtest-saves: " << err << "\n";
        return 1;
    }

    std::cout << "playtest-saves: verified " << results.size() << "/" << specs.size()
              << " checkpoints (" << SAVE_BYTES << " bytes each); wrote "
              << (std::filesystem::path(outDir) / "catalog.json").string() << "\n";
    return 0;
}
