#include "CollectionMenu.hpp"

#include <avr/pgmspace.h>

#include "../../common.hpp"
#include "../../globals.hpp"
#include "../../creature/LevelCurve.hpp"
#include "../../creature/QuestCompanion.hpp"
#include "../../save/SaveFile.hpp"
#include "../../lib/Blit.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/ReadData.hpp"
#include "../../lib/Text.hpp"
#include "../../player/Player.hpp"
#include "../../save/Compaction.hpp"
#include "../../save/SaveController.hpp"
#include "../../audio/Audio.hpp"
#include "../PpGlyph.hpp"
#include "InventoryMenu.hpp"

extern Player player;

// Both collection and Tower pages are packed in framebuffer order.
void drawMenuFrame(uint24_t base, uint16_t index) {
    FX::readDataBytes(base + (static_cast<uint24_t>(index) << 10),
                      Arduboy2Base::sBuffer, 1024);
}

namespace {
constexpr uint8_t kVisibleRows = 4;
constexpr uint8_t kRootItems = 4;
constexpr uint8_t kRootBag = 1;
constexpr uint8_t kRootBook = 2;
constexpr uint8_t kNameMaxWidth = 80;
constexpr uint8_t kPartySlots = 3;
constexpr uint8_t kNoSlot = 255;
constexpr uint8_t kFeedbackNone = static_cast<uint8_t>(CollectionFeedback::None);
constexpr uint8_t kFeedbackInParty = static_cast<uint8_t>(CollectionFeedback::InParty);
constexpr uint8_t kFeedbackSaveNeeded =
    static_cast<uint8_t>(CollectionFeedback::SaveNeeded);

bool partyHasSlot(uint8_t slot) {
    return storePartySlot(0) == slot || storePartySlot(1) == slot ||
           storePartySlot(2) == slot;
}

void cacheRow(CollectionMenu &m, uint8_t row, uint8_t slot,
              uint8_t id, uint8_t number) {
    m.rowSlot[row] = slot;
    m.rowId[row] = id;
    m.rowLevel[row] = number;
    m.rowWidth[row] = readCreatureNameWidth(id);
    m.rowName[row] = readCreatureNameAddress(id);
}

uint8_t refreshRows(CollectionMenu &m) {
    for (uint8_t row = 0; row < kVisibleRows; ++row)
        m.rowSlot[row] = kNoSlot;
    m.rowParty = 0;
    uint8_t occupied = 0;
    uint8_t reads = 0;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record;
        if (!storeRead(slot, record) || record.id >= Creature::SPECIES_COUNT)
            continue;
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

// Packed by cgfx-tools in lure_book.rs. Each detail bank has 128
// creatures followed by 14 lure designs. A row is two display pages.
constexpr uint8_t entries = 142;
static_assert(lureItemLabels - lurePages == 855UL * 1024,
              "Rebuild cgfx-tools and regenerate the illustrated journal");
// Independent windows survive leaving a section, including a trip to storage.
ListView guides[] = {{128,3,0,0}, {14,3,0,0}, {3,3,0,0}};
constexpr uint16_t portraits = 9 + entries * 4;
constexpr uint24_t rows = lurePages + (portraits + 129UL) * 1024;
using Page = CollectionPage;

uint8_t discovery(uint8_t i) {
    if (i >= 128) return item::lureFound(i - 128) ? 2 : 0;
    const uint8_t status = speciesStatus(i);
    return status == 'O' ? 2 : status == 'S';
}

__attribute__((noinline)) void gauge(uint8_t x, uint8_t y, uint8_t width, uint8_t value, uint8_t max) {
    Blit::fillRectInBounds(x, y, (uint16_t(value)*width+max-1)/max, 5, WHITE);
}

void drawSections(const CollectionMenu &m) {
    drawMenuFrame(lurePages, 4 + m.feedback);
    uint8_t i = 0;
    for (;;) {
        const uint8_t end = i ? entries : 128;
        uint8_t total = 0;
        do { total += discovery(i++) == 2; } while (i < end);
        uint8_t y = end == 128 ? 18 : 42;
        PpGlyph::number(82, y, total);
        gauge(17, y+9, 108, total, end == 128 ? 128 : 14);
        if (i == entries) break;
    }
}

__attribute__((noinline)) void drawGuide(const CollectionMenu &m) {
    const bool swap = m.page == uint8_t(Page::Party);
    const uint8_t section = swap ? 2 : m.page - uint8_t(Page::Book);
    const bool party = section == 2;
    const bool zoom = !swap && m.slotCursor;
    const ListView &view = guides[section];
    const uint8_t cursor = swap ? m.slotCursor : view.cursor;
    if (swap) {
        FX::readDataBytes(rows + entries*1024UL + (cursor == 3 ? 256 : 0),
                          Arduboy2Base::sBuffer, 256);
        const uint8_t incoming = m.view.cursor - m.view.windowStart;
        drawText(32,4,m.rowName[incoming],m.rowWidth[incoming],0);
        PpGlyph::number(114,5,m.rowLevel[incoming]);
    } else if (!zoom) drawMenuFrame(lurePages, 6 + section);
    for (uint8_t row = 0; row < 3; ++row) {
        const uint8_t i = zoom ? cursor : view.windowStart + row;
        const Creature &c = player.party[party ? i : 0];
        const uint8_t id = party ? (c.occupied() ? c.id : 128) :
            section ? 128 + i : i;
        uint8_t *dest = Arduboy2Base::sBuffer + (uint16_t(row+1)<<8);
        if (zoom) {
            drawMenuFrame(lurePages, id + (party ? portraits :
                9 + (m.slotCursor-1)*entries));
        } else {
            const uint16_t index = (party ? 3 : discovery(id))*entries + id;
            FX::readDataBytes(rows + (uint24_t(index)<<8), dest, 256);
        }
        if (party && id != 128) {
            const uint8_t y = (row+1)*16;
            const uint8_t hp = player.creatureHPs[i];
            PpGlyph::number(109,y+1,c.level);
            PpGlyph::number(89,y+9,hp);
            PpGlyph::number(109,y+9,c.hp);
            gauge(zoom ? 54 : 22, zoom ? 36 : y+10, 62, hp, c.hp);
        }
        if (zoom) break;
        if (i == cursor) {
            uint8_t n = 0;
            do { *dest ^= 255; ++dest; } while (++n);
        }
    }
}

void drawList(const CollectionMenu &m) {
    drawMenuFrame(menuPages, m.feedback);
    uint8_t y = 12;
    for (uint8_t row = 0; row < kVisibleRows; ++row, y += 12) {
        if (m.rowSlot[row] == kNoSlot) continue;
        const bool selected =
            m.view.windowStart + row == m.view.cursor;
        if (selected) drawGlyph(0, y, '>', Blit::OVERWRITE);
        if (selected) Blit::fillRectInBounds(8, y, kNameMaxWidth, 8, WHITE);
        drawText(8, y, m.rowName[row], m.rowWidth[row], FRAME(selected));
        PpGlyph::number(92, y+1, m.rowLevel[row]);
        if (m.rowParty & (1u << row))
            drawGlyph(122, y, 'P', Blit::OVERWRITE);
    }
}

// The world menu lives here, outside the 193-byte ModeState union.
CollectionMenu worldMenu;

// Each record is a base card index and seven flag IDs (255 pads unused
// steps). The first unmet step is current. Its successor is the done card
// when every flag is set. Storage and guide depth are idle on this page.
constexpr uint8_t questCount = questPagesCount;
constexpr uint8_t questStride = 8;
constexpr uint24_t questCards = questPages + questCount * questStride;
bool openQuest(uint8_t index) {
    uint8_t row[questStride];
    FxRead::bytes(questPages + index * questStride, row, sizeof(row));
    FxReadCounter::transitionCurrent();
    bool completed = row[1] != 255;
    uint8_t card = row[0];
    for (uint8_t i = 1; i < questStride; ++i) {
        const uint8_t id = row[i];
        if (id == 255) break;
        if (id >= STORY_FLAG_BYTES * 8 || !(saveState.flags[id >> 3] & (1u << (id & 7)))) {
            completed = false;
            break;
        }
        ++card;
    }
    const uint8_t start = questStartBit + index;
    if (!completed && !(saveState.flags[start >> 3] & (1u << (start & 7)))) return false;
    worldMenu.page = uint8_t(Page::Quests);
    worldMenu.view.cursor = index;
    worldMenu.slotCursor = card;
    return true;
}

void seekQuest(int8_t index, int8_t direction, uint8_t remaining) {
    for (; index >= 0 && index < questCount; index += direction) {
        if (openQuest(index) && --remaining == 0) break;
    }
}

void openRoot() {
    worldMenu.page = static_cast<uint8_t>(CollectionPage::Root);
    worldMenu.rootCursor = 0;
    worldMenu.slotCursor = 0;
    worldMenu.choiceSlot = kNoSlot;
    worldMenu.choiceParty = 0;
    worldMenu.feedback = kFeedbackNone;
}

} // namespace

void collectionMenuOpenStorage() {
    openRoot();
    worldMenu.page = uint8_t(Page::List);
    collectionMenuOpen(worldMenu);
}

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

// Keep this switch out of main. With multiple inlined jump tables the
// relaxed AVR link pointed into instructions before the dispatch table.
__attribute__((noinline)) void drawCollectionMenu(const CollectionMenu &m) {
    switch (static_cast<CollectionPage>(m.page)) {
    case CollectionPage::Root:
        drawMenuFrame(lurePages, m.rootCursor + (audio::isMuted() ? 851 : 0));
        break;
    case Page::Joined: drawMenuFrame(lurePages, 9 + m.slotCursor); break;
    case Page::Map:
        drawMenuFrame(atlasPages, m.rowId[0]);
        Blit::fillRectInBounds(m.rowId[1]-2, m.rowId[2]-2, 5, 5, BLACK);
        Blit::fillRectInBounds(m.rowId[1]-1, m.rowId[2]-1, 3, 3, WHITE);
        break;
    case Page::Sections:
        if (m.rootCursor == kRootBook) drawSections(m);
        else drawMenuFrame(lurePages, 849 + m.feedback);
        break;
    case Page::Quests: if (m.view.cursor == 255) drawMenuFrame(questEmpty, 0);
        else drawMenuFrame(questCards, m.slotCursor); break;
    case Page::Party:
    case Page::Status:
    case Page::Lures:
    case Page::Book: drawGuide(m); break;
    case CollectionPage::List: drawList(m); break;
    default: break;
    }
}

void collectionMenuShowJoined(uint8_t species) {
    worldMenu.page = uint8_t(Page::Joined);
    worldMenu.slotCursor = species;
    worldMenu.choiceSlot = kNoSlot;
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
    if (partyHasSlot(slot)) {
        worldMenu.feedback = kFeedbackInParty;
        return true;
    }
    if (index == kPartySlots) {
        // Rebuild from the start so deleting the last row cannot strand the cursor.
        if (storeRemove(slot)) collectionMenuOpen(worldMenu);
        else worldMenu.feedback = kFeedbackSaveNeeded;
        return true;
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

__attribute__((noinline)) bool collectionMenuWorldInput(uint8_t edges, bool worldIdle,
                              const item::Inventory &inv) {
    switch (static_cast<CollectionPage>(worldMenu.page)) {
    case Page::Joined:
        if (edges & (INVENTORY_MENU_A | INVENTORY_MENU_B)) worldMenu.page = uint8_t(Page::Closed);
        return true;
    case CollectionPage::Closed:
        if ((edges & INVENTORY_MENU_B) == 0 || !worldIdle) return false;
        openRoot();
        return true;
    case CollectionPage::Bag:
        // The bag owns its list and detail pages. B backs out one level.
        inventoryMenuWorldInput(edges, true, inv);
        if (!inventoryMenuWorldOpen())
            worldMenu.page = static_cast<uint8_t>(CollectionPage::Root);
        return true;
    case Page::Map:
        if (edges & INVENTORY_MENU_B) worldMenu.page = uint8_t(Page::Root);
        return true;
    case Page::Quests: {
        const uint8_t index = worldMenu.view.cursor;
        if (edges & INVENTORY_MENU_B) {
            worldMenu.page = uint8_t(Page::Sections);
            worldMenu.slotCursor = 0;
        } else if (index != 255) {
            if (edges & INVENTORY_MENU_LEFT) seekQuest(index - 1, -1, 10);
            else if (edges & INVENTORY_MENU_RIGHT) seekQuest(index + 1, 1, 10);
            else if (edges & INVENTORY_MENU_UP) seekQuest(index - 1, -1, 1);
            else if (edges & INVENTORY_MENU_DOWN) seekQuest(index + 1, 1, 1);
        }
        return true;
    }
    case Page::Sections:
        if (edges & INVENTORY_MENU_B) worldMenu.page = uint8_t(Page::Root);
        else if (worldMenu.rootCursor == kRootBook && (edges & INVENTORY_MENU_RIGHT))
        {
            worldMenu.page = uint8_t(Page::Quests);
            worldMenu.view.cursor = 255;
            seekQuest(0, 1, 1);
        } else if (edges & INVENTORY_MENU_A) {
            if (worldMenu.rootCursor == kRootBook)
                worldMenu.page = uint8_t(Page::Book) + worldMenu.feedback;
            else if (worldMenu.feedback)
                worldMenu.page = uint8_t(Page::Root);
            else {
                worldMenu.page = uint8_t(Page::Closed);
                SaveController::begin(GameState_t::WORLD);
            }
        } else if (edges & (INVENTORY_MENU_UP | INVENTORY_MENU_DOWN))
            worldMenu.feedback = !!(edges & INVENTORY_MENU_DOWN);
        return true;
    case Page::Status:
    case Page::Book:
    case Page::Lures: {
        const bool party = worldMenu.page == uint8_t(Page::Status);
        uint8_t &depth = worldMenu.slotCursor;
        ListView &view = guides[worldMenu.page - uint8_t(Page::Book)];
        const uint8_t i = view.cursor;
        if (depth) {
            if (edges & INVENTORY_MENU_LEFT) edges |= INVENTORY_MENU_B;
            if (edges & INVENTORY_MENU_RIGHT) edges |= INVENTORY_MENU_A;
        }
        if (edges & (INVENTORY_MENU_A | INVENTORY_MENU_B)) {
            const uint8_t access = party ? (player.party[i].occupied() ? 2 : 0) :
                discovery(i + (worldMenu.feedback ? 128 : 0));
            if (edges & INVENTORY_MENU_B) {
                if (!depth) worldMenu.page = uint8_t(party ? Page::Root : Page::Sections);
                else depth = access == 1 ? 0 : depth - 1;
            } else if (access == 1) {
                // Seen creatures can only toggle the Habitat and recruit hint.
                depth = depth ? 0 : 2;
            } else if (access) {
                depth = depth == (party ? 1 : 4) ? 0 : depth + 1;
            }
        } else if (!depth && (edges & (INVENTORY_MENU_LEFT | INVENTORY_MENU_RIGHT)))
            listViewMove(view, edges & INVENTORY_MENU_RIGHT ? 10 : -10);
        else if (!depth && (edges & (INVENTORY_MENU_UP | INVENTORY_MENU_DOWN)))
            listViewMove(view, edges & INVENTORY_MENU_DOWN ? 1 : -1);
        return true;
    }
    case CollectionPage::Root:
        if (edges & INVENTORY_MENU_B) {
            worldMenu.page = static_cast<uint8_t>(CollectionPage::Closed);
        } else if (edges & INVENTORY_MENU_RIGHT) {
            audio::setMuted(!audio::isMuted());
        } else if (edges & INVENTORY_MENU_LEFT) {
            // Storage rows are reloaded on entry. Cache page and marker here.
            const uint24_t tile = gameState.playerLocation;
            FxRead::bytes(atlasIndex + (tile << 1) + tile, worldMenu.rowId, 3);
            FxReadCounter::transitionExact(1);
            worldMenu.page = uint8_t(Page::Map);
        } else if (edges & INVENTORY_MENU_UP) {
            if (worldMenu.rootCursor > 0) --worldMenu.rootCursor;
        } else if (edges & INVENTORY_MENU_DOWN) {
            if (worldMenu.rootCursor + 1 < kRootItems) ++worldMenu.rootCursor;
        } else if (edges & INVENTORY_MENU_A) {
            if (worldMenu.rootCursor == kRootBag) {
                // Fresh composite open: the bag's own static tracks its page.
                inventoryMenuWorldInput(INVENTORY_MENU_B, true, inv);
                worldMenu.page = static_cast<uint8_t>(CollectionPage::Bag);
            } else if (worldMenu.rootCursor >= kRootBook) {
                worldMenu.page = uint8_t(Page::Sections);
                worldMenu.feedback = 0;
            } else {
                worldMenu.page = uint8_t(Page::Status);
            }
        }
        return true;
    case CollectionPage::List:
        if (edges & INVENTORY_MENU_B) {
            worldMenu.page = uint8_t(Page::Closed);
        } else if (edges & INVENTORY_MENU_UP) {
            collectionMenuMove(worldMenu, -1);
        } else if (edges & INVENTORY_MENU_DOWN) {
            collectionMenuMove(worldMenu, 1);
        } else if (edges & INVENTORY_MENU_A) {
            if (worldMenu.view.itemCount) {
                worldMenu.slotCursor = 0;
                worldMenu.feedback = kFeedbackNone;
                worldMenu.page = static_cast<uint8_t>(CollectionPage::Party);
            }
        }
        return true;
    case CollectionPage::Party:
        if (edges & INVENTORY_MENU_B) {
            worldMenu.page = static_cast<uint8_t>(CollectionPage::List);
        } else if (edges & INVENTORY_MENU_UP) {
            if (worldMenu.slotCursor > 0) --worldMenu.slotCursor;
        } else if (edges & INVENTORY_MENU_DOWN) {
            // The fourth choice releases an instance. A one-time companion
            // can move into any party slot but cannot be gathered again.
            const uint8_t row = worldMenu.view.cursor - worldMenu.view.windowStart;
            const uint8_t last = kPartySlots - isQuestCompanion(worldMenu.rowId[row]);
            if (worldMenu.slotCursor < last) ++worldMenu.slotCursor;
        } else if (edges & INVENTORY_MENU_A) {
            worldMenu.choiceSlot = collectionMenuSelect(worldMenu);
            worldMenu.choiceParty = static_cast<uint8_t>(worldMenu.slotCursor + 1);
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
