#pragma once
#include "Review.hpp"
#include <SDL3/SDL.h>
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"

using namespace ImGui;
void label(string t) {
    TextUnformatted(t.c_str());
}
void note(string t) {
    TextWrapped("%s", t.c_str());
}
bool matches(string text, const char *query) {
    return strcasestr(text.c_str(), query);
}
bool fieldTool(const string &n) {
    static const regex tools("z*_tools_(rod|hook|brush)");
    return regex_match(n, tools);
}
void toggle(string name, uint8_t *bytes, int index) {
    bool v = bit(bytes, index);
    if (Checkbox(name.c_str(), &v))
        mark(bytes, index, v);
}
bool numeric(string name, uint8_t &v, int max) {
    int n = v;
    SetNextItemWidth(180);
    if (InputInt(name.c_str(), &n)) {
        v = clamp(n, 0, max);
        return true;
    }
    return false;
}
void portrait(int id) {
    auto p = GetCursorScreenPos();
    auto *draw = GetWindowDrawList();
    draw->AddRectFilled(p, {p.x + 80, p.y + 80}, IM_COL32(27, 87, 88, 255), 10);
    for (int y = 0; y < 48; y++)
        for (int x = 0; x < 48; x++) {
            // Even frames are front views. Each eight-pixel column has a mask byte.
            constexpr int frameBytes = battleSprites48Width * battleSprites48Height / 4;
            auto offset = battleSprites48 + 4 + 2 * frameBytes * id + 2 * (battleSprites48Width * (y / 8) + x);
            if (catalog.packed[offset + 1] & (1 << (y % 8)))
                draw->AddRectFilled({p.x + 4 + 1.5f * x, p.y + 4 + 1.5f * y}, {p.x + 5.5f + 1.5f * x, p.y + 5.5f + 1.5f * y},
                                    (catalog.packed[offset] & (1 << (y % 8))) ? IM_COL32(255, 255, 248, 255) : IM_COL32(17, 48, 53, 255));
        }
    Dummy({80, 80});
}
struct Editor {
    Document doc{};
    State current{}, comparison{};
    vector<State> undo, redo;
    vector<fs::path> files;
    string message = "Choose a checkpoint or drop a .bin or .save file.", compared;
    bool loaded = false, editing = false, compareMode = false;
    int page = 0, selected = 0, species = 0;
    char search[100]{};
    fs::path campaign;
    void refresh() {
        string cache;
        ifstream("../Open-Bay-Review/cache-name") >> cache;
        campaign.clear();
        if (regex_match(cache, regex("absim_[a-f0-9]+[.]save")))
            campaign = fs::path(getenv("HOME")) / "Library/Application Support/Ardens" / cache;
        files.clear();
        for (auto dir : {exportsDir, fs::path("../Open-Bay-Review"), fs::path("build/playtest-saves"), fs::path(getenv("HOME")) / "Library/Application Support/Ardens"}) {
            if (!fs::is_directory(dir))
                continue;
            vector<fs::path> group;
            for (auto &f : fs::directory_iterator(dir)) {
                auto p = f.path();
                if (f.is_regular_file() && (p.extension() == ".save" || (p.extension() == ".bin" && p.filename() != "blank.bin" && p.filename() != "data.bin")))
                    group.push_back(p);
            }
            // Cache files can change while an emulator is running.
            map<fs::path, fs::file_time_type> times;
            for (auto &path : group)
                times[path] = fs::last_write_time(path);
            sort(group.begin(), group.end(), [&](auto &a, auto &b) { return times[a] > times[b]; });
            files.insert(files.end(), group.begin(), group.end());
        }
    }
    void openFile(fs::path path) {
        try {
            if (compareMode && loaded) {
                comparison = Document::open(path).base;
                compared = path.filename();
                page = 10;
                compareMode = false;
                message = "Comparing against " + compared;
                return;
            }
            check(!loaded || current == doc.base, "Export or discard pending edits first.");
            doc = Document::open(path);
            current = doc.base;
            undo.clear();
            redo.clear();
            compared.clear();
            loaded = true;
            editing = false;
            page = 1;
            search[0] = 0;
            selected = 0;
            message = "Source protected. Enable editing to change a copy.";
        } catch (exception &e) {
            message = e.what();
        }
    }
    void library() {
        if (!campaign.empty()) {
            if (Button("Review campaign"))
                openFile(campaign);
            SameLine();
            label(campaign.filename().string());
        }
        if (Button("Fresh start"))
            openFile("build/playtest-saves/fresh_start.bin");
        SameLine();
        if (Button("Postgame"))
            openFile("build/playtest-saves/postgame_bridge.bin");
        SameLine();
        if (Button("Refresh"))
            refresh();
        if (loaded) {
            SameLine();
            Checkbox("Compare with current", &compareMode);
        }
        note("Drop a file here or select a save below. Ardens cache files may belong to other games. Only open known Open Bay files.");
        fs::path last;
        for (auto &p : files) {
            if (!matches(p.filename(), search))
                continue;
            if (last != p.parent_path()) {
                last = p.parent_path();
                SeparatorText(last.string().c_str());
            }
            if (Selectable((p.filename().string() + "##" + p.string()).c_str()))
                openFile(p);
        }
    }
    void overview() {
        auto &s = current.s;
        int owned = 0, seen = 0, filled = 0, done = 0;
        worldProgress() = s.progress;
        for (int i = 0; i < catalog.names.size(); i++) {
            owned += speciesStatus(i) == 'O';
            seen += speciesStatus(i) != 0;
        }
        for (auto &r : current.slots)
            filled += r.id != 255;
        for (auto &q : catalog.quests)
            done += all_of(q.steps.begin(), q.steps.end(), [&](auto &p) { return bit(s.flags, p.first); });
        Text("Position   %s      Coins   %u      Records   %d / %d", xy(s.playerLocation).c_str(), s.coins, filled, STORE_CAPACITY);
        int wins = 0;
        for (int i : catalog.captains)
            wins += bit(s.flags, i);
        Text("Captains   %d / %zu", wins, catalog.captains.size());
        Text("Seen   %d      Owned   %d      Completed cards   %d / %zu", seen, owned, done, catalog.quests.size());
        SeparatorText("Active party");
        for (int j = 0; j < PARTY_MAX; j++) {
            int i = s.partySlots[j];
            if (i == 255) {
                Text("Slot %d   Empty", j + 1);
                continue;
            }
            portrait(current.slots[i].id);
            SameLine();
            BeginGroup();
            label(describe(current, i));
            if (Button(("Inspect slot " + to_string(j + 1)).c_str())) {
                page = 2;
                selected = i;
                search[0] = 0;
            }
            EndGroup();
        }
        SeparatorText("Playtest presets");
        BeginDisabled(!editing);
        if (Button("Heal party"))
            for (auto i : s.partySlots)
                if (i != 255)
                    current.health(i, maxHealth(current.slots[i]));
        SameLine();
        if (Button("All common lures"))
            for (int i = 0; i < 4; i++) {
                s.lures[lureSlot(i)] = item::COUNT_MAX;
                mark(s.lureBookReserved, i);
            }
        SameLine();
        if (Button("Fill empty slots"))
            for (int i = 0; i < STORE_CAPACITY; i++)
                if (current.slots[i].id == 255)
                    current.create(i, i % catalog.names.size(), 3);
        if (Button("Give field tools"))
            for (auto &[i, name] : catalog.flags)
                if (fieldTool(name))
                    mark(s.flags, i);
        SameLine();
        static int partyLevel = 10;
        SetNextItemWidth(150);
        SliderInt("##level", &partyLevel, 1, LEVEL_MAX, "Level %d");
        SameLine();
        if (Button("Set level, reset moves and heal"))
            for (auto i : s.partySlots)
                if (i != 255)
                    current.create(i, current.slots[i].id, partyLevel);
        EndDisabled();
        SeparatorText("Diagnostics");
        for (auto &r : current.slots)
            if (r.id != 255 && speciesStatus(r.id) != 'O') {
                note("Collection contains an unowned species. Review Compendium edits.");
                break;
            }
        if (!current.walk(s.playerLocation))
            note("Position needs review. This tile is blocked in the packed map.");
        if (bit(s.flags, catalog.started) && !filled)
            note("Starter chosen but collection empty.");
        if (filled && !bit(s.flags, catalog.started))
            note("Starter event is incomplete. Adding records does not run story scripts.");
        if (filled && none_of(begin(s.partyHP), end(s.partyHP), [](int hp) { return hp > 0; }))
            note("No conscious party member. Assign or heal a creature.");
        note("Location and flag edits can bypass scripts. Check changes before launching.");
    }
    void collection() {
        BeginChild("list", {245, 0}, ImGuiChildFlags_Borders);
        for (int i = 0; i < STORE_CAPACITY; i++) {
            auto id = current.slots[i].id;
            string n = to_string(i) + "   " + (id == 255 ? "Empty" : catalog.names[id]);
            if (current.party(i) >= 0)
                n += "   P" + to_string(current.party(i) + 1);
            if (matches(n, search) && Selectable(n.c_str(), i == selected))
                selected = i;
        }
        EndChild();
        SameLine();
        BeginChild("details");
        int i = selected;
        auto &r = current.slots[i];
        SeparatorText(("Record " + to_string(i)).c_str());
        if (r.id != 255) {
            portrait(r.id);
            SameLine();
            note(describe(current, i));
        }
        BeginDisabled(!editing);
        SetNextItemWidth(220);
        if (BeginCombo("Species", catalog.names[species].c_str())) {
            for (int k = 0; k < catalog.names.size(); k++)
                if (Selectable(catalog.names[k].c_str(), species == k))
                    species = k;
            EndCombo();
        }
        if (Button(r.id == 255 ? "Add at level 3" : "Replace and reset kit"))
            current.create(i, species, r.id == 255 ? 3 : levelFromExp(r.exp));
        if (r.id != 255) {
            int lv = levelFromExp(r.exp), xp = r.exp, hp = current.hp(i);
            SetNextItemWidth(200);
            if (InputInt("Level", &lv))
                xp = levelExpThreshold(clamp(lv, 1, int(LEVEL_MAX)));
            SetNextItemWidth(200);
            InputInt("Experience", &xp);
            r.exp = clamp(xp, 0, int(levelExpThreshold(LEVEL_MAX)));
            SetNextItemWidth(200);
            InputInt("HP", &hp);
            hp = clamp(hp, 0, maxHealth(r));
            if (hp != current.hp(i) || r.hpEncoded > maxHealth(r) + 1)
                current.health(i, hp);
            if (Button("Restore authored moves"))
                r.attackMask = CreatureEvolution::learnMaskFor(r.id, levelFromExp(r.exp), readCreatureMask(r.id));
            int m = 0;
            for (auto name : {"Spirit", "Water", "Earth", "Fire", "Plant"}) {
                toggle(name, &r.attackMask, m++);
            }
            int target = CreatureEvolution::targetFor(r.id, levelFromExp(r.exp));
            if (target != 255 && Button(("Evolve into " + catalog.names[target]).c_str())) {
                int missing = maxHealth(r) - hp;
                auto exp = r.exp;
                current.create(i, target, levelFromExp(exp));
                r.exp = exp;
                current.health(i, hp ? max(1, maxHealth(r) - missing) : 0);
            }
            SeparatorText("Assign or swap");
            for (int j = 0; j < PARTY_MAX; j++) {
                if (j)
                    SameLine();
                if (Button(("Party " + to_string(j + 1)).c_str()))
                    current.assign(j, i);
            }
            if (Button("Duplicate")) {
                for (int k = 0; k < STORE_CAPACITY; k++)
                    if (current.slots[k].id == 255) {
                        current.slots[k] = r;
                        selected = k;
                        break;
                    }
            }
            SameLine();
            BeginDisabled(current.party(i) >= 0);
            if (Button("Remove stored copy")) {
                r = {};
                r.id = 255;
            }
            EndDisabled();
        }
        EndDisabled();
        EndChild();
    }
    void inventory() {
        numeric("Coins", current.s.coins, COIN_MAX);
        SeparatorText("Lures");
        for (int i = 0; i < catalog.lures.size(); i++) {
            auto &v = current.s.lures[lureSlot(i)];
            if (numeric(catalog.lures[i], v, item::COUNT_MAX) && v)
                mark(current.s.lureBookReserved, i);
        }
        SeparatorText("Medicine");
        for (int i = 0; i < catalog.medicine.size(); i++)
            numeric(catalog.medicine[i], current.s.consumables[i], item::COUNT_MAX);
        SeparatorText("Field tools");
        for (auto &[i, n] : catalog.flags)
            if (fieldTool(n))
                toggle(n.substr(n.rfind('_') + 1), current.s.flags, i);
        SeparatorText("Key items");
        for (int i = 0; i < item::KEY_ITEM_COUNT; i++)
            toggle("Key bit " + to_string(i), current.s.keyItems, i);
    }
    void world() {
        auto &pos = current.s.playerLocation;
        Text("Last healer   %s", xy(current.s.lastHealer).c_str());
        if (editing && Button("Set last healer to current tile") && current.walk(pos))
            current.s.lastHealer = pos;
        Text("Tile %s    Select a walkable destination", xy(pos).c_str());
        auto origin = GetCursorScreenPos();
        auto *d = GetWindowDrawList();
        InvisibleButton("map", {512, 512});
        for (int y = 0; y < 256; y++)
            for (int x = 0; x < 256; x++)
                if (current.walk(y * 256 + x))
                    d->AddRectFilled({origin.x + 2 * x, origin.y + 2 * y}, {origin.x + 2 * x + 2, origin.y + 2 * y + 2}, IM_COL32(64, 151, 145, 255));
        if (IsItemHovered()) {
            auto m = GetMousePos();
            int tile = int((m.x - origin.x) / 2) + 256 * int((m.y - origin.y) / 2);
            SetTooltip("%s", xy(tile).c_str());
            if (editing && IsItemClicked() && current.walk(tile))
                pos = tile;
        }
        d->AddCircleFilled({origin.x + 2 * (pos % 256) + 1, origin.y + 2 * (pos / 256) + 1}, 5, IM_COL32(255, 185, 71, 255));
        note("Walkability only. A tile can still be isolated or trigger an event.");
    }
    void progress() {
        auto &s = current.s;
        if (page == 4) {
            note("History flags only. Removing ownership does not release a creature.");
            worldProgress() = s.progress;
            for (int i = 0; i < catalog.names.size(); i++) {
                if (!matches(catalog.names[i], search))
                    continue;
                PushID(i);
                auto st = speciesStatus(i);
                int v = st == 'O' ? 2 : st == 'S' ? 1 : 0;
                SetNextItemWidth(130);
                if (Combo(catalog.names[i].c_str(), &v, "Unknown\0Seen\0Owned\0")) {
                    auto &b = worldProgress().species[i % 64];
                    b &= i < 64 ? 0xa0 : 0x5f;
                    if (v == 1)
                        recordSeen(i);
                    if (v == 2)
                        recordOwned(i);
                    s.progress = worldProgress();
                }
                PopID();
            }
            SeparatorText("Discovered lures");
            for (int i = 0; i < catalog.lures.size(); i++)
                toggle(catalog.lures[i], s.lureBookReserved, i);
        }
        if (page == 6) {
            note("Steps share flags with other cards and the world. Checking a step does not grant its scripted reward.");
            int n = 0;
            for (auto &q : catalog.quests) {
                string name = to_string(++n) + "   " + q.name + "   /   " + q.reward;
                if (!matches(name, search))
                    continue;
                int count = 0;
                for (auto &p : q.steps)
                    count += bit(s.flags, p.first);
                if (TreeNode((name + "   " + to_string(count) + "/" + to_string(q.steps.size()) + "###q" + to_string(n)).c_str())) {
                    BeginDisabled(!editing);
                    for (auto &[i, text] : q.steps)
                        toggle(text, s.flags, i);
                    EndDisabled();
                    TreePop();
                }
            }
        }
        if (page == 7 || page == 8) {
            auto &names = page == 7 ? catalog.trainers : catalog.chests;
            for (int i = 0; i < names.size(); i++)
                if (matches(names[i], search))
                    toggle(to_string(i) + "   " + names[i], page == 7 ? s.progress.defeated : s.progress.opened, i);
        }
        if (page == 9) {
            note("Advanced. Clearing a victory flag does not clear its trainer, puzzle or reward bits.");
            for (auto &[i, name] : catalog.flags)
                if (matches(name, search))
                    toggle(to_string(i) + "   " + name, s.flags, i);
        }
    }
    void review() {
        if (!compared.empty()) {
            label("Baseline: " + compared);
            if (Button("Use original as baseline"))
                compared.clear();
        }
        auto changes = diff(compared.empty() ? doc.base : comparison, current);
        Text("%zu differences", changes.size());
        for (auto &line : changes)
            if (matches(line, search))
                label(line);
    }
    void output(bool container, bool launch) {
        try {
            if (!launch) {
                auto path = exportCopy(doc, current, container);
                message = "Verified " + path.string();
                doc = Document::open(path);
                undo.clear();
                redo.clear();
                compared.clear();
                editing = false;
                refresh();
            } else {
                auto dir = prepareRun(doc, current);
                string exe = getenv("ARDENS") ? getenv("ARDENS") : string(getenv("HOME")) + "/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens";
                string hex = "file=" + (dir / "game.hex").string(), data = "file=" + (dir / "data.bin").string(), seed = "save=" + (dir / "seed.bin").string();
                const char *args[] = {exe.c_str(), "fxport=d1", "display=ssd1306", hex.c_str(), data.c_str(), seed.c_str(), nullptr};
                auto *p = SDL_CreateProcess(args, false);
                if (!p)
                    throw runtime_error(SDL_GetError());
                SDL_DestroyProcess(p);
                message = "Launched isolated copy " + dir.filename().string();
                refresh();
            }
        } catch (exception &e) {
            message = e.what();
        }
    }
    void frame() {
        SetNextWindowPos({0, 0});
        SetNextWindowSize(GetIO().DisplaySize);
        Begin("Save Editor", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        const char *tabs[] = {"Library", "Overview", "Party & collection", "Inventory", "Compendium", "World", "Questbook", "Trainers", "Treasure", "Story flags", "Changes"};
        TextColored({.54f, .91f, .8f, 1}, "OPEN BAY    /    SAVE EDITOR     v%d", SAVE_VERSION);
        SameLine(315);
        if (loaded)
            label(doc.path.filename().string() + (current == doc.base ? "" : "   *"));
        Separator();
        BeginChild("sidebar", {195, -78});
        for (int i = 0; i < size(tabs); i++) {
            BeginDisabled(i > 0 && !loaded);
            if (Selectable(tabs[i], page == i, 0, {0, 29})) {
                page = i;
                search[0] = 0;
                compareMode = false;
            }
            EndDisabled();
        }
        if (loaded) {
            Separator();
            Checkbox("Enable edits", &editing);
            BeginDisabled(!editing || undo.empty());
            if (Button("Undo")) {
                redo.push_back(current);
                current = undo.back();
                undo.pop_back();
            }
            EndDisabled();
            SameLine();
            BeginDisabled(!editing || redo.empty());
            if (Button("Redo")) {
                undo.push_back(current);
                current = redo.back();
                redo.pop_back();
            }
            EndDisabled();
            if (Button("Discard edits"))
                OpenPopup("Discard?");
            if (BeginPopupModal("Discard?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                label("Return to the original save?");
                if (Button("Discard")) {
                    current = doc.base;
                    undo.clear();
                    redo.clear();
                    CloseCurrentPopup();
                }
                SameLine();
                if (Button("Cancel"))
                    CloseCurrentPopup();
                EndPopup();
            }
        }
        EndChild();
        SameLine();
        BeginChild("workspace", {0, -78});
        SeparatorText(tabs[page]);
        if (page != 1 && page != 3 && page != 5) {
            SetNextItemWidth(-1);
            InputTextWithHint("##search", "Filter by name", search, sizeof search);
        }
        BeginChild(tabs[page]);
        int oldPage = page;
        State previous = current;
        if (page == 0)
            library();
        else if (page == 1)
            overview();
        else if (page == 2)
            collection();
        else if (page == 10)
            review();
        else {
            BeginDisabled(!editing && page != 6 && page != 5);
            if (page == 3)
                inventory();
            else if (page == 5)
                world();
            else
                progress();
            EndDisabled();
        }
        if (oldPage != 0 && !(previous == current)) {
            if (!editing)
                current = previous;
            else {
                undo.push_back(previous);
                redo.clear();
            }
        }
        EndChild();
        EndChild();
        Separator();
        BeginDisabled(!loaded);
        if (Button("Export .bin"))
            OpenPopup("Export raw copy");
        SameLine();
        BeginDisabled(doc.container.empty());
        if (Button("Export .save"))
            OpenPopup("Export Ardens copy");
        EndDisabled();
        SameLine();
        if (Button("Launch isolated copy"))
            OpenPopup("Test in Ardens");
        SameLine();
        if (Button("Show exports")) {
            fs::create_directories(exportsDir);
            SDL_OpenURL(("file://" + fs::canonical(exportsDir).string()).c_str());
        }
        EndDisabled();
        int action = 0;
        for (auto title : {"Export raw copy", "Export Ardens copy", "Test in Ardens"}) {
            SetNextWindowSize({600, 420}, ImGuiCond_Appearing);
            if (BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoSavedSettings)) {
                note("The original stays untouched. A new copy and change report go to Open-Bay-Review/Edits.");
                auto changes = diff(doc.base, current);
                Text("%zu changes from source", changes.size());
                BeginChild("edits", {0, -45});
                for (auto &line : changes)
                    note(line);
                EndChild();
                if (Button("Confirm")) {
                    output(action == 1, action == 2);
                    CloseCurrentPopup();
                }
                SameLine();
                if (Button("Cancel"))
                    CloseCurrentPopup();
                EndPopup();
            }
            ++action;
        }
        note(message);
        End();
    }
};
