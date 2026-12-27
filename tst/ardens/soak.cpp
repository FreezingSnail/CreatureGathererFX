// Read-only probes for 6639f03. The launcher checks the linked HEX and cart.
// Addresses below are byte addresses in avr-objdump -Cd, CPU PC is in words.
#include <absim.hpp>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <memory>

static unsigned reads, readBytes, musicBytes, programBytes, erases, writes;
static unsigned ticks, gap, maxGap, services, underruns, starts, pauses, resumes;
static unsigned battleFrames, worldFrames, faults, steps, battles, captains, records;
static uint64_t last, longest, pausedAt, longestPause, elapsed;
static unsigned low = 0xffff;

static void readFX(unsigned address) {
    ++readBytes;
    // Two catalog ranges in src/fxdata.h, before the save partition.
    unsigned offset = address - 0xf21700;
    if ((offset >= 0xb0cba && offset < 0xb9349) ||
        (offset >= 0xc8cbd && offset < 878777)) ++musicBytes;
}

static void observe(unsigned pc, uint64_t cycle, const uint8_t *d) {
    switch (pc * 2) {
    case 0x28ac: // Timer callback entry.
        ++ticks;
        maxGap = std::max(maxGap, ++gap);
        break;
    case 0x28de: { // Every due record, including extra zero-gap records.
        ++records;
        uint8_t available = d[0x1b0] - d[0x1af];
        if (!available || available < d[0x16f + (d[0x1af] & 63)]) ++underruns;
        break;
    }
    case 0x2902: // Timer rejected a record.
    case 0x3b28: // Invalid track header.
        ++faults;
        break;
    case 0x3b7e: ++starts; break; // Track prefill, separate from regular service.
    case 0x2a80:
        ++pauses;
        pausedAt = cycle;
        last = 0;
        break;
    case 0x57c8:
        ++resumes;
        longestPause = std::max(longestPause, cycle - pausedAt);
        break;
    case 0x61b6: // Main loop call to compact_fill after FX::display.
        ++services;
        if (d[0x817] == 1) ++battleFrames;
        if (d[0x817] == 0) ++worldFrames;
        gap = 0;
        if (last) longest = std::max(longest, cycle - last);
        last = cycle;
        break;
    }
}

// Built from local Ardens sources with observers in both CPU execution
// paths and the SPI flash device. No modifications to the Ardens checkout.
#include "absim_arduboy.cpp"

int main() {
    auto a = std::make_unique<absim::arduboy_t>();
    for (auto path : {"build/CreatureGathererFX.ino.hex", "dist/fxdata-data.bin", "dist/fxdata-save.bin"}) {
        std::ifstream f(path, std::ios::binary);
        if (!f || !a->load_file(path, f, strstr(path, "save") != nullptr).empty()) return 2;
    }
    auto &c = a->core_state.cpu;
    auto &d = c.data;
    c.enabled_autobreaks.reset();
    a->debugger_state.paused = false;
    auto run = [&](char key, int ms) {
        using namespace absim::reg::addr;
        d[PINB] = key == 'B' ? 0 : 16;
        d[PINE] = key == 'A' ? 0 : 64;
        d[PINF] = 0xf0 ^ (key == 'L' ? 32 : key == 'R' ? 64 : key == 'U' ? 128 : key == 'D' ? 16 : 0);
        auto end = c.cycle_count + ms * 16000ull;
        while (c.cycle_count < end) a->cycle();
        low = std::min(low, c.min_stack);
    };
    auto check = [&](bool ok, const char *stage) {
        if (ok) return;
        fprintf(stderr, "%s at %d,%d state=%d dialog=%d track=%d pauses=%u resumes=%u\n",
                stage, d[0x818], d[0x819], d[0x817], d[0x6d5], d[0x16e], pauses, resumes);
        exit(3);
    };
    auto at = [&](int x, int y) { return d[0x818] == x && d[0x819] == y && !d[0x817]; };
    auto tap = [&](char key) { run(key, 60); run('.', 100); };
    auto finish = [&]() {
        if (d[0x817] == 1) ++battles;
        for (int i = 0; i < 300 && (d[0x817] || d[0x6d5]); ++i) tap('A');
        check(!d[0x817] && !d[0x6d5], "return to world");
    };
    auto walk = [&](const char *path) {
        for (; *path; ++path) {
            int x = d[0x818], y = d[0x819];
            for (int i = 0; i < 500 && at(x, y); ++i) run(*path, 1);
            run('.', 40);
            check(abs(x - d[0x818]) + abs(y - d[0x819]) == 1, "walk");
            ++steps;
            finish();
            if (at(78, 76) && x < 74) return;
        }
    };
    run('.', 1000);
    tap('A');
    walk("RRR");
    tap('D');
    tap('A');
    finish();
    walk("LLLLLLLLLLLLL");
    tap('U');
    for (int i = 0; i < 6; ++i) tap('A');

    // Repeat the Trail approach with ordinary encounter RNG. Defeat can
    // return the player to town before the captain. Retain FX across resets.
    for (int lap = 1; lap <= 24; ++lap) {
        check(at(68, 76), "starter box");
        unsigned before = erases, programmed = programBytes;
        tap('B');
        tap('D');
        tap('D');
        tap('A');
        check(d[0x817] == 3 && d[0x1be], "muted save");
        run('.', 1200);
        check(at(68, 76) && d[0x1bb] && !d[0x1be] && erases > before &&
              programBytes > programmed, "save and resume");
        walk("LLLLULLLLLLLLLLLLDLLLLULLLLU");
        if (at(44, 74)) {
            tap('U');
            tap('A');
            check(at(20, 10), "Trail club");
            tap('U');
            tap('A');
            tap('A');
            check(d[0x817] == 1, "captain battle");
            ++captains;
            finish();
        }
        check(at(78, 76), "defeat recovery");
        printf("lap=%d ms=%llu battles=%u gap=%u underruns=%u errors=%u\n", lap,
               (unsigned long long)((elapsed + c.cycle_count) / 16000), battles, maxGap, underruns, faults);
        fflush(stdout);
        if (lap % 6 == 0) {
            elapsed += c.cycle_count;
            last = gap = 0;
            a->reset();
            run('.', 1000);
            check(at(68, 76) && d[0x1bb] && !d[0x6d5], "reload");
        } else walk("LLLLLLLLLL");
    }
    printf("total_ms=%llu records=%u captain_battles=%u wild_battles=%u\n",
           (unsigned long long)((elapsed + c.cycle_count) / 16000), records, captains, battles - captains);
    printf("steps=%u starts=%u services=%u world=%u battle=%u ticks=%u max_ticks=%u max_us=%llu "
           "pauses=%u resumes=%u max_pause_us=%llu min_sp=%u reads=%u bytes=%u music=%u "
           "programs=%u written=%u erases=%u\n", steps, starts, services, worldFrames,
           battleFrames, ticks, maxGap, (unsigned long long)(longest / 16), pauses, resumes,
           (unsigned long long)(longestPause / 16), low, reads, readBytes, musicBytes, writes,
           programBytes, erases);
    check(!faults && !underruns && maxGap <= 10 && pauses == 24 && resumes == 24 &&
          services && battleFrames && worldFrames && ticks && musicBytes && low >= 0x836 &&
          reads && writes && records && starts && captains && battles > captains &&
          elapsed >= 600ull * 16000000,
          "profile");
}
