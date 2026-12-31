#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <map>
#include <regex>
#include <cstring>
#include <iostream>
#include <rapidjson/document.h>
#include "../save-core/Host.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/creature/Evolution.hpp"
#include "src/lib/ReadData.hpp"
#include "src/item/ItemIds.hpp"
#include "src/engine/world/ClubDoors.hpp"

namespace fs = std::filesystem;
using namespace std;
extern SaveFile saveState;
SaveImage unpack(const string &);
string repack(const string &, const SaveImage &);
inline void check(bool ok, string why) {
    if (!ok)
        throw runtime_error(why);
}
string bytes(fs::path p) {
    ifstream f(p, ios::binary);
    check(f.good(), "Cannot open " + p.string());
    return {istreambuf_iterator<char>(f), {}};
}
rapidjson::Document jsonFile(string p) {
    rapidjson::Document d;
    d.Parse(bytes(p).c_str());
    check(!d.HasParseError(), "Check " + p);
    return d;
}
bool bit(const uint8_t *b, int i) {
    return b[i / 8] & (1 << (i % 8));
}
void mark(uint8_t *b, int i, bool v = true) {
    if (v)
        b[i / 8] |= 1 << (i % 8);
    else
        b[i / 8] &= ~(1 << (i % 8));
}
struct Quest {
    string name, reward;
    vector<pair<int, string>> steps;
};
struct Catalog {
    vector<uint8_t> packed;
    vector<string> names, lures, medicine, trainers, chests;
    map<int, string> flags;
    vector<Quest> quests;
    vector<int> captains;
    int started = 0;
    void init() {
        auto data = bytes("dist/fxdata-data.bin");
        check(data.size() == FX_DATA_BYTES && Evolution::evolutionSource < data.size(), "Run make gen and rebuild the editor");
        packed.assign(data.begin(), data.end());
        gPackedData = &packed;
        fxDataFake::dataBase = Evolution::evolutionSource;
        copy_n(packed.data() + fxDataFake::dataBase, min(sizeof fxDataFake::dataBytes, packed.size() - fxDataFake::dataBase), fxDataFake::dataBytes);
        auto roster = jsonFile("data/json/creatures.json");
        for (auto &r : roster.GetArray()) {
            check(r["id"].GetUint() == names.size() && getCreatureFromStore(names.size()).id == names.size(), "Roster differs from packed game");
            names.emplace_back(r["name"].GetString());
        }
        check(names.size() == Creature::SPECIES_COUNT, "Unexpected roster size");
        auto headings = [](string path, vector<string> &v) {
            ifstream f(path);
            string s;
            while (getline(f, s))
                if (s.rfind("## ", 0) == 0)
                    v.push_back(s.substr(s.find(' ', 3) + 1));
        };
        headings("data/text/lure-flavor.md", lures);
        headings("data/text/consumable-flavor.md", medicine);
        check(lures.size() == 14 && medicine.size() == item::CONSUMABLE_COUNT, "Check inventory headings");
        map<string, int> ids;
        string line;
        smatch match;
        regex re("uint16_t (flag_[A-Za-z0-9_]+) = ([0-9]+);");
        ifstream f("src/flags/flags.hpp");
        while (getline(f, line))
            if (regex_search(line, match, re)) {
                int i = stoi(match[2]);
                check(i < STORY_FLAG_BYTES * 8, "Flag outside save");
                ids[match[1]] = i;
                flags[i] = match[1].str().substr(5);
            }
        started = ids.at("flag_started");
        for (auto region : {"beta", "shellstone", "huskfield", "dewcap", "market", "crystal", "fossil"})
            captains.push_back(ids.at(string("flag_") + region + "_complete"));
        auto questsFile = jsonFile("data/questbook.json");
        check(questsFile.Size() == 56, "Quest count differs from reserved discovery bits");
        for (auto &q : questsFile.GetArray()) {
            const auto index = quests.size();
            const auto key = string("flag_quest_start_") + (index < 10 ? "0" : "") + to_string(index);
            const auto bit = ids.at(key);
            check(bit == 184 + index, "Quest discovery ID differs from save schema");
            flags[bit] = string("Discovered: ") + q["title"].GetString();
            Quest entry{q["title"].GetString(), q["reward"].GetString()};
            for (auto &s : q["steps"].GetArray())
                entry.steps.emplace_back(ids.at(s[0].GetString()), string(s[1].GetString()) + " " + s[2].GetString());
            quests.push_back(entry);
        }
        auto world = jsonFile("maps/world_map.json");
        map<string, string> first, rematches;
        for (auto &t : world["trainers"].GetArray()) {
            string key = t["key"].GetString();
            first[key] = string(t["name"].GetString()) + " (" + to_string(t["x"].GetInt()) + ", " + to_string(t["y"].GetInt()) + ")";
            for (auto &s : t["stages"].GetArray())
                if (string(s["key"].GetString()) == "rematch")
                    rematches[key] = first[key] + " rematch";
        }
        for (auto &p : first)
            trainers.push_back(p.second);
        for (auto &p : rematches)
            trainers.push_back(p.second);
        ifstream ch("src/engine/world/TreasureData.hpp");
        regex chest("[{]([0-9]+), *([0-9]+), *[0-9]+[}], *// (.*)");
        while (getline(ch, line))
            if (regex_search(line, match, chest))
                chests.push_back(match[3].str() + " (" + match[1].str() + ", " + match[2].str() + ")");
        check(chests.size() <= sizeof(WorldProgress::opened) * 8 && trainers.size() <= CHEST_BIT_BASE, "Progress exceeds save");
    }
} catalog;
int lureSlot(int i) {
    return i < 4 ? i * 3 + 2 : i + 8;
}
int maxHealth(StoreRecord r) {
    return levelHP(getCreatureFromStore(r.id).hpSeed, levelFromExp(r.exp));
}
string xy(int pos) {
    return to_string(pos % 256) + ", " + to_string(pos / 256);
}
struct State {
    SaveFile s{};
    array<StoreRecord, STORE_CAPACITY> slots{};
    bool operator==(const State &o) const {
        return !memcmp(&s, &o.s, sizeof s) && !memcmp(slots.data(), o.slots.data(), sizeof slots);
    }
    int party(int i) const {
        for (int j = 0; j < PARTY_MAX; j++)
            if (s.partySlots[j] == i)
                return j;
        return -1;
    }
    int hp(int i) const {
        return party(i) >= 0 ? s.partyHP[party(i)] : storeInstanceHP(slots[i]);
    }
    void health(int i, int n) {
        slots[i].hpEncoded = n + 1;
        if (party(i) >= 0)
            s.partyHP[party(i)] = n;
    }
    void own(int id) {
        worldProgress() = s.progress;
        recordOwned(id);
        s.progress = worldProgress();
    }
    void assign(int j, int i) {
        int old = party(i), replaced = s.partySlots[j], n = hp(i);
        if (old >= 0) {
            s.partySlots[old] = replaced;
            s.partyHP[old] = s.partyHP[j];
        }
        s.partySlots[j] = i;
        health(i, n);
    }
    void create(int i, int id, int level) {
        auto &r = slots[i];
        r = {};
        r.id = id;
        r.exp = levelExpThreshold(level);
        r.attackMask = CreatureEvolution::learnMaskFor(id, level, readCreatureMask(id));
        health(i, maxHealth(r));
        own(id);
    }
    bool walk(int pos) const {
        size_t off = raw_map_data + 2 * pos;
        auto w = worldDoorTile(catalog.packed.at(off) + 256 * catalog.packed.at(off + 1), s.flags);
        return TileProps::tileId(w) && TileProps::hasTileProp(w, TileProps::PROP_WALKABLE);
    }
    void validate() const {
        check(saveFileValid(s), "Invalid inventory or party mapping");
        for (int i = 0; i < STORE_CAPACITY; i++) {
            auto r = slots[i];
            if (r.id == 255) {
                check(party(i) < 0, "Party points at vacant slot");
                continue;
            }
            check(r.id < catalog.names.size() && r.attackMask <= 31, "Invalid record " + to_string(i));
            check(hp(i) <= maxHealth(r) && r.hpEncoded <= maxHealth(r) + 1, "Invalid HP in slot " + to_string(i));
        }
    }
};
State readState(const SaveImage &image) {
    State result;
    check(bootImage(image, result.s), "No committed v" + to_string(SAVE_VERSION) + " checkpoint. In game use B > SAVE > A, wait, then reopen.");
    for (int i = 0; i < STORE_CAPACITY; i++)
        check(storeRead(i, result.slots[i]), "Store read failed");
    result.validate();
    return result;
}
struct Document {
    fs::path path;
    string container;
    SaveImage image;
    State base;
    static Document open(fs::path path) {
        check(fs::file_size(path) <= 18 * 1024 * 1024, "Oversize file");
        Document d;
        d.path = path;
        auto b = bytes(path);
        if (path.extension() == ".save") {
            d.container = b;
            d.image = unpack(b);
        } else {
            check(b.size() == FX_SAVE_BYTES, "Expected a raw FX save or .save container");
            memcpy(d.image.data(), b.data(), b.size());
        }
        d.base = readState(d.image);
        return d;
    }
    SaveImage render(const State &edited) const {
        if (edited == base)
            return image;
        edited.validate();
        check(edited.s.playerLocation == base.s.playerLocation || edited.walk(edited.s.playerLocation), "Destination is blocked");
        check(bootImage(image, saveState), "Cannot boot source");
        // Stage final assignments before the first commit so old party HP cannot
        // overwrite edits on a member that moved to storage.
        saveState = edited.s;
        // Only the last commit leaves memory. Flush the game's 16 pending slots in batches.
        int pending = 0;
        for (int i = 0; i < STORE_CAPACITY; i++) {
            auto &r = edited.slots[i];
            if (!memcmp(&r, &base.slots[i], sizeof r))
                continue;
            if (pending == 16) {
                check(commitImage(saveState), "Intermediate save failed");
                pending = 0;
            }
            check(r.id == 255 ? storeRemove(i) : storeWrite(i, r), "Journal refused record");
            pending++;
        }
        saveState = edited.s;
        check(commitImage(saveState), "Commit failed");
        SaveImage out;
        copy_n(flashFakeData(), out.size(), out.data());
        check(readState(out) == edited, "Reload did not match edits");
        return out;
    }
    string encoded(const State &state, bool asContainer) const {
        auto raw = render(state);
        if (!asContainer)
            return string((char *)raw.data(), raw.size());
        check(!container.empty(), "Open an Ardens save to preserve its game ID");
        if (state == base)
            return container;
        auto b = repack(container, raw);
        check(unpack(b) == raw, "Ardens reload mismatch");
        return b;
    }
};
