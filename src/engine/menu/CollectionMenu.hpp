#pragma once

#include <stdint.h>

#include "../../item/Inventory.hpp"
#include "../../lib/ListView.hpp"
#include "../../lib/uint24.h"

void drawMenuFrame(uint24_t base, uint16_t index);
void drawWorldMap();

// Quest and key directories encode absent predicates as 255.
bool storyBit(uint8_t id);

class Player;

// A four-row collection page over the stable 128-slot store: the ListView
// window plus the cached facts for exactly those rows. Occupied slots are
// discovered by one bounded store scan on open/scroll; draw and steady update
// read only this cache. The world menu instance lives in file statics.
// Guide pages reuse view for scrolling and slotCursor for detail depth.
// Swap draws the live party and keeps the incoming list row cached.
struct CollectionMenu {
    ListView view;
    union {
        struct {
            uint8_t rowSlot[4];
            uint8_t rowId[4];
            uint8_t rowLevel[4];
        };
        // Storage and the Compendium never use the row cache together.
        struct {
            uint16_t phase[2];
            uint16_t link[2]; // previous and next site for this entry
            uint16_t tabs[2]; // battle/growth or visitors/sources
        } habitat;
    };
    uint8_t page;
    union { uint8_t rootCursor; uint8_t incomingHP; };
    uint8_t slotCursor;
    uint8_t choiceSlot;
    uint8_t choiceParty;
    uint8_t feedback;
};

// Root: PARTY, BAG, COMPENDIUM, SAVE. A on SAVE closes the menu and starts the
// explicit WORLD checkpoint; a failure stays on the save screen for a fresh
// A retry or B return.
enum class CollectionPage : uint8_t { Closed, Root, Bag, List, Party, Sections, Book, Lures, Status, Quests, Joined, Map, Release };

// A confirmed A press on the party-slot page. slot is the chosen instance's
// stable store slot (255 when nothing was confirmed); partySlot is 1..3 for a swap or 4 to release.
// Reassignment and HP policy belong to jp8.11.9.
struct CollectionChoice {
    uint8_t slot;
    uint8_t partySlot;
};

// Result of consuming a confirmed choice. SaveNeeded is the explicit
// "save first" refusal: the outgoing HP mirror or the assignment could not be
// published, so the live party was left unchanged.
enum class CollectionFeedback : uint8_t { None, InParty, SaveNeeded };

#ifdef __AVR__
static_assert(sizeof(CollectionMenu) == 22, "four cached collection rows");
#endif

void collectionMenuShowJoined(uint8_t species);
void collectionMenuOpenStorage();
void collectionMenuOpen(CollectionMenu &m);
void collectionMenuMove(CollectionMenu &m, int8_t delta);
// Stable store slot of the selected visible row, or 255 while the collection
// is empty. Intents never carry a row number or species id.
uint8_t collectionMenuSelect(const CollectionMenu &m);
void drawCollectionMenu(const CollectionMenu &m);

// --- World root menu and collection page ----------------------------------
// Fresh-edge bits match the world picker's edge encoding (up, down, A, B).
bool collectionMenuWorldInput(uint8_t edges, bool worldIdle, const item::Inventory &inv);
bool collectionMenuWorldOpen();
void collectionMenuWorldDraw(const item::Inventory &inv);
CollectionPage collectionMenuWorldPage();
CollectionChoice collectionMenuWorldChoice();
// Consume a choice confirmed on the party-slot page. Runs only from the WORLD
// update: an assigned instance is blocked in the list before confirmation;
// otherwise the outgoing member's current HP is mirrored to its own record
// first, then the selected record is assigned with its encoded HP, and only
// after the assignment is published is the one live party member rebuilt.
// A refusal leaves the live party/HP untouched and reports SaveNeeded.
bool collectionMenuWorldApplyChoice(Player &player);
CollectionFeedback collectionMenuWorldFeedback();
