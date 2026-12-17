// Lightweight host validator for the current (work-in-progress) music content.
//
// Contract under test: every row of data/music/catalog.tsv names a packaged
// 0xD2 register-write stream whose file has the catalogued size and obeys the
// compact streaming-loop authoring constraints, the device table in
// src/audio/MusicCatalog.hpp has matching entries in the same order and sizes,
// and the generated src/fxdata.h publishes each music_* symbol in append-only
// order. No song sizes or traces are pinned: content may change each build.
//
// Stream framing (see data/music/README.md and tools/convert-music.c):
//   byte 0      0xD2 magic
//   u24 LE      loop_start_rel (record boundary; upper byte 0)
//   records     <even total length 2..64> <gap 0..0x7F> (offset,value)*
//               offset 0..15 addresses flat osc_params_array bytes
//               (mod, vol, phase low/high per channel); 0xFF writes tempo
//   0x00        END, the loop boundary, at the final stream byte
//
// Authoring restrictions validated here: register/tempo ranges (volume <= 127,
// tempo >= 8), noise phase resets emit an adjacent pair of offsets 15 then 14,
// streaming end and loop positions fit the 16-bit relative representation,
// loop entry is a record boundary with a nonzero gap (advancing time), and a
// refill simulation across loop wraps completes without underrun.
//
// Usage: music_catalog_test [repo-root]

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr uint8_t kStreamMagic = 0xD2;
constexpr size_t kLoopHeader = 4;
constexpr uint8_t kRing = 64;
constexpr uint8_t kChunk = 16;
constexpr size_t kMaxStreamBytes = 0x10000; // 16-bit end position (len-1 <= 0xFFFF)

struct Row {
    std::string theme;
    std::string symbol;
    unsigned bytes = 0;
    std::string file;
};

struct TrackEntry {
    std::string symbol;
    unsigned bytes = 0;
};

class Report {
  public:
    void check(bool ok, const std::string &label, const std::string &detail = std::string()) {
        if (ok) {
            ++passes_;
            return;
        }
        failures_.push_back({label, detail});
    }

    int finish() const {
        for (const auto &failure : failures_) {
            std::cout << "FAIL " << failure.first << "\n     " << failure.second << "\n";
        }
        std::cout << "music catalog: " << passes_ << " passed, " << failures_.size() << " failed\n";
        return failures_.empty() ? 0 : 1;
    }

  private:
    std::vector<std::pair<std::string, std::string>> failures_;
    unsigned passes_ = 0;
};

bool readText(const std::string &path, std::string &out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    out = buffer.str();
    return true;
}

bool readBytes(const std::string &path, std::vector<uint8_t> &out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

std::string join(const std::string &root, const std::string &relative) {
    if (root.empty() || root == ".") return relative;
    return root + "/" + relative;
}

std::vector<std::string> splitTabs(const std::string &line) {
    std::vector<std::string> fields;
    size_t start = 0;
    while (true) {
        const size_t tab = line.find('\t', start);
        fields.push_back(line.substr(start, tab - start));
        if (tab == std::string::npos) break;
        start = tab + 1;
    }
    return fields;
}

bool parseCatalog(const std::string &text, std::vector<Row> &rows, std::string &error) {
    std::istringstream in(text);
    std::string line;
    bool header = true;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (header) {
            header = false;
            if (line != "theme\tsymbol\tbytes\tfile") {
                error = "unexpected header: " + line;
                return false;
            }
            continue;
        }
        const auto fields = splitTabs(line);
        if (fields.size() != 4) {
            error = "expected 4 tab-separated fields in: " + line;
            return false;
        }
        Row row;
        row.theme = fields[0];
        row.symbol = fields[1];
        row.file = fields[3];
        try {
            row.bytes = static_cast<unsigned>(std::stoul(fields[2]));
        } catch (...) {
            error = "non-numeric byte count in: " + line;
            return false;
        }
        rows.push_back(row);
    }
    return true;
}

// Extracts the ordered {symbol, bytes} entries from the kMusicTracks
// initializer in src/audio/MusicCatalog.hpp. Whitespace is not significant.
bool parseDeviceTable(const std::string &text, std::vector<TrackEntry> &tracks,
                      std::string &error) {
    const size_t name = text.find("kMusicTracks");
    if (name == std::string::npos) {
        error = "kMusicTracks initializer not found";
        return false;
    }
    const size_t begin = text.find('{', name);
    const size_t endBrace = begin == std::string::npos ? std::string::npos : text.find("};", begin);
    if (begin == std::string::npos || endBrace == std::string::npos) {
        error = "kMusicTracks initializer has no terminator";
        return false;
    }
    const std::string region = text.substr(begin, endBrace - begin + 1);
    static const std::regex entryPattern(
        "\\{\\s*([A-Za-z_][A-Za-z0-9_]*)\\s*,\\s*([0-9]+)\\s*\\}");
    for (std::sregex_iterator it(region.begin(), region.end(), entryPattern), end; it != end;
         ++it) {
        TrackEntry entry;
        entry.symbol = (*it)[1].str();
        entry.bytes = static_cast<unsigned>(std::stoul((*it)[2].str()));
        tracks.push_back(entry);
    }
    if (tracks.empty()) {
        error = "kMusicTracks initializer has no entries";
        return false;
    }
    return true;
}

// Validates the specialized player's D2 stream contract. Returns an empty
// string on success, otherwise a diagnostic naming the first defect.
std::string validateStream(const std::string &theme, const std::vector<uint8_t> &data) {
    if (data.size() < kLoopHeader + 1) {
        return theme + ": stream is " + std::to_string(data.size()) + " bytes, shorter than the header";
    }
    if (data.size() > kMaxStreamBytes) {
        return theme + ": stream length " + std::to_string(data.size()) +
               " exceeds the 16-bit end-position bound " + std::to_string(kMaxStreamBytes);
    }
    if (data[0] != kStreamMagic) {
        char buffer[96];
        std::snprintf(buffer, sizeof(buffer), "%s: magic 0x%02X, expected 0xD2",
                      theme.c_str(), data[0]);
        return buffer;
    }
    if (data[3] != 0) {
        char buffer[96];
        std::snprintf(buffer, sizeof(buffer), "%s: loop_start_rel 0x%02X%02X%02X exceeds 16 bits",
                      theme.c_str(), data[3], data[2], data[1]);
        return buffer;
    }
    const uint32_t loopStart = static_cast<uint32_t>(data[1]) |
                               (static_cast<uint32_t>(data[2]) << 8);
    if (loopStart < kLoopHeader || loopStart >= data.size() - 1) {
        char buffer[112];
        std::snprintf(buffer, sizeof(buffer), "%s: loop_start_rel 0x%04X outside [4, %zu)",
                      theme.c_str(), static_cast<unsigned>(loopStart), data.size() - 1);
        return buffer;
    }
    if ((data.size() - 1) - loopStart > 0xFFFF) {
        return theme + ": loop region exceeds the 16-bit refill bound";
    }

    size_t pos = kLoopHeader;
    bool loopBoundary = false;
    bool loopGap = false;
    while (pos < data.size()) {
        const uint8_t reclen = data[pos];
        if (reclen == 0) {
            if (pos + 1 != data.size()) {
                return theme + ": END at offset " + std::to_string(pos) + " is not the final byte";
            }
            if (!loopBoundary) {
                return theme + ": loop_start_rel is not a record boundary";
            }
            if (!loopGap) {
                return theme + ": loop region has no nonzero gap (time does not advance)";
            }
            return std::string();
        }
        if (pos == loopStart) loopBoundary = true;
        if (reclen < 2 || reclen > kRing) {
            return theme + ": record length " + std::to_string(reclen) +
                   " outside 2..64 at offset " + std::to_string(pos);
        }
        if ((reclen & 1) != 0) {
            return theme + ": record length " + std::to_string(reclen) +
                   " is odd (pairs incomplete) at offset " + std::to_string(pos);
        }
        const size_t end = pos + reclen;
        if (end > data.size()) {
            return theme + ": record at offset " + std::to_string(pos) + " runs past the stream end";
        }
        const uint8_t gap = data[pos + 1];
        if (gap >= 0x80) {
            char buffer[128];
            std::snprintf(buffer, sizeof(buffer),
                          "%s: record at offset %zu uses unsupported gap 0x%02X",
                          theme.c_str(), pos, gap);
            return buffer;
        }
        if (pos >= loopStart && gap != 0) loopGap = true;

        size_t p = pos + 2;
        int first14 = -1, first15 = -1, count14 = 0, count15 = 0;
        while (p < end) {
            const size_t pairPos = p;
            const uint8_t offset = data[p++];
            const uint8_t value = data[p++];
            if (offset == 0xFF) {
                if (value < 8) {
                    char buffer[128];
                    std::snprintf(buffer, sizeof(buffer),
                                  "%s: tempo pair value %u at offset %zu is below the supported rate 8",
                                  theme.c_str(), value, pairPos);
                    return buffer;
                }
            } else if (offset < 16) {
                if ((offset & 3u) == 1u && value > 127) {
                    char buffer[128];
                    std::snprintf(buffer, sizeof(buffer),
                                  "%s: volume register %u value %u at offset %zu exceeds 127",
                                  theme.c_str(), offset, value, pairPos);
                    return buffer;
                }
                if (offset == 14) {
                    ++count14;
                    if (first14 < 0) first14 = static_cast<int>(p);
                }
                if (offset == 15) {
                    ++count15;
                    if (first15 < 0) first15 = static_cast<int>(p);
                }
            } else {
                char buffer[128];
                std::snprintf(buffer, sizeof(buffer),
                              "%s: register pair offset 0x%02X at %zu is outside 0..15/0xFF",
                              theme.c_str(), offset, pairPos);
                return buffer;
            }
        }
        if (p != end) {
            return theme + ": record at offset " + std::to_string(pos) + " has trailing bytes";
        }
        if (count14 != 0 || count15 != 0) {
            if (count14 != 1 || count15 != 1) {
                return theme + ": noise phase reset at offset " + std::to_string(pos) +
                       " must emit both offsets 15 and 14 exactly once";
            }
            if (first14 != first15 + 2) {
                return theme + ": noise phase reset at offset " + std::to_string(pos) +
                       " must write adjacent offsets 15 then 14";
            }
        }
        pos = end;
    }
    return theme + ": stream has no END record";
}

// Model the foreground producer refill/consumer record framing across loop
// wraps under the playback service cadence. Returns an empty string if the
// stream sustains at least three loop wraps without underrun or bad bounds.
std::string checkRefillDemand(const std::string &theme, const std::vector<uint8_t> &data) {
    const uint16_t end = static_cast<uint16_t>(data.size() - 1);
    const uint16_t loop = static_cast<uint16_t>(data[1] | (static_cast<uint16_t>(data[2]) << 8));
    uint8_t ring[kRing] = {0};
    uint8_t head = 0, tail = 0, gap = 0;
    uint16_t next = 4;
    unsigned wraps = 0, ticks = 0, records = 0;
    unsigned tempo = 25;

    auto fill = [&]() {
        for (;;) {
            const uint8_t used = static_cast<uint8_t>(tail - head);
            const uint8_t space = static_cast<uint8_t>(kRing - used);
            if (space == 0) break;
            if (next == end) {
                next = loop;
                ++wraps;
                if (wraps > 1000000u) break;
            }
            const uint8_t off = static_cast<uint8_t>(tail & (kRing - 1));
            uint8_t n = static_cast<uint8_t>(kRing - off);
            if (n > space) n = space;
            if (n > kChunk) n = kChunk;
            const uint16_t rem = static_cast<uint16_t>(end - next);
            if (rem < n) n = static_cast<uint8_t>(rem);
            for (uint8_t i = 0; i < n; ++i) ring[(off + i) & (kRing - 1)] = data[next + i];
            tail = static_cast<uint8_t>(tail + n);
            next = static_cast<uint16_t>(next + n);
        }
    };
    auto readByte = [&](uint8_t off) -> uint8_t {
        return ring[static_cast<uint8_t>(head + off) & (kRing - 1)];
    };

    fill();
    while (wraps < 3 && ticks < 200000) {
        ++ticks;
        if (gap != 0) {
            --gap;
        } else {
            for (;;) {
                const uint8_t avail = static_cast<uint8_t>(tail - head);
                const uint8_t recLen = readByte(0);
                if (!avail || avail < recLen) {
                    return theme + ": refill underrun at tick " + std::to_string(ticks) +
                           " after " + std::to_string(wraps) + " wraps";
                }
                if (recLen < 2 || (recLen & 1) || recLen > kRing) {
                    return theme + ": refill consumed bad record length " + std::to_string(recLen);
                }
                for (uint8_t p = 2; p < recLen; p = static_cast<uint8_t>(p + 2)) {
                    const uint8_t offset = readByte(p);
                    const uint8_t value = readByte(static_cast<uint8_t>(p + 1));
                    if (offset == 0xFF) tempo = value;
                }
                const uint8_t nextGap = readByte(1);
                head = static_cast<uint8_t>(head + recLen);
                ++records;
                if (nextGap != 0) {
                    gap = static_cast<uint8_t>(nextGap - 1);
                    break;
                }
            }
        }
        if (tempo <= 52 || (ticks & 1u)) fill();
    }
    if (wraps < 3) return theme + ": refill simulation did not exercise loop wraps";
    (void)records;
    return std::string();
}

} // namespace

int main(int argc, char **argv) {
    const std::string root = argc > 1 ? argv[1] : ".";
    Report report;

    std::string catalogText;
    const bool catalogRead = readText(join(root, "data/music/catalog.tsv"), catalogText);
    report.check(catalogRead, "catalog.tsv readable", "data/music/catalog.tsv could not be read");

    std::vector<Row> rows;
    std::string catalogError;
    if (catalogRead) {
        const bool parsed = parseCatalog(catalogText, rows, catalogError);
        report.check(parsed, "catalog.tsv parsed", catalogError);
    }
    report.check(!rows.empty(), "catalog.tsv has rows", "no catalogued music streams found");

    std::string headerText;
    const bool headerRead = readText(join(root, "src/fxdata.h"), headerText);
    report.check(headerRead, "fxdata.h readable", "src/fxdata.h could not be read");

    std::string catalogHeaderText;
    const bool catalogHeaderRead = readText(join(root, "src/audio/MusicCatalog.hpp"), catalogHeaderText);
    report.check(catalogHeaderRead, "MusicCatalog.hpp readable",
                 "src/audio/MusicCatalog.hpp could not be read");

    std::vector<TrackEntry> tracks;
    std::string tableError;
    const bool tableParsed = catalogHeaderRead && parseDeviceTable(catalogHeaderText, tracks, tableError);
    if (catalogHeaderRead) {
        report.check(tableParsed, "device table parsed", tableError);
    }
    report.check(tableParsed && tracks.size() == rows.size(), "device table row count",
                 "catalog has " + std::to_string(rows.size()) + " rows, device table has " +
                     std::to_string(tracks.size()));

    uint32_t previousAddress = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        const Row &row = rows[i];
        const std::string prefix = row.theme;

        std::vector<uint8_t> data;
        const bool read = readBytes(join(root, row.file), data);
        report.check(read, prefix + ": stream readable", row.file + " could not be read");
        const size_t actualSize = read ? data.size() : 0;
        if (read) {
            report.check(actualSize == row.bytes, prefix + ": stream size",
                         "catalog says " + std::to_string(row.bytes) + ", file has " +
                             std::to_string(actualSize));
            report.check(row.bytes <= kMaxStreamBytes, prefix + ": catalog length representable",
                         "catalog length exceeds 16-bit end-position bound");
            const std::string defect = validateStream(row.theme, data);
            report.check(defect.empty(), prefix + ": stream structure", defect);
            if (defect.empty()) {
                const std::string refill = checkRefillDemand(row.theme, data);
                report.check(refill.empty(), prefix + ": refill demand across loop wraps", refill);
            }
        }

        if (i < tracks.size()) {
            report.check(tracks[i].symbol == row.symbol, prefix + ": device table symbol order",
                         "expected " + row.symbol + ", found " + tracks[i].symbol);
            report.check(tracks[i].bytes == row.bytes &&
                             (!read || tracks[i].bytes == actualSize),
                         prefix + ": device table length",
                         "device table says " + std::to_string(tracks[i].bytes) +
                             ", catalog says " + std::to_string(row.bytes) +
                             ", file has " + std::to_string(actualSize));
        }

        const std::regex symbolPattern("constexpr\\s+uint24_t\\s+" + row.symbol +
                                       "\\s*=\\s*0x([0-9A-Fa-f]+)\\s*;");
        std::smatch match;
        const bool published = headerRead && std::regex_search(headerText, match, symbolPattern);
        report.check(published, prefix + ": symbol published", row.symbol + " missing from src/fxdata.h");
        if (published) {
            const uint32_t address = static_cast<uint32_t>(std::stoul(match[1].str(), nullptr, 16));
            report.check(address >= previousAddress, prefix + ": append-only address order",
                         row.symbol + " overlaps or precedes the previous theme");
            previousAddress = address + row.bytes;
        }
    }

    return report.finish();
}
