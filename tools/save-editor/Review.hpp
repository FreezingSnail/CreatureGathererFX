#pragma once
#include "Model.hpp"
#include <chrono>
#include <fcntl.h>
#include <unistd.h>
#include <random>

fs::path exportsDir = "../Open-Bay-Review/Edits";
string describe(const State &a, int slot) {
    if (slot == 255 || a.slots[slot].id == 255)
        return "Empty";
    auto r = a.slots[slot];
    return "#" + to_string(slot) + " " + catalog.names[r.id] + "  Lv " + to_string(levelFromExp(r.exp)) + "  HP " + to_string(a.hp(slot)) + "/" + to_string(maxHealth(r)) + "  XP " + to_string(r.exp) +
           "  kit " + to_string(r.attackMask);
}
vector<string> diff(const State &a, const State &b) {
    vector<string> out;
    auto change = [&](string name, string before, string after) {
        if (before != after)
            out.push_back(name + "    " + before + "  ->  " + after);
    };
    auto number = [&](string label, int x, int y) { change(label, to_string(x), to_string(y)); };
    auto flags = [&](string name, const uint8_t *x, const uint8_t *y, int i) {
        if (bit(x, i) != bit(y, i))
            out.push_back((bit(y, i) ? "+  " : "-  ") + name);
    };
    auto &x = a.s;
    auto &y = b.s;
    change("Last healer", xy(x.lastHealer), xy(y.lastHealer));
    change("Location", xy(x.playerLocation), xy(y.playerLocation));
    number("Coins", x.coins, y.coins);
    for (int i = 0; i < PARTY_MAX; i++)
        change("Party " + to_string(i + 1), describe(a, x.partySlots[i]), describe(b, y.partySlots[i]));
    for (int i = 0; i < STORE_CAPACITY; i++)
        change("Collection", describe(a, i), describe(b, i));
    for (int i = 0; i < catalog.lures.size(); i++) {
        int k = lureSlot(i);
        number(catalog.lures[i], x.lures[k], y.lures[k]);
    }
    for (int i = 0; i < catalog.medicine.size(); i++)
        number(catalog.medicine[i], x.consumables[i], y.consumables[i]);
    for (auto &[i, n] : catalog.flags)
        flags(n, x.flags, y.flags, i);
    for (int i = 0; i < catalog.trainers.size(); i++)
        flags(catalog.trainers[i], x.progress.defeated, y.progress.defeated, i);
    for (int i = 0; i < catalog.chests.size(); i++)
        flags(catalog.chests[i], x.progress.opened, y.progress.opened, i);
    for (int i = 0; i < sizeof(x.lureBookReserved) * 8; i++)
        flags("Lure book bit " + to_string(i), x.lureBookReserved, y.lureBookReserved, i);
    for (int i = 0; i < sizeof(x.keyItems) * 8; i++)
        flags("Key item " + to_string(i), x.keyItems, y.keyItems, i);
    auto status = [](const State &st, int i) {
        worldProgress() = st.s.progress;
        auto c = speciesStatus(i);
        return c == 'O' ? "owned" : c == 'S' ? "seen" : "unknown";
    };
    for (int i = 0; i < catalog.names.size(); i++)
        change(catalog.names[i], status(a, i), status(b, i));
    return out;
}
// Never truncate a source, an earlier export, or an existing symlink.
void exclusive(fs::path path, const string &text) {
    int fd = open(path.c_str(), O_CREAT | O_WRONLY | O_EXCL, 0600);
    check(fd >= 0, "Cannot create " + path.string());
    ssize_t n = write(fd, text.data(), text.size());
    bool ok = close(fd) == 0 && n == text.size();
    if (!ok)
        fs::remove(path);
    check(ok, "Incomplete write");
}
fs::path exportCopy(const Document &doc, const State &s, bool container) {
    auto b = doc.encoded(s, container);
    fs::create_directories(exportsDir);
    auto now = chrono::system_clock::now();
    auto t = chrono::system_clock::to_time_t(now);
    char stamp[40];
    strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", localtime(&t));
    auto path = exportsDir / (string(stamp) + "-" + to_string(random_device{}()) + (container ? ".save" : ".bin"));
    exclusive(path, b);
    check(Document::open(path).base == s, "Disk verification failed");
    ostringstream report;
    report << "Source: " << doc.path << "\nFormat: " << int(SAVE_VERSION) << "\n";
    for (auto &line : diff(doc.base, s))
        report << line << "\n";
    exclusive(path.string() + ".txt", report.str());
    return path;
}
fs::path prepareRun(const Document &doc, const State &s) {
    auto path = exportCopy(doc, s, false);
    string data(catalog.packed.begin(), catalog.packed.end());
    string tag = path.stem().string();
    check(data.size() + tag.size() <= (FX_SAVE_PAGE - FX_DATA_PAGE) * 256u, "Insufficient padding for isolation");
    auto dir = exportsDir / path.stem();
    check(fs::create_directory(dir), "Run folder exists");
    exclusive(dir / "data.bin", data + tag);
    exclusive(dir / "game.hex", bytes("build/CreatureGathererFX.ino.hex"));
    exclusive(dir / "seed.bin", bytes(path));
    return fs::absolute(dir);
}
