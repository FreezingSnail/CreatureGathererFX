#define ENCOUNTER_PROFILE_TEST
#include "../check-encounter-profile.cpp"

#include <cstdlib>
#include <iostream>

namespace {
// Fixed legacy first-area fixture geometry (8 zone slots including sentinels,
// 5 tables). The validator itself accepts variable source arrays; these
// constants only size the legacy golden fixtures below.
constexpr uint8_t kLegacyZoneSlots = 8;
constexpr uint8_t kLegacyTables = 5;
void require(bool condition, const char *message) {
    if (!condition) {
        std::cerr << "encounter-profile-test: " << message << '\n';
        std::exit(1);
    }
}

void setZone(std::vector<uint8_t> &zones, uint8_t index, uint16_t chunk,
             uint8_t tableBase = 0, uint8_t tableCount = 1,
             int8_t levelOffset = 0) {
    const std::size_t base = static_cast<std::size_t>(index) * Encounter::ZONE_BYTES;
    zones[base] = static_cast<uint8_t>(chunk);
    zones[base + 1] = static_cast<uint8_t>(chunk >> 8);
    if (chunk == 0xFFFF) return;
    zones[base + 2] = tableBase;
    zones[base + 3] = tableCount;
    zones[base + 4] = 1;
    // Canonical lure-type mapping: nibble 1..4 selects tables 1..4 of the span.
    for (uint8_t lure = 0; lure < Encounter::NIBBLE_COUNT; ++lure) {
        zones[base + 5 + lure] = static_cast<uint8_t>(lure + 1);
    }
    zones[base + 9] = static_cast<uint8_t>(levelOffset);
}

void expectRejected(std::vector<uint8_t> zones, std::vector<uint8_t> tables,
                    const char *diagnostic) {
    std::string error;
    if (validateEncounterData(zones, tables, error)) {
        std::cerr << "encounter-profile-test: accepted fixture expected to fail "
                  << "with diagnostic " << diagnostic << '\n';
        std::exit(1);
    }
    require(error.find(diagnostic) != std::string::npos,
            "invalid fixture has unexpected diagnostic");
}

std::vector<uint8_t> validZones() {
    std::vector<uint8_t> zones(kLegacyZoneSlots * Encounter::ZONE_BYTES, 0);
    for (uint8_t zone = 0; zone < kLegacyZoneSlots; ++zone) {
        setZone(zones, zone, 0xFFFF);
    }
    // The authored pocket floor carries the lure-zone table on both sides of
    // the chunk 1 / chunk 33 boundary.
    setZone(zones, 0, 0, 0, kLegacyTables);
    setZone(zones, 1, 1, 0, kLegacyTables);
    setZone(zones, 2, 33, 0, kLegacyTables);
    return zones;
}

std::vector<uint8_t> validTables() {
    std::vector<uint8_t> tables(kLegacyTables * Encounter::TABLE_BYTES, 0);
    for (uint8_t table = 0; table < kLegacyTables; ++table) {
        const std::size_t base = static_cast<std::size_t>(table) * Encounter::TABLE_BYTES;
        for (uint8_t slot = 0; slot < Encounter::SLOT_COUNT; ++slot) {
            tables[base + slot] = static_cast<uint8_t>((table + slot) % Creature::SPECIES_COUNT);
        }
        tables[base + Encounter::SLOT_COUNT] = 1;
        tables[base + Encounter::SLOT_COUNT + 1] = LEVEL_MAX;
    }
    return tables;
}

struct Selected {
    bool valid;
    uint8_t creatureId;
    uint8_t level;
};

// The retired runtime lookup: scan the authored zone array in order, validate
// the span and table, then clamp the occupied-party average plus the zone
// offset. Selection refuses an empty party before any slot roll.
Selected referenceSelect(const std::vector<uint8_t> &zones,
                         const std::vector<uint8_t> &tables, uint16_t chunk,
                         uint8_t partyAverage, uint8_t slot) {
    if (partyAverage == 0) return {false, 0, 0};
    const std::size_t zoneSlots = zones.size() / Encounter::ZONE_BYTES;
    const std::size_t tableCount = tables.size() / Encounter::TABLE_BYTES;
    for (std::size_t zone = 0; zone < zoneSlots; ++zone) {
        const std::size_t base = zone * Encounter::ZONE_BYTES;
        const uint16_t authored = static_cast<uint16_t>(zones[base]) |
            (static_cast<uint16_t>(zones[base + 1]) << 8);
        if (authored != chunk) continue;
        const uint8_t tableBase = zones[base + 2];
        const uint8_t count = zones[base + 3];
        if (count == 0 || tableBase >= tableCount ||
            static_cast<uint16_t>(tableBase) + count > tableCount) {
            return {false, 0, 0};
        }
        const std::size_t table =
            static_cast<std::size_t>(tableBase) * Encounter::TABLE_BYTES;
        if (tables[table + Encounter::SLOT_COUNT] == 0 ||
            tables[table + Encounter::SLOT_COUNT] >
                tables[table + Encounter::SLOT_COUNT + 1]) {
            return {false, 0, 0};
        }
        for (uint8_t index = 0; index < Encounter::SLOT_COUNT; ++index) {
            if (tables[table + index] >= Creature::SPECIES_COUNT) return {false, 0, 0};
        }
        if (slot >= Encounter::SLOT_COUNT ||
            tables[table + slot] >= Creature::SPECIES_COUNT) return {false, 0, 0};
        int16_t level = static_cast<int16_t>(partyAverage) +
            static_cast<int8_t>(zones[base + 9]);
        const int16_t floor = tables[table + Encounter::SLOT_COUNT];
        const int16_t ceil = tables[table + Encounter::SLOT_COUNT + 1];
        if (level < floor) level = floor;
        if (level > ceil) level = ceil;
        if (level <= 0 || level > 255) return {false, 0, 0};
        return {true, tables[table + slot], static_cast<uint8_t>(level)};
    }
    return {false, 0, 0};
}

// The replacement lookup: one presence-guarded row per chunk; the row owns
// the species, bounds and offset, so no authored scan or validity scan runs.
Selected rowSelect(const std::vector<uint8_t> &rows, uint16_t chunk,
                   uint8_t partyAverage, uint8_t slot) {
    if (partyAverage == 0) return {false, 0, 0};
    const std::size_t row = static_cast<std::size_t>(chunk) * kRowBytes;
    if (rows[row + kRowPresentOffset] != 1) return {false, 0, 0};
    if (slot >= Encounter::SLOT_COUNT) return {false, 0, 0};
    int16_t level = static_cast<int16_t>(partyAverage) +
        static_cast<int8_t>(rows[row + kRowLevelOffset]);
    if (level < rows[row + kRowMinOffset]) level = rows[row + kRowMinOffset];
    if (level > rows[row + kRowMaxOffset]) level = rows[row + kRowMaxOffset];
    if (level <= 0 || level > 255) return {false, 0, 0};
    return {true, rows[row + slot], static_cast<uint8_t>(level)};
}
} // namespace

int main() {
    std::vector<uint8_t> zones = validZones();
    std::vector<uint8_t> tables = validTables();
    std::string error;
    require(validateEncounterData(zones, tables, error),
            "valid current zone and table set rejected");
    tables[0] = 0; // Species zero is a valid authored encounter.
    require(validateEncounterData(zones, tables, error), "species zero rejected");

    std::vector<uint8_t> noZones(kLegacyZoneSlots * Encounter::ZONE_BYTES, 0);
    for (uint8_t zone = 0; zone < kLegacyZoneSlots; ++zone) {
        setZone(noZones, zone, 0xFFFF);
    }
    require(validateEncounterData(noZones, validTables(), error),
            "all-sentinel no-zone source rejected");

    expectRejected(std::vector<uint8_t>(zones.size() - 1, 0), tables,
                   "zone slots");
    expectRejected(zones, {}, "whole nonempty");
    expectRejected(zones, std::vector<uint8_t>(Encounter::TABLE_BYTES - 1, 0),
                   "whole nonempty");
    // Two sets of five tables are legal now that table count is variable.
    std::vector<uint8_t> extraTable = validTables();
    const std::vector<uint8_t> secondTable = validTables();
    extraTable.insert(extraTable.end(), secondTable.begin(), secondTable.end());
    require(validateEncounterData(zones, extraTable, error),
            "two sets of five tables rejected");
    // Overflow past the byte table-base index capacity is rejected.
    std::vector<uint8_t> overflowTables;
    for (std::size_t table = 0; table < 257; ++table) {
        std::vector<uint8_t> one = validTables();
        overflowTables.insert(overflowTables.end(), one.begin(),
                              one.begin() + Encounter::TABLE_BYTES);
    }
    expectRejected(zones, overflowTables, "byte-base");
    // Variable zone slots: 15 active chunks plus sentinel tail is legal; a
    // non-whole array and overflow past chunk capacity are rejected.
    std::vector<uint8_t> manyZones(17 * Encounter::ZONE_BYTES, 0);
    for (uint8_t zone = 0; zone < 17; ++zone) {
        setZone(manyZones, zone, 0xFFFF);
    }
    for (uint8_t chunk = 0; chunk < 15; ++chunk) {
        setZone(manyZones, chunk, static_cast<uint16_t>(67 + chunk), 0,
                kLegacyTables);
    }
    require(validateEncounterData(manyZones, extraTable, error),
            "expanded multi-area source rejected");
    std::vector<uint8_t> overflowZones(
        (Chunk::CHUNK_COUNT + 1) * Encounter::ZONE_BYTES, 0);
    for (std::size_t zone = 0; zone <= Chunk::CHUNK_COUNT; ++zone) {
        overflowZones[zone * Encounter::ZONE_BYTES] = 0xFF;
        overflowZones[zone * Encounter::ZONE_BYTES + 1] = 0xFF;
    }
    expectRejected(overflowZones, validTables(), "capacity");

    std::vector<uint8_t> invalidZones = validZones();
    invalidZones[3] = 0;
    expectRejected(invalidZones, validTables(), "table span");
    invalidZones = validZones();
    invalidZones[2] = 1;
    expectRejected(invalidZones, validTables(), "table span");
    invalidZones = validZones();
    invalidZones[2] = 5;
    expectRejected(invalidZones, validTables(), "table span");
    invalidZones = validZones();
    setZone(invalidZones, 4, 7, 0, kLegacyTables);
    expectRejected(invalidZones, validTables(), "sentinel tail");
    invalidZones = validZones();
    setZone(invalidZones, 1, 0);
    expectRejected(invalidZones, validTables(), "unique");
    invalidZones = validZones();
    invalidZones[3 * Encounter::ZONE_BYTES + 2] = 1;
    expectRejected(invalidZones, validTables(), "sentinel zone fields");
    invalidZones = validZones();
    setZone(invalidZones, 0, 2048);
    expectRejected(invalidZones, validTables(), "chunk ID");

    // Lure mapping and mask: every nibble must fall inside the zone's span and
    // the mask may only name the four supported lure types.
    invalidZones = validZones();
    invalidZones[5] = kLegacyTables;
    expectRejected(invalidZones, validTables(), "lure nibble");
    invalidZones = validZones();
    invalidZones[3] = 1;
    invalidZones[5] = 1;
    expectRejected(invalidZones, validTables(), "lure nibble");
    invalidZones = validZones();
    invalidZones[4] = 0x10;
    expectRejected(invalidZones, validTables(), "lure mask");
    invalidZones = validZones();
    for (uint8_t lure = 0; lure < Encounter::NIBBLE_COUNT; ++lure) {
        invalidZones[5 + lure] = 0; // Nibble zero keeps the base table.
    }
    require(validateEncounterData(invalidZones, validTables(), error),
            "base-table nibble mapping rejected");

    std::vector<uint8_t> invalidTables = validTables();
    invalidTables[0] = 64;
    invalidTables[1] = 127;
    require(validateEncounterData(validZones(), invalidTables, error), "expansion species rejected");
    invalidTables[0] = 128;
    expectRejected(validZones(), invalidTables, "species ID");
    invalidTables = validTables();
    invalidTables[Encounter::SLOT_COUNT] = 0;
    expectRejected(validZones(), invalidTables, "level bounds");
    invalidTables = validTables();
    invalidTables[Encounter::SLOT_COUNT] = 24;
    invalidTables[Encounter::SLOT_COUNT + 1] = 23;
    expectRejected(validZones(), invalidTables, "level bounds");
    invalidTables = validTables();
    const std::size_t lureBase =
        static_cast<std::size_t>(kLegacyTables - 1) * Encounter::TABLE_BYTES;
    invalidTables[lureBase + Encounter::SLOT_COUNT + 1] = LEVEL_MAX;
    require(validateEncounterData(validZones(), invalidTables, error),
            "maximum level rejected");
    invalidTables[lureBase + Encounter::SLOT_COUNT + 1] = LEVEL_MAX + 1;
    expectRejected(validZones(), invalidTables, "level bounds");

    const auto arraySource = [](const char *name, const std::vector<uint8_t> &values) {
        std::string source = std::string("uint8_t ") + name + "[] = {";
        for (uint8_t value : values) {
            source += " " + std::to_string(value) + ",";
        }
        source += " };\n";
        return source;
    };
    const std::string source = "namespace EncounterFXData {\n" +
        arraySource("zoneDefs", validZones()) +
        arraySource("tables", validTables()) + "}\n";
    require(validateEncounterSource(source, error), "valid source arrays rejected");
    require(!validateEncounterSource("namespace EncounterFXData {}", error),
            "missing source arrays accepted");

    const std::vector<uint8_t> packedZones = validZones();
    const std::vector<uint8_t> packedTables = validTables();
    const std::vector<uint8_t> packedRows = buildEncounterRows(packedZones, packedTables);
    const std::size_t rowOffset =
        packedZones.size() + packedTables.size();
    std::vector<uint8_t> packed(rowOffset + packedRows.size(), 0xA5);
    std::copy(packedZones.begin(), packedZones.end(), packed.begin());
    std::copy(packedTables.begin(), packedTables.end(),
              packed.begin() + packedZones.size());
    std::copy(packedRows.begin(), packedRows.end(), packed.begin() + rowOffset);
    const std::string header =
        "namespace EncounterFXData {\n"
        "constexpr uint24_t zoneDefs = 0x000000;\n"
        "constexpr uint24_t tables = 0x000050;\n"
        "constexpr uint24_t encounter_rows = 0x00008C;\n}\n";
    require(validatePackedEncounterData(packedZones, packedTables, header,
                                        packed, error),
            "matching packed image rejected");
    packed[packedZones.size()] ^= 1;
    require(!validatePackedEncounterData(packedZones, packedTables, header,
                                         packed, error),
            "stale packed table byte accepted");
    packed[packedZones.size()] ^= 1;
    packed[rowOffset + kRowLevelOffset] ^= 1;
    require(!validatePackedEncounterData(packedZones, packedTables, header,
                                         packed, error),
            "stale derived encounter row accepted");
    packed[rowOffset + kRowLevelOffset] ^= 1;
    const std::string badHeader =
        "namespace EncounterFXData {\n"
        "constexpr uint24_t zoneDefs = 0x000000;\n"
        "constexpr uint24_t tables = 0x000051;\n}\n";
    require(!validatePackedEncounterData(packedZones, packedTables, badHeader,
                                         packed, error),
            "incorrect published offset accepted");

    // Scan replacement equivalence: the replacement row lookup must select the
    // same table, species and clamped level as the retired zone scan for every
    // map chunk, every valid slot roll and every occupied-party average. The
    // fixture exercises an absent chunk, the first and last chunks, and signed
    // offsets at both ends of the byte range.
    std::vector<uint8_t> eqZones(kLegacyZoneSlots * Encounter::ZONE_BYTES, 0);
    for (uint8_t zone = 0; zone < kLegacyZoneSlots; ++zone) {
        setZone(eqZones, zone, 0xFFFF);
    }
    setZone(eqZones, 0, 0, 0, kLegacyTables, 0);
    setZone(eqZones, 1, 1, 0, kLegacyTables, 0);
    setZone(eqZones, 2, 33, 2, 3, -128);
    setZone(eqZones, 3, 2047, 0, kLegacyTables, 127);
    const std::vector<uint8_t> eqTables = validTables();
    const std::vector<uint8_t> eqRows = buildEncounterRows(eqZones, eqTables);
    require(eqRows.size() == static_cast<std::size_t>(Chunk::CHUNK_COUNT) * kRowBytes,
            "derived rows do not cover every map chunk");
    require(validateDerivedEncounterRows(eqZones, eqTables, error),
            "valid derived encounter rows rejected");
    for (uint16_t chunk : {static_cast<uint16_t>(2), static_cast<uint16_t>(2046)}) {
        const std::size_t row = static_cast<std::size_t>(chunk) * kRowBytes;
        require(eqRows[row + kRowPresentOffset] == 0,
                "unauthored chunk gained a present row");
    }
    for (uint16_t chunk : {static_cast<uint16_t>(0), static_cast<uint16_t>(1),
                           static_cast<uint16_t>(33), static_cast<uint16_t>(2047)}) {
        const std::size_t row = static_cast<std::size_t>(chunk) * kRowBytes;
        require(eqRows[row + kRowPresentOffset] == 1,
                "authored chunk lost its present row");
    }
    // Row 33 uses table base 2, proving the widened base is not table zero.
    require(eqRows[33 * kRowBytes] == eqTables[2 * Encounter::TABLE_BYTES],
            "derived row ignored the authored table base");

    for (uint16_t chunk = 0; chunk < Chunk::CHUNK_COUNT; ++chunk) {
        for (uint8_t slot = 0; slot < Encounter::SLOT_COUNT; ++slot) {
            for (int average = 0; average <= 255; ++average) {
                const Selected reference = referenceSelect(
                    eqZones, eqTables, chunk, static_cast<uint8_t>(average), slot);
                const Selected replacement = rowSelect(
                    eqRows, chunk, static_cast<uint8_t>(average), slot);
                if (reference.valid != replacement.valid ||
                    reference.creatureId != replacement.creatureId ||
                    reference.level != replacement.level) {
                    std::cerr << "encounter-profile-test: row lookup changed chunk "
                              << chunk << " slot " << static_cast<unsigned>(slot)
                              << " average " << average << '\n';
                    std::exit(1);
                }
            }
        }
    }

    std::cout << "encounter-profile-test: authoring tables, bounds, lures and sentinels passed\n";
}
