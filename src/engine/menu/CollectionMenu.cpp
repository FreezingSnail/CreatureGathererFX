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
#include "../../lib/CreatureLabel.hpp"
#include "../../lib/Text.hpp"
#include "../../player/Player.hpp"
#include "../../save/Compaction.hpp"
#include "../../save/SaveController.hpp"
#include "../../audio/Audio.hpp"
#include "../PpGlyph.hpp"
#include "InventoryMenu.hpp"
#include "../world/RegionCue.hpp"

RegionCue regionCue;

extern Player player;

// Both collection and Tower pages are packed in framebuffer order.
void drawMenuFrame(uint24_t base, uint16_t index) {
    FX::readDataBytes(base + (static_cast<uint24_t>(index) << 10),
                      Arduboy2Base::sBuffer, 1024);
}

bool storyBit(uint8_t id) {
    return id < sizeof(saveState.flags) * 8 && (saveState.flags[id >> 3] & (1u << (id & 7)));
}

namespace {
constexpr uint8_t kVisibleRows = 4;
constexpr uint8_t kRootItems = 4;
constexpr uint8_t kRootBag = 1;
constexpr uint8_t kRootBook = 2;
constexpr uint8_t kPartySlots = 3;
// The separate release panel continues the cursor numbering so the
// confirmed outgoing intent remains cursor + 1. Only Right enters it.
constexpr uint8_t kRelease = kPartySlots;
constexpr uint8_t kCancel = kRelease + 1;
constexpr uint8_t kNoSlot = 255;
constexpr uint8_t kFeedbackNone = static_cast<uint8_t>(CollectionFeedback::None);
constexpr uint8_t kFeedbackInParty = static_cast<uint8_t>(CollectionFeedback::InParty);
constexpr uint8_t kFeedbackSaveNeeded =
    static_cast<uint8_t>(CollectionFeedback::SaveNeeded);

int8_t listDelta(uint8_t edges) {
    if (edges & (INVENTORY_MENU_LEFT | INVENTORY_MENU_RIGHT))
        return edges & INVENTORY_MENU_RIGHT ? 10 : -10;
    return edges & INVENTORY_MENU_DOWN ? 1 : -1;
}

constexpr uint8_t directions = INVENTORY_MENU_LEFT | INVENTORY_MENU_RIGHT |
                               INVENTORY_MENU_UP | INVENTORY_MENU_DOWN;

// Zero denotes a boxed instance. Empty slots (255) also identify the
// first vacancy when opening the assignment picker.
uint8_t partyNumber(uint8_t slot) {
    for (uint8_t i = 0; i < kPartySlots; ++i)
        if (saveState.partySlots[i] == slot) return i + 1;
    return 0;
}

void cacheRow(CollectionMenu &m, uint8_t row, uint8_t slot,
              uint8_t id, uint8_t number) {
    m.rowSlot[row] = slot;
    m.rowId[row] = id;
    m.rowLevel[row] = number;
}

void refreshRows(CollectionMenu &m) {
    for (uint8_t row = 0; row < kVisibleRows; ++row)
        m.rowSlot[row] = kNoSlot;
    uint8_t occupied = 0;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record;
        if (!storeRead(slot, record) || record.id >= Creature::SPECIES_COUNT)
            continue;
        const uint8_t row = static_cast<uint8_t>(occupied - m.view.windowStart);
        if (row < kVisibleRows) {
            cacheRow(m, row, slot, record.id, levelFromExp(record.exp));
        }
        ++occupied;
    }
    m.view.itemCount = occupied;
}

// Packed by cgfx-tools in lure_book.rs. Each detail bank has 128
// creatures followed by 14 lure designs. A row is two display pages.
constexpr uint8_t entries = 142;
// The original bank (including move strips) rounds up to frame 990.
// Each site has two frames, with the first phase of each entry already there.
constexpr uint24_t siteBytes = atlasIndex - lureNav;
static_assert(siteBytes % 12 == 0 && siteBytes >= entries * 12 &&
              lureItemLabels - lurePages == (990UL + siteBytes / 6 - entries) * 1024,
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
    drawMenuFrame(lurePages, m.feedback == 2 ? 858 : 4 + m.feedback);
    uint8_t i = 0;
    for (;;) {
        const uint8_t end = i ? entries : 128;
        uint8_t total = 0;
        do { total += discovery(i++) == 2; } while (i < end);
        if (total == 128)
            FX::readDataBytes(lurePages + 857UL * 1024, Arduboy2Base::sBuffer + 896, 128);
        uint8_t y = end == 128 ? 13 : 29;
        PpGlyph::number(82, y, total);
        gauge(17, y+8, 108, total, end == 128 ? 128 : 14);
        if (i == entries) break;
    }
}

bool emptyParty() {
    return !(player.party[0].level | player.party[1].level | player.party[2].level);
}

void drawGuide(const CollectionMenu &m) {
    const bool swap = m.page == uint8_t(Page::Party);
    const uint8_t section = swap ? 2 : m.page - uint8_t(Page::Book);
    const bool party = section == 2;
    const bool zoom = !swap && m.slotCursor;
    const ListView &view = guides[section];
    const uint8_t cursor = swap ? m.slotCursor : view.cursor;
    if (swap) {
        const uint8_t incoming = m.view.cursor - m.view.windowStart;
        const uint8_t id = m.rowId[incoming];
        const bool release = cursor >= kRelease;
        if (release) {
            drawMenuFrame(lurePages, 855 + kCancel - cursor);
            PpGlyph::number(37,31,m.rowSlot[incoming] + 1);
        }
        const uint8_t header = id + (release ? 128 : 0);
        FX::readDataBytes(lurePages + 916UL*1024 + (uint24_t(header)<<8),
                          Arduboy2Base::sBuffer, 256);
        PpGlyph::number(79,1,m.rowLevel[incoming]);
        PpGlyph::number(15,9,m.incomingHP);
        if (release) return;
    } else if (!zoom) {
        if (party && emptyParty()) {
            drawMenuFrame(lurePages, 862 + storyBit(1));
            return;
        }
        const bool readable = party ? player.party[cursor].occupied() :
            discovery(section ? 128 + cursor : cursor);
        drawMenuFrame(lurePages, (readable ? 6 : 859) + section);
    }
    for (uint8_t row = 0; row < 3; ++row) {
        const uint8_t i = zoom ? cursor : view.windowStart + row;
        const Creature &c = player.party[party ? i : 0];
        const uint8_t id = party ? (c.occupied() ? c.id : 128) :
            section ? 128 + i : i;
        uint8_t *dest = Arduboy2Base::sBuffer + (uint16_t(row+1)<<8);
        if (zoom) {
            uint16_t frame = id + (party ? portraits : 9);
            if (m.slotCursor == 2)
                frame = m.habitat.phase[(Arduboy2Base::frameCount >> 4) & 1];
            else if (m.slotCursor >= 3)
                frame = m.habitat.tabs[m.slotCursor-3];
            drawMenuFrame(lurePages, frame);
            if (!section && m.slotCursor == 2 && discovery(id) == 1)
                FX::readDataBytes(lurePages + 857UL*1024 + 128, Arduboy2Base::sBuffer + 90, 38);
        } else {
            const uint16_t index = swap && id == 128 ? entries*4 :
                (party ? 3 : discovery(id))*entries + id;
            FX::readDataBytes(rows + (uint24_t(index)<<8), dest, 256);
        }
        if (party && id != 128) {
            const uint8_t y = (row+1)*16;
            const uint8_t hp = player.creatureHPs[i];
            PpGlyph::number(109,y+1,c.level);
            PpGlyph::number(89,y+9,hp);
            PpGlyph::number(109,y+9,c.hp);
            if (hp) gauge(zoom ? 54 : 52, zoom ? 33 : y+10, 32, hp, c.hp);
            else drawGlyph(zoom ? 90 : 53, zoom ? 32 : y+8, 'X', Blit::OVERWRITE);
            if (zoom)
                Blit::draw(52, 48, 76, 16, lurePages + 980UL*1024,
                           c.attackMask + (cursor && hp ? 32 : 0));
        }
        if (zoom) break;
        if (i == cursor) {
            uint8_t n = 0;
            do { *dest ^= 255; ++dest; } while (++n);
        }
    }
}

void drawList(const CollectionMenu &m) {
    const uint8_t hint = !m.view.itemCount ? 3 : partyNumber(collectionMenuSelect(m)) ?
        kFeedbackInParty : m.feedback;
    drawMenuFrame(lurePages, 864 + hint);
    uint8_t y = 12;
    for (uint8_t row = 0; row < kVisibleRows; ++row, y += 12) {
        if (m.rowSlot[row] == kNoSlot) continue;
        const bool selected =
            m.view.windowStart + row == m.view.cursor;
        if (selected) drawGlyph(0, y, '>', Blit::OVERWRITE);
        drawText(8, y, CreatureLabel::address(m.rowId[row]), CreatureLabel::width, FRAME(selected));
        PpGlyph::number(92, y+1, m.rowLevel[row]);
        const uint8_t number = partyNumber(m.rowSlot[row]);
        if (number) {
            drawGlyph(112, y, 'P', Blit::OVERWRITE);
            PpGlyph::number(120,y+1,number);
        }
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
bool openQuest(uint8_t index, bool opening) {
    uint8_t row[questStride];
    FxRead::bytes(questPages + index * questStride, row, sizeof(row));
    FxReadCounter::transitionCurrent();
    bool completed = row[1] != 255;
    uint8_t card = row[0];
    for (uint8_t i = 1; i < questStride; ++i) {
        const uint8_t id = row[i];
        if (id == 255) break;
        if (!storyBit(id)) {
            completed = false;
            break;
        }
        ++card;
    }
    const uint8_t start = questStartBit + index;
    if (!completed && !storyBit(start)) return false;
    // On entry, retain the first completed card as a fallback while
    // searching for unfinished work. Manual navigation visits both.
    if (opening && completed && worldMenu.view.cursor != 255) return false;
    worldMenu.view.cursor = index;
    worldMenu.slotCursor = card;
    return !opening || !completed;
}

void seekQuest(int8_t index, int8_t direction, uint8_t remaining) {
    for (; index >= 0 && index < questCount; index += direction) {
        if (openQuest(index, !remaining) && (!remaining || --remaining == 0)) break;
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

// The pin bobs independently of its fixed dot. Near the title it points up.
void drawMapPin(uint8_t x, uint8_t y) {
    const bool up = y < 31;
    const uint8_t phase = (Arduboy2Base::frameCount >> 3) & 3;
    Blit::draw(x - 5, y - (up ? 1 : 14), 11, 16, atlasPins,
               phase + (up ? 4 : 0), Blit::PLUSMASK);
}

void openHabitat(uint16_t site) {
    auto &entry = worldMenu.habitat;
    static_assert(sizeof(entry) == 12, "habitat directory row");
    FxRead::bytes(lureNav + site * sizeof(entry),
                  reinterpret_cast<uint8_t *>(&entry), sizeof(entry));
    FxReadCounter::transitionCurrent();
}

} // namespace

void drawWorldMap() {
    drawMenuFrame(atlasPages, regionCue.page);
    if (!(Arduboy2Base::currentButtonState & A_BUTTON)) {
        drawMapPin(regionCue.worldX, regionCue.worldY);
        drawMapPin(regionCue.x, regionCue.y);
    }
}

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
    refreshRows(m);
}

void collectionMenuMove(CollectionMenu &m, int8_t delta) {
    const uint8_t before = m.view.windowStart;
    listViewMove(m.view, delta);
    // Cursor moves inside the window keep the cached rows; only a scroll
    // changes which instances the four rows show.
    if (before != m.view.windowStart)
        refreshRows(m);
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
        drawWorldMap();
        break;
    case Page::Sections:
        if (m.rootCursor == kRootBook) drawSections(m);
        else {
            drawMenuFrame(lurePages, 849 + m.feedback);
            FX::readDataBytes(atlasPages + (uint24_t(regionCue.page)<<10),
                              Arduboy2Base::sBuffer, 128);
            uint8_t count = 0;
            for (uint8_t slot : saveState.partySlots) count += slot != kNoSlot;
            PpGlyph::number(38,10,count);
        }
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
    if (worldMenu.page == uint8_t(Page::Party) && worldMenu.slotCursor >= kRelease)
        return Page::Release;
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
    if (index == kPartySlots) {
        if (storeRemove(slot)) {
            // Keep the successor selected, or the previous entry at the end.
            ListView &view = worldMenu.view;
            if (view.cursor && view.cursor + 1 == view.itemCount)
                listViewMove(view, -1);
            refreshRows(worldMenu);
        } else worldMenu.feedback = kFeedbackSaveNeeded;
        return true;
    }
    // First publish the outgoing member's current HP to its own record. Only
    // the HP byte changes, so exp and moves stay exact. A refusal here leaves
    // the live party and HP untouched.
    StoreRecord record;
    const uint8_t outgoing = saveState.partySlots[index];
    if (outgoing != kNoSlot) {
        storeRead(outgoing, record);
        record.hpEncoded = static_cast<uint8_t>(player.creatureHPs[index] + 1);
        if (!storeWrite(outgoing, record)) {
            worldMenu.feedback = kFeedbackSaveNeeded;
            return true;
        }
    }
    // The selected record stays boxed throughout the picker. Its HP was
    // resolved on entry, and the write above touched only the outgoing slot.
    storeRead(slot, record);
    const uint8_t hp = worldMenu.incomingHP;
    storeAssign(index, slot, hp);
    player.party[index].load(record);
    player.creatureHPs[index] = hp;
    // Assignment leaves the visible records in place. Party numbers come
    // directly from the new three-slot mapping when the list is redrawn.
    FxReadCounter::transitionCurrent();
    worldMenu.feedback = kFeedbackNone;
    return true;
}

bool collectionMenuWorldInput(uint8_t edges, bool worldIdle,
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
        } else if (index != 255 && (edges & directions)) {
            const int8_t delta = listDelta(edges);
            const int8_t step = delta > 0 ? 1 : -1;
            seekQuest(index + step, step, delta > 0 ? delta : -delta);
        }
        return true;
    }
    case Page::Sections:
        if (edges & INVENTORY_MENU_B) worldMenu.page = uint8_t(Page::Root);
        else if (worldMenu.rootCursor == kRootBook &&
                 ((edges & INVENTORY_MENU_RIGHT) || (worldMenu.feedback == 2 && (edges & INVENTORY_MENU_A))))
        {
            worldMenu.page = uint8_t(Page::Quests);
            worldMenu.view.cursor = 255;
            seekQuest(0, 1, 0);
        } else if (edges & INVENTORY_MENU_A) {
            if (worldMenu.rootCursor == kRootBook)
                worldMenu.page = uint8_t(Page::Book) + worldMenu.feedback;
            else if (worldMenu.feedback)
                worldMenu.page = uint8_t(Page::Root);
            else {
                worldMenu.page = uint8_t(Page::Closed);
                SaveController::begin(GameState_t::WORLD);
            }
        } else if (edges & INVENTORY_MENU_UP) {
            if (worldMenu.feedback) --worldMenu.feedback;
        } else if ((edges & INVENTORY_MENU_DOWN) && worldMenu.feedback < 1 + (worldMenu.rootCursor == kRootBook))
            ++worldMenu.feedback;
        return true;
    case Page::Status:
    case Page::Book:
    case Page::Lures: {
        const bool party = worldMenu.page == uint8_t(Page::Status);
        uint8_t &depth = worldMenu.slotCursor;
        ListView &view = guides[worldMenu.page - uint8_t(Page::Book)];
        const uint8_t i = view.cursor;
        if (edges & INVENTORY_MENU_B) {
            if (!depth) worldMenu.page = uint8_t(party ? Page::Root : Page::Sections);
            depth = 0;
        } else if (!depth && (edges & directions)) {
            if (!party || !emptyParty()) listViewMove(view, listDelta(edges));
        } else if (party) {
            if ((edges & INVENTORY_MENU_A) && player.party[i].occupied()) {
                if (!depth) depth = 1;
                else if (i && player.creatureHPs[i]) {
                    storeMakeLead(player, i);
                    view.cursor = depth = 0;
                }
            }
        } else if ((depth == 2 || (depth > 2 && worldMenu.feedback)) &&
                   (edges & (INVENTORY_MENU_UP | INVENTORY_MENU_DOWN))) {
            openHabitat(worldMenu.habitat.link[!!(edges & INVENTORY_MENU_DOWN)]);
        } else if (edges & (INVENTORY_MENU_LEFT | INVENTORY_MENU_RIGHT | INVENTORY_MENU_A)) {
            const uint8_t id = i + (worldMenu.feedback ? 128 : 0);
            const uint8_t access = discovery(id);
            if (!depth && access) openHabitat(id);
            if (access == 1) depth = 2;
            else if (access) {
                if (edges & INVENTORY_MENU_LEFT) depth = depth == 1 ? 4 : depth-1;
                else if (depth == 4) depth = (edges & INVENTORY_MENU_A) ? 0 : 1;
                else ++depth;
            }
        }
        return true;
    }
    case CollectionPage::Root:
        if (edges & INVENTORY_MENU_B) {
            worldMenu.page = static_cast<uint8_t>(CollectionPage::Closed);
        } else if (edges & INVENTORY_MENU_RIGHT) {
            audio::setMuted(!audio::isMuted());
        } else if (edges & INVENTORY_MENU_LEFT) {
            regionCue.observe(gameState.playerLocation);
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
        } else if (edges & directions) {
            collectionMenuMove(worldMenu, listDelta(edges));
            worldMenu.feedback = kFeedbackNone;
        } else if (edges & INVENTORY_MENU_A) {
            const uint8_t slot = collectionMenuSelect(worldMenu);
            if (slot != kNoSlot) {
                if (partyNumber(slot)) {
                    worldMenu.feedback = kFeedbackInParty;
                    return true;
                }
                StoreRecord record;
                storeRead(slot, record);
                worldMenu.incomingHP = storeInstanceHP(record);
                FxReadCounter::transitionCurrent();
                const uint8_t empty = partyNumber(kNoSlot);
                worldMenu.slotCursor = empty ? empty-1 : 0;
                worldMenu.feedback = kFeedbackNone;
                worldMenu.page = uint8_t(Page::Party);
            }
        }
        return true;
    case Page::Party: {
        uint8_t &cursor = worldMenu.slotCursor;
        if ((edges & INVENTORY_MENU_B) || edges == INVENTORY_MENU_A) {
            if (edges == INVENTORY_MENU_A && cursor != kCancel) {
                worldMenu.choiceSlot = collectionMenuSelect(worldMenu);
                worldMenu.choiceParty = cursor + 1;
            }
            worldMenu.page = uint8_t(Page::List);
        } else if (cursor >= kRelease) {
            // Cancel is initially selected. Require distinct Up and A edges.
            if (edges == INVENTORY_MENU_UP) cursor = kRelease;
            if (edges & INVENTORY_MENU_DOWN) cursor = kCancel;
        } else if (edges == INVENTORY_MENU_RIGHT) {
            const uint8_t row = worldMenu.view.cursor - worldMenu.view.windowStart;
            if (!isQuestCompanion(worldMenu.rowId[row])) cursor = kCancel;
        } else if (edges & INVENTORY_MENU_UP) {
            if (cursor) --cursor;
        } else if (edges & INVENTORY_MENU_DOWN) {
            if (cursor < kPartySlots - 1) ++cursor;
        }
        return true;
    }
    }
    return true;
}

void collectionMenuWorldDraw(const item::Inventory &inv) {
    if (worldMenu.page == static_cast<uint8_t>(CollectionPage::Bag))
        inventoryMenuWorldDraw(inv);
    else
        drawCollectionMenu(worldMenu);
}
