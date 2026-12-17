// Permanent host test for the Creature Gatherer FX music streams.
//
// Contract under test: every row of data/music/catalog.tsv names a packaged
// stream whose file has the exact catalogued size and is a structurally valid
// 0xC1 streaming-loop compact stream, and whose music_* symbol is published by
// the generated src/fxdata.h. The append-only layout means the addresses must
// also be monotonic and non-overlapping in catalog order.
//
// Stream framing (tools/fx_pack/README.md in the ATMlib2FX repo):
//   byte 0        0xC1
//   u24 LE        loop_start_rel (record boundary; upper byte 0)
//   records       <len> <single-byte gap> <bitmap> (per set channel <glen> <cmds>)*
//   0x00          END, the loop boundary, at the final stream byte
//
// The validator also enforces the specialized local player's restrictions:
// single-byte gap < 0x80, records 3..64 bytes, no effect-only (bitmap 0)
// records, commands limited to notes 0..63 / STOP 0x61 / SET_TEMPO 0x72 /
// SET_VOLUME 0x74 / SET_MOD 0x76 with in-bounds operands (tempo >= 8, volume
// <= 127), loop_start_rel fitting the 16-bit reader, stream refill remainder
// within 16 bits, and a non-zero gap inside the loop region. Negative tests
// below prove each rejection so an incompatible future score fails the build.
//
// Usage: music_catalog_test [repo-root]

#include <algorithm>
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

constexpr uint8_t kStreamMagicLoop = 0xC1;
constexpr size_t kLoopHeader = 4;
constexpr uint8_t kRing = 64;

struct Expected {
    const char *theme;
    const char *symbol;
    unsigned bytes;
};

constexpr Expected kExpected[] = {
    {"overworld", "music_overworld", 6328},
    {"combat", "music_combat", 5772},
    {"victory", "music_victory", 1338},
    {"defeat", "music_defeat", 674},
    {"opening", "music_opening", 7208},
    {"village", "music_village", 1660},
    {"forest", "music_forest", 6204},
    {"coast", "music_coast", 2964},
    {"marsh", "music_marsh", 1452},
    {"ruins", "music_ruins", 7056},
    {"exploration", "music_exploration", 1928},
};

struct Row {
    std::string theme;
    std::string symbol;
    unsigned bytes = 0;
    std::string file;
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

constexpr size_t kMaxStreamBytes = 0xFFFF + 5; // 16-bit refill remainder + header/END

// Validates the specialized player's stream contract. Returns an empty string
// on success, otherwise a diagnostic naming the first defect.
std::string validateStream(const std::string &theme, const std::vector<uint8_t> &data) {
    if (data.size() < kLoopHeader + 1) {
        return theme + ": stream is " + std::to_string(data.size()) + " bytes, shorter than the header";
    }
    if (data.size() > kMaxStreamBytes) {
        return theme + ": stream length " + std::to_string(data.size()) +
               " exceeds the 16-bit refill bound " + std::to_string(kMaxStreamBytes);
    }
    if (data[0] != kStreamMagicLoop) {
        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "%s: magic 0x%02X, expected 0xC1", theme.c_str(), data[0]);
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
    if (loopStart < kLoopHeader || loopStart >= data.size()) {
        char buffer[96];
        std::snprintf(buffer, sizeof(buffer), "%s: loop_start_rel 0x%04X outside [4, %zu)",
                      theme.c_str(), static_cast<unsigned>(loopStart), data.size());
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
                return theme + ": loop region has no non-zero gap";
            }
            return std::string();
        }
        if (pos == loopStart) loopBoundary = true;
        if (reclen < 3) {
            return theme + ": record length " + std::to_string(reclen) + " < 3 at offset " + std::to_string(pos);
        }
        if (reclen > kRing) {
            return theme + ": record length " + std::to_string(reclen) + " > ring " + std::to_string(kRing) +
                   " at offset " + std::to_string(pos);
        }
        const size_t end = pos + reclen;
        if (end > data.size()) {
            return theme + ": record at offset " + std::to_string(pos) + " runs past the stream end";
        }
        const uint8_t gap = data[pos + 1];
        if (gap >= 0x80) {
            char buffer[128];
            std::snprintf(buffer, sizeof(buffer),
                          "%s: record at offset %zu uses unsupported multi-byte gap 0x%02X",
                          theme.c_str(), pos, gap);
            return buffer;
        }
        const uint8_t bitmap = data[pos + 2];
        if ((bitmap & 0x0F) == 0) {
            return theme + ": record at offset " + std::to_string(pos) + " has no channel group";
        }
        if (pos >= loopStart && gap != 0) loopGap = true;

        size_t p = pos + 3;
        for (uint8_t channel = 0; channel < 4; ++channel) {
            if (!(bitmap & (1u << channel))) continue;
            if (p >= end) {
                return theme + ": record at offset " + std::to_string(pos) + " missing group length";
            }
            const uint8_t glen = data[p++];
            if (glen == 0) {
                return theme + ": record at offset " + std::to_string(pos) + " has glen 0";
            }
            if (glen > end - p) {
                return theme + ": group length overflows record at offset " + std::to_string(pos);
            }
            const size_t gend = p + glen;
            while (p < gend) {
                const size_t cpos = p;
                const uint8_t id = data[p++];
                if (id < 64) {
                    continue; // note / note-off
                }
                if (id == 0x61) {
                    continue; // STOP
                }
                if (id == 0x72 || id == 0x74 || id == 0x76) {
                    if (p >= gend) {
                        char buffer[128];
                        std::snprintf(buffer, sizeof(buffer),
                                      "%s: command 0x%02X at offset %zu is missing its operand",
                                      theme.c_str(), id, cpos);
                        return buffer;
                    }
                    const uint8_t operand = data[p++];
                    if (id == 0x72 && operand < 8) {
                        return theme + ": SET_TEMPO operand " + std::to_string(operand) +
                               " at offset " + std::to_string(cpos) + " is below the supported rate 8";
                    }
                    if (id == 0x74 && operand > 127) {
                        return theme + ": SET_VOLUME operand " + std::to_string(operand) +
                               " at offset " + std::to_string(cpos) + " exceeds 127";
                    }
                    continue;
                }
                char buffer[128];
                std::snprintf(buffer, sizeof(buffer),
                              "%s: unsupported compact command 0x%02X at offset %zu",
                              theme.c_str(), id, cpos);
                return buffer;
            }
        }
        if (p != end) {
            return theme + ": record at offset " + std::to_string(pos) + " has " +
                   std::to_string(end - p) + " trailing bytes";
        }
        pos = end;
    }
    return theme + ": stream has no END record";
}

std::vector<uint8_t> validSyntheticStream() {
    // loop_start_rel=4; one channel-0 record carrying note, volume, tempo, mod
    // and stop; gap 4; final END.
    return {
        kStreamMagicLoop, 4, 0, 0,
        12, 4, 0x01, 8,
        0x0C, 0x74, 0x50, 0x72, 0x32, 0x76, 0x7F, 0x61,
        0x00,
    };
}

void expectReject(Report &report, const std::string &label, const std::vector<uint8_t> &bad) {
    const std::string defect = validateStream("negative", bad);
    report.check(!defect.empty(), "negative: " + label,
                 "stream was accepted but should be rejected");
}

void runNegativeTests(Report &report) {
    const std::vector<uint8_t> valid = validSyntheticStream();
    report.check(validateStream("synthetic", valid).empty(), "synthetic valid stream accepted",
                 validateStream("synthetic", valid));

    // Same-tick chaining (gap 0) plus a non-zero gap in the loop region is valid.
    const std::vector<uint8_t> chained = {
        kStreamMagicLoop, 4, 0, 0,
        5, 0, 0x01, 1, 0x0C,
        5, 2, 0x01, 1, 0x0D,
        0x00,
    };
    report.check(validateStream("chained", chained).empty(), "gap-0 chained stream accepted",
                 validateStream("chained", chained));

    auto mutate = [&](const std::string &label, auto fn) {
        std::vector<uint8_t> bad = valid;
        fn(bad);
        expectReject(report, label, bad);
    };

    mutate("bad magic", [](std::vector<uint8_t> &b) { b[0] = 0xC0; });
    expectReject(report, "short stream", {0xC1, 4, 0, 0});
    mutate("loop_start below header", [](std::vector<uint8_t> &b) { b[1] = 3; });
    mutate("loop_start upper byte set", [](std::vector<uint8_t> &b) { b[3] = 0x01; });
    mutate("loop_start inside record", [](std::vector<uint8_t> &b) { b[1] = 5; });
    mutate("loop_start at END", [](std::vector<uint8_t> &b) { b[1] = 16; });
    mutate("END not final", [](std::vector<uint8_t> &b) { b.push_back(0); });
    mutate("missing END", [](std::vector<uint8_t> &b) { b.pop_back(); });
    mutate("record length < 3", [](std::vector<uint8_t> &b) { b[4] = 2; });
    mutate("record length > ring", [](std::vector<uint8_t> &b) { b[4] = 65; });
    mutate("record past stream end", [](std::vector<uint8_t> &b) { b[4] = 30; });
    mutate("two-byte gap form", [](std::vector<uint8_t> &b) { b[5] = 0x80; });
    mutate("three-byte gap form", [](std::vector<uint8_t> &b) { b[5] = 0xFF; });
    mutate("loop region has no non-zero gap", [](std::vector<uint8_t> &b) { b[5] = 0; });
    mutate("effect-only record (bitmap 0)", [](std::vector<uint8_t> &b) { b[6] = 0; });
    mutate("group length zero", [](std::vector<uint8_t> &b) { b[7] = 0; });
    mutate("group length overflows record", [](std::vector<uint8_t> &b) { b[7] = 9; });
    mutate("trailing record byte", [](std::vector<uint8_t> &b) { b[7] = 7; });
    mutate("truncated operand", [](std::vector<uint8_t> &b) { b[7] = 1; b[8] = 0x74; });
    mutate("unsupported delay command", [](std::vector<uint8_t> &b) { b[8] = 0x40; });
    mutate("unsupported immediate command", [](std::vector<uint8_t> &b) { b[8] = 0x62; });
    mutate("unsupported transposition command", [](std::vector<uint8_t> &b) { b[8] = 0x70; b[9] = 0; });
    mutate("unsupported cue command", [](std::vector<uint8_t> &b) { b[8] = 0x77; });
    mutate("unsupported n-parameter command", [](std::vector<uint8_t> &b) { b[8] = 0x80; });
    mutate("tempo operand 0", [](std::vector<uint8_t> &b) { b[12] = 0; });
    mutate("tempo operand below 8", [](std::vector<uint8_t> &b) { b[12] = 7; });
    mutate("volume operand above 127", [](std::vector<uint8_t> &b) { b[10] = 0x80; });
    mutate("missing group length", [](std::vector<uint8_t> &b) { b[4] = 3; });

    std::vector<uint8_t> huge(kMaxStreamBytes + 1, 0);
    huge[0] = kStreamMagicLoop;
    huge[1] = 4;
    expectReject(report, "stream exceeds 16-bit refill bound", huge);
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
    report.check(rows.size() == std::size(kExpected), "catalog row count",
                 "expected " + std::to_string(std::size(kExpected)) + " rows, found " +
                     std::to_string(rows.size()));

    std::string headerText;
    const bool headerRead = readText(join(root, "src/fxdata.h"), headerText);
    report.check(headerRead, "fxdata.h readable", "src/fxdata.h could not be read");

    std::string catalogHeaderText;
    const bool catalogHeaderRead = readText(join(root, "src/audio/MusicCatalog.hpp"), catalogHeaderText);
    report.check(catalogHeaderRead, "MusicCatalog.hpp readable", "src/audio/MusicCatalog.hpp could not be read");

    const size_t count = std::min(rows.size(), std::size(kExpected));
    uint32_t previousAddress = 0;
    for (size_t i = 0; i < count; ++i) {
        const Row &row = rows[i];
        const Expected &expected = kExpected[i];
        const std::string prefix = row.theme;

        report.check(row.theme == expected.theme, prefix + ": theme order",
                     "expected " + std::string(expected.theme) + ", found " + row.theme);
        report.check(row.symbol == expected.symbol, prefix + ": symbol",
                     "expected " + std::string(expected.symbol) + ", found " + row.symbol);
        report.check(row.bytes == expected.bytes, prefix + ": catalog bytes",
                     "expected " + std::to_string(expected.bytes) + ", found " + std::to_string(row.bytes));

        std::vector<uint8_t> data;
        const bool read = readBytes(join(root, row.file), data);
        report.check(read, prefix + ": stream readable", row.file + " could not be read");
        if (!read) continue;

        report.check(data.size() == row.bytes, prefix + ": stream size",
                     "expected " + std::to_string(row.bytes) + ", found " + std::to_string(data.size()));
        const std::string defect = validateStream(row.theme, data);
        report.check(defect.empty(), prefix + ": stream structure", defect);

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

        const std::string tableRow = "{" + row.symbol + ", " + std::to_string(row.bytes) + "}";
        report.check(catalogHeaderRead && catalogHeaderText.find(tableRow) != std::string::npos,
                     prefix + ": MusicCatalog entry",
                     "src/audio/MusicCatalog.hpp is missing " + tableRow);
    }

    runNegativeTests(report);
    return report.finish();
}
