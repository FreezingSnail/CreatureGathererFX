#include "CollectionMenu.hpp"

#include <avr/pgmspace.h>

#include "../../common.hpp"
#include "../../creature/LevelCurve.hpp"
#include "../../lib/Blit.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../lib/ReadData.hpp"
#include "../../lib/Text.hpp"
#include "../../player/Player.hpp"
#include "../../save/Compaction.hpp"
#include "../../save/SaveController.hpp"
#include "../PpGlyph.hpp"
#include "InventoryMenu.hpp"

namespace {
constexpr uint8_t kVisibleRows = 4;
// BAG=0, COLLECTION=1, SAVE=2, COMPENDIUM=3.
constexpr uint8_t kRootItems = 4;
constexpr uint8_t kRootBook = 3;
constexpr uint8_t kRootBag = 0;
constexpr uint8_t kRootCollection = 1;
constexpr uint8_t kNameMaxWidth = 80;
constexpr uint8_t kPartySlots = 3;
// Party page rows sit at y=12/26/40 (14 px pitch, frozen P00 geometry):
// cursor x0, slot digit x8, name cell x16..96, level at x100.
constexpr uint8_t kPartyNameX = 16;
constexpr uint8_t kPartyLevelX = 100;
constexpr uint8_t kPartyFooterY = 54;
constexpr uint8_t kNoSlot = 255;
constexpr uint8_t kFeedbackNone = static_cast<uint8_t>(CollectionFeedback::None);
constexpr uint8_t kFeedbackInParty = static_cast<uint8_t>(CollectionFeedback::InParty);
constexpr uint8_t kFeedbackSaveNeeded =
    static_cast<uint8_t>(CollectionFeedback::SaveNeeded);

const char legend[] PROGMEM = "S SEEN O OWNED C HELD";
const char ownedLabel[] PROGMEM = "OWNED";
const char totalLabel[] PROGMEM = "OF 64";
const char ofLabel[] PROGMEM = "OF";
const char bookLabel[] PROGMEM = "COMPENDIUM";
const char menuLabel[] PROGMEM = "MENU";
const char bagLabel[] PROGMEM = "BAG";
const char collectionLabel[] PROGMEM = "COLLECTION";
const char saveLabel[] PROGMEM = "SAVE";
const char partyLabel[] PROGMEM = "PARTY";
const char alreadyInPartyLabel[] PROGMEM = "ALREADY IN PARTY";
const char saveNeededLabel[] PROGMEM = "SAVE NEEDED";
const char emptyLabel[] PROGMEM = "EMPTY";
const char inLabel[] PROGMEM = "IN";

void drawLabel(uint8_t x, uint8_t y, const char *text) {
    char character;
    while ((character = static_cast<char>(pgm_read_byte(text++))) != '\0') {
        drawGlyph(x, y, static_cast<uint8_t>(character), Blit::OVERWRITE);
        x += 5;
    }
}

bool partyHasSlot(uint8_t slot) {
    return storePartySlot(0) == slot || storePartySlot(1) == slot ||
           storePartySlot(2) == slot;
}

bool isBook(const CollectionMenu &m) {
    return m.page == static_cast<uint8_t>(CollectionPage::Book);
}

void cacheRow(CollectionMenu &m, uint8_t row, uint8_t slot,
              uint8_t id, uint8_t number) {
    m.rowSlot[row] = slot;
    m.rowId[row] = id;
    m.rowLevel[row] = number;
    m.rowWidth[row] = readCreatureNameWidth(id);
    m.rowName[row] = readCreatureNameAddress(id);
}

// A single store scan counts instances for Collection or distinct species
// for the Compendium. Both pages cache only the four visible names.
uint8_t refreshRows(CollectionMenu &m) {
    for (uint8_t row = 0; row < kVisibleRows; ++row)
        m.rowSlot[row] = kNoSlot;
    m.rowParty = 0;
    uint8_t occupied = 0;
    uint8_t reads = 0;
    if (isBook(m)) {
        m.slotCursor = 0;
        if (Creature::SPECIES_COUNT <= 64) {
            for (uint8_t entry : worldProgress().species)
                if (entry == 'O') ++m.slotCursor;
        } else {
            for (uint8_t id = 0; id < Creature::SPECIES_COUNT; ++id)
                if (speciesStatus(id) == 'O') ++m.slotCursor;
        }
        occupied = Creature::SPECIES_COUNT;
        for (; reads < kVisibleRows; ++reads) {
            const uint8_t id = m.view.windowStart + reads;
            const uint8_t status = Creature::SPECIES_COUNT <= 64
                ? worldProgress().species[id] : speciesStatus(id);
            cacheRow(m, reads, status, id, id + 1);
        }
    }
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record;
        if (!storeRead(slot, record) || record.id >= Creature::SPECIES_COUNT)
            continue;
        if (isBook(m)) {
            const uint8_t row = record.id - m.view.windowStart;
            if (row < kVisibleRows) m.rowParty |= 1u << row;
            continue;
        }
        const uint8_t row = static_cast<uint8_t>(occupied - m.view.windowStart);
        if (row < kVisibleRows) {
            cacheRow(m, row, slot, record.id, levelFromExp(record.exp));
            ++reads;
            if (partyHasSlot(slot)) m.rowParty |= static_cast<uint8_t>(1u << row);
        }
        ++occupied;
    }
    m.view.itemCount = occupied;
    return reads;
}

// Cache the three live party slots into rows 0..2 on entering the party
// page: the live store assignment names the stable slot, whose record gives
// species and exp-derived level. A vacancy (255), an unreadable slot or a
// tombstone caches as EMPTY. Row 3 is left untouched: it carries the selected
// incoming identity while this page is up. Returns the name-table lookups.
uint8_t refreshPartyRows(CollectionMenu &m) {
    uint8_t reads = 0;
    for (uint8_t partySlot = 0; partySlot < kPartySlots; ++partySlot) {
        StoreRecord record;
        const uint8_t storeSlot = storePartySlot(partySlot);
        if (storeSlot == kNoSlot || !storeRead(storeSlot, record) ||
            record.id == STORE_RECORD_TOMBSTONE_ID) {
            // Vacant party draw reads only rowSlot; rows 0..2 are rebuilt
            // whenever the page is entered and the list rebuild on return
            // rewrites every field anyway.
            m.rowSlot[partySlot] = kNoSlot;
            continue;
        }
        cacheRow(m, partySlot, storeSlot, record.id, levelFromExp(record.exp));
        ++reads;
    }
    return reads;
}

void drawRoot(const CollectionMenu &m) {
    drawLabel(0, 0, menuLabel);
    for (uint8_t item = 0; item < kRootItems; ++item) {
        const uint8_t y = 12 + item * 13;
        if (item == m.rootCursor) drawGlyph(2, y, '>', Blit::OVERWRITE);
        drawLabel(12, y,
                  item == kRootBag ? bagLabel
                  : item == kRootCollection ? collectionLabel
                  : item == kRootBook ? bookLabel : saveLabel);
    }
}

// One cached name+level rendering shared by the list rows (name x8, level
// x92) and the party rows/footer (name x16, level x100). The selected name
// cell inverts (white fill, dark glyphs); the level stays on the black
// right gutter outside the 80-px cell.
void drawCachedIdentity(const CollectionMenu &m, uint8_t row, uint8_t nameX,
                        uint8_t levelX, uint8_t y, bool invert) {
    if (invert) Blit::fillRectInBounds(nameX, y, kNameMaxWidth, 8, WHITE);
    drawText(nameX, y, m.rowName[row], m.rowWidth[row],
             FRAME(invert ? 1 : 0));
    PpGlyph::number(levelX, static_cast<uint8_t>(y + 1), m.rowLevel[row]);
}

void drawList(const CollectionMenu &m) {
    if (isBook(m)) {
        drawLabel(0, 0, ownedLabel);
        if (Creature::SPECIES_COUNT > 99) {
            PpGlyph::number(34, 1, m.slotCursor);
            drawLabel(52, 0, ofLabel);
            PpGlyph::number(66, 1, Creature::SPECIES_COUNT);
        } else {
            PpGlyph::number(64, 1, m.slotCursor);
            drawLabel(74, 0, totalLabel);
        }
    } else {
        drawLabel(0, 0, collectionLabel);
    }
    uint8_t y = 12;
    for (uint8_t row = 0; row < kVisibleRows; ++row, y += 12) {
        if (m.rowSlot[row] == kNoSlot) continue;
        const bool selected =
            listViewItemAt(m.view, row) == m.view.cursor;
        if (selected) drawGlyph(0, y, '>', Blit::OVERWRITE);
        drawCachedIdentity(m, row, 8, 92, y, selected);
        if (isBook(m)) drawGlyph(110, y, m.rowSlot[row], Blit::OVERWRITE);
        if (m.rowParty & (1u << row))
            drawGlyph(122, y, isBook(m) ? 'C' : 'P', Blit::OVERWRITE);
    }
    // Feedback sits below the four instance rows so the cache stays unchanged.
    if (isBook(m)) drawLabel(0, 56, legend);
    else if (m.feedback == kFeedbackInParty)
        drawLabel(0, 56, alreadyInPartyLabel);
    else if (m.feedback == kFeedbackSaveNeeded)
        drawLabel(0, 56, saveNeededLabel);
}

void drawParty(const CollectionMenu &m) {
    drawLabel(0, 0, partyLabel);
    for (uint8_t slot = 0; slot < kPartySlots; ++slot) {
        const uint8_t y = static_cast<uint8_t>(12 + slot * 14);
        const bool selected = slot == m.slotCursor;
        if (selected) drawGlyph(0, y, '>', Blit::OVERWRITE);
        drawGlyph(8, y, static_cast<uint8_t>('1' + slot), Blit::OVERWRITE);
        if (m.rowSlot[slot] != kNoSlot && m.rowWidth[slot] != 0)
            drawCachedIdentity(m, slot, kPartyNameX, kPartyLevelX, y, selected);
        else
            drawLabel(kPartyNameX, y, emptyLabel);
    }
    // The selected incoming instance (row-3 cache) stays named below the
    // three party rows so its identity is visible before confirming.
    if (m.rowWidth[3] != 0) {
        drawLabel(0, kPartyFooterY, inLabel);
        drawCachedIdentity(m, 3, kPartyNameX, kPartyLevelX, kPartyFooterY, false);
    }
}

// The world menu lives here, outside the 193-byte ModeState union.
CollectionMenu worldMenu;

void openRoot() {
    worldMenu.page = static_cast<uint8_t>(CollectionPage::Root);
    worldMenu.rootCursor = 0;
    worldMenu.slotCursor = 0;
    worldMenu.pendingSlot = kNoSlot;
    worldMenu.choiceSlot = kNoSlot;
    worldMenu.choiceParty = 0;
    worldMenu.feedback = kFeedbackNone;
}
} // namespace

void collectionMenuOpen(CollectionMenu &m) {
    m.view.rows = kVisibleRows;
    m.view.windowStart = 0;
    m.view.cursor = 0;
    m.view.itemCount = 0;
    FxReadCounter::transitionExact(refreshRows(m));
}

void collectionMenuMove(CollectionMenu &m, int8_t delta) {
    const uint8_t before = m.view.windowStart;
    listViewMove(m.view, delta);
    // Cursor moves inside the window keep the cached rows; only a scroll
    // changes which instances the four rows show.
    if (before != m.view.windowStart)
        FxReadCounter::transitionExact(refreshRows(m));
}

uint8_t collectionMenuSelect(const CollectionMenu &m) {
    if (m.view.itemCount == 0) return kNoSlot;
    return m.rowSlot[m.view.cursor - m.view.windowStart];
}

void drawCollectionMenu(const CollectionMenu &m) {
    Blit::fillScreen();
    switch (static_cast<CollectionPage>(m.page)) {
    case CollectionPage::Root: drawRoot(m); break;
    case CollectionPage::Book:
    case CollectionPage::List: drawList(m); break;
    case CollectionPage::Party: drawParty(m); break;
    default: break;
    }
}

bool collectionMenuWorldOpen() {
    return static_cast<CollectionPage>(worldMenu.page) != CollectionPage::Closed;
}

CollectionPage collectionMenuWorldPage() {
    return static_cast<CollectionPage>(worldMenu.page);
}

CollectionChoice collectionMenuWorldChoice() {
    return {worldMenu.choiceSlot, worldMenu.choiceParty};
}

CollectionFeedback collectionMenuWorldFeedback() {
    return static_cast<CollectionFeedback>(worldMenu.feedback);
}

bool collectionMenuWorldApplyChoice(Player &player) {
    if (worldMenu.choiceSlot == kNoSlot) return false;
    const uint8_t slot = worldMenu.choiceSlot;
    const uint8_t index = static_cast<uint8_t>(worldMenu.choiceParty - 1);
    // Consume the choice before publication so a refusal cannot retry behind
    // the player's back; a new selection is required.
    worldMenu.choiceSlot = kNoSlot;
    for (uint8_t i = 0; i < PARTY_MAX; ++i) {
        if (storePartySlot(i) == slot) {
            worldMenu.feedback = kFeedbackInParty;
            return true;
        }
    }
    // First publish the outgoing member's current HP to its own record. Only
    // the HP byte changes, so exp and moves stay exact. A refusal here leaves
    // the live party and HP untouched.
    StoreRecord record;
    const uint8_t outgoing = storePartySlot(index);
    if (outgoing != kNoSlot) {
        if (!storeRead(outgoing, record)) {
            worldMenu.feedback = kFeedbackSaveNeeded;
            return true;
        }
        record.hpEncoded = static_cast<uint8_t>(player.creatureHPs[index] + 1);
        if (!storeWrite(outgoing, record)) {
            worldMenu.feedback = kFeedbackSaveNeeded;
            return true;
        }
    }
    // Read the incoming record before updating the live party.
    if (!storeRead(slot, record) ||
        record.id == STORE_RECORD_TOMBSTONE_ID) {
        worldMenu.feedback = kFeedbackSaveNeeded;
        return true;
    }
    const uint8_t hp = storeInstanceHP(record);
    storeAssign(index, slot, hp);
    // Reconstruct only the selected member, installing its exact current HP.
    // The outgoing record write and this reconstruction are the swap's species
    // lookups; the encoded HP decides whether a max-HP read is also needed, so
    // declare the whole boundary instead of a fixed count.
    player.party[index].load(record);
    player.creatureHPs[index] = hp;
    // Confirming returned to the list page, so rebuild its cached rows to
    // name the new assignment's party marks, not the pre-swap ones. The
    // rebuild's name lookups join the load's in the one boundary below.
    refreshRows(worldMenu);
    FxReadCounter::transitionCurrent();
    worldMenu.feedback = kFeedbackNone;
    return true;
}

bool collectionMenuWorldInput(uint8_t edges, bool worldIdle,
                              const item::Inventory &inv) {
    switch (static_cast<CollectionPage>(worldMenu.page)) {
    case CollectionPage::Closed:
        if ((edges & INVENTORY_MENU_B) == 0 || !worldIdle) return false;
        openRoot();
        return true;
    case CollectionPage::Bag:
        // The bag owns its four-row page and edges; B returns to this root.
        inventoryMenuWorldInput(edges, true, inv);
        if (!inventoryMenuWorldOpen())
            worldMenu.page = static_cast<uint8_t>(CollectionPage::Root);
        return true;
    case CollectionPage::Root:
        if (edges & INVENTORY_MENU_B) {
            worldMenu.page = static_cast<uint8_t>(CollectionPage::Closed);
        } else if (edges & INVENTORY_MENU_UP) {
            if (worldMenu.rootCursor > 0) --worldMenu.rootCursor;
        } else if (edges & INVENTORY_MENU_DOWN) {
            if (worldMenu.rootCursor + 1 < kRootItems) ++worldMenu.rootCursor;
        } else if (edges & INVENTORY_MENU_A) {
            if (worldMenu.rootCursor == kRootBag) {
                // Fresh composite open: the bag's own static tracks its page.
                inventoryMenuWorldInput(INVENTORY_MENU_B, true, inv);
                worldMenu.page = static_cast<uint8_t>(CollectionPage::Bag);
            } else if (worldMenu.rootCursor == kRootCollection ||
                       worldMenu.rootCursor == kRootBook) {
                worldMenu.feedback = kFeedbackNone;
                worldMenu.page = static_cast<uint8_t>(
                    worldMenu.rootCursor == kRootBook ? CollectionPage::Book
                                                      : CollectionPage::List);
                collectionMenuOpen(worldMenu);
            } else {
                // Close the menu before starting the checkpoint. SAVING owns
                // the frame until publication completes.
                worldMenu.page = static_cast<uint8_t>(CollectionPage::Closed);
                SaveController::begin(GameState_t::WORLD);
            }
        }
        return true;
    case CollectionPage::Book:
    case CollectionPage::List:
        if (edges & INVENTORY_MENU_B) {
            worldMenu.page = static_cast<uint8_t>(CollectionPage::Root);
        } else if (edges & INVENTORY_MENU_UP) {
            collectionMenuMove(worldMenu, -1);
        } else if (edges & INVENTORY_MENU_DOWN) {
            collectionMenuMove(worldMenu, 1);
        } else if ((edges & INVENTORY_MENU_A) && !isBook(worldMenu)) {
            const uint8_t slot = collectionMenuSelect(worldMenu);
            if (slot != kNoSlot) {
                // Carry the selected row's cached identity into the row-3
                // cache before rows 0..2 are rebuilt as the party rows; the
                // party footer reads it back. B/confirm rebuilds the list.
                const uint8_t row =
                    static_cast<uint8_t>(worldMenu.view.cursor -
                                         worldMenu.view.windowStart);
                worldMenu.rowName[3] = worldMenu.rowName[row];
                worldMenu.rowId[3] = worldMenu.rowId[row];
                worldMenu.rowLevel[3] = worldMenu.rowLevel[row];
                worldMenu.rowWidth[3] = worldMenu.rowWidth[row];
                worldMenu.pendingSlot = slot;
                worldMenu.slotCursor = 0;
                worldMenu.feedback = kFeedbackNone;
                FxReadCounter::transitionExact(refreshPartyRows(worldMenu));
                worldMenu.page = static_cast<uint8_t>(CollectionPage::Party);
            }
        }
        return true;
    case CollectionPage::Party:
        if (edges & INVENTORY_MENU_B) {
            // Page boundary: rows 0..2 held the party cache, so rebuild the
            // list rows (and party marks) instead of showing stale entries.
            FxReadCounter::transitionExact(refreshRows(worldMenu));
            worldMenu.page = static_cast<uint8_t>(CollectionPage::List);
        } else if (edges & INVENTORY_MENU_UP) {
            if (worldMenu.slotCursor > 0) --worldMenu.slotCursor;
        } else if (edges & INVENTORY_MENU_DOWN) {
            if (worldMenu.slotCursor + 1 < kPartySlots) ++worldMenu.slotCursor;
        } else if (edges & INVENTORY_MENU_A) {
            worldMenu.choiceSlot = worldMenu.pendingSlot;
            worldMenu.choiceParty = static_cast<uint8_t>(worldMenu.slotCursor + 1);
            FxReadCounter::transitionExact(refreshRows(worldMenu));
            worldMenu.page = static_cast<uint8_t>(CollectionPage::List);
        }
        return true;
    }
    return true;
}

void collectionMenuWorldDraw(const item::Inventory &inv) {
    if (worldMenu.page == static_cast<uint8_t>(CollectionPage::Bag))
        inventoryMenuWorldDraw(inv);
    else
        drawCollectionMenu(worldMenu);
}
