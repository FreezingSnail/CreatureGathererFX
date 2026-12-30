#include "ArenaShipping.hpp"

#if !defined(CGFX_ARENA_DEMO) && \
    (defined(CGFX_ARENA_SHIPPING) || defined(TEST) || defined(FX_READ_COUNTER))

#include "../ModeState.hpp"
#include "../PpGlyph.hpp"
#include "../menu/MenuV2.hpp"
#include "../menu/CollectionMenu.hpp"
#include "../../GameState.hpp"
#include "../../common.hpp"
#include "../../fxdata.h"
#include "../../globals.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/random.hpp"
#include "../../player/Player.hpp"
#include <string.h>

namespace arena {
namespace shipping {
namespace {

// Six species banks precede the five ordinary pages in tower.rs.
enum Phase : uint8_t {
    Draft, Second, Third, Take, Duplicate, Give,
    Finished, Win, OwnWin, Lobby, NeedParty, Off, Fight, OwnFight
};
constexpr uint8_t firstTrainer = 122; // checked by the tower data compiler
uint8_t phase, cursor, streak, rival;
uint8_t ids[6];
uint8_t backup[offsetof(Player, inventory)];
static_assert(sizeof backup == sizeof player.party + sizeof player.creatureHPs,
              "Tower backs up the party and live HP, leaving the bag and coins alone");

void menu(uint8_t page) {
    phase = page;
    cursor = 0;
    gameState.state = GameState_t::ARENA;
}

void start() {
    player.healParty();
    const uint8_t roll = rngNext8();
    rival = streak % 5 == 4 ? 12 + (roll & 3) : roll % 12;
    enterBattle();
    battleSession().beginTrainer(firstTrainer + rival);
    // Only Lobby and OwnWin can begin a floor with the live party.
    phase = phase >= OwnWin ? OwnFight : Fight;
    gameState.state = GameState_t::BATTLE;
}

void rent(uint8_t slot, uint8_t species) {
    player.party[slot].loadSpecies(species, 24);
    FxReadCounter::transitionExact(1);
}

} // namespace

void reset() { phase = Off; }
bool battleActive() { return phase >= Fight; }

void request(uint8_t) {
    memcpy(backup, &player, sizeof backup);
    streak = 0;
    menu(NeedParty - player.canFight()); // Lobby is immediately before NeedParty.
}

void update(uint8_t edges) {
    if (!edges) return;
    if (edges & MENU_EDGE_B) {
        if (phase == Give) {
            phase = Take;
            cursor = rival;
            return;
        }
        if (phase == Take || phase == Duplicate) {
            menu(Win);
            return;
        }
        memcpy(&player, backup, sizeof backup);
        exitBattle();
        gameState.state = GameState_t::WORLD;
        return;
    }
    if (phase == Finished) return;
    if (phase >= Win) {
        if ((edges & RIGHT_BUTTON) && phase != NeedParty) start();
        else if (phase != OwnWin && (edges & MENU_EDGE_A)) {
            if (phase == Win) menu(Take);
            else {
                FxRead::bytes(Tower::deck + 6u * (rngNext8() & 63), ids, 6);
                FxReadCounter::transitionExact(1);
                menu(Draft);
            }
        }
        return;
    }
    if (edges & MENU_EDGE_A) {
        if (phase == Give) {
            rent(cursor, ids[rival]);
            start();
            return;
        }
        const uint8_t id = ids[cursor];
        if (phase >= Take) {
            for (uint8_t i = 0; i < 3; ++i)
                if (player.party[i].id == id) {
                    phase = Duplicate;
                    return;
                }
            rival = cursor; // restore Take focus if Give is canceled
            menu(Give);
            return;
        }
        // Slide the next card under the cursor. A never also scrolls.
        rent(phase, id);
        for (uint8_t i = cursor; i < 5; ++i) ids[i] = ids[i + 1];
        if (cursor == 5 - phase) cursor = 0;
        if (++phase == Take) start();
        return;
    }
    if (phase == Duplicate) phase = Take;
    const uint8_t count = phase < Take ? 6 - phase : 3;
    if (edges & (UP_BUTTON | LEFT_BUTTON)) {
        if (!cursor) cursor = count;
        --cursor;
    } else if (++cursor >= count) cursor = 0;
}

void draw() {
    uint16_t frame = 6 * 128 + phase - Finished;
    uint8_t number = streak;
    if (phase <= Give) {
        const uint8_t id = phase == Give ? player.party[cursor].id : ids[cursor];
        frame = static_cast<uint16_t>(phase) * 128 + id;
        number = cursor + 1;
    }
    drawMenuFrame(Tower::species, frame);
    PpGlyph::number(105, 4, number);
}

void finishBattle(battle::Outcome outcome) {
    if (outcome != battle::Outcome::Win) {
        menu(Finished);
        return;
    }
    // The packer checks that Market's three prize flags are bits 12..14.
    // Keep the rewards themselves in the authored four-byte bout rows.
    if (streak < 3) {
        const uint8_t mask = 16u << streak;
        if (!(gameState.flags[1] & mask)) {
            gameState.flags[1] |= mask;
            player.walletGrant(FxRead::indexed8(ArenaBouts::rows + 1, streak * 4));
            FxReadCounter::transitionExact(1);
        }
    }
    // Market newspaper, pinned to bit 19. Both teams share the headline.
    if (streak == 4) gameState.flags[2] |= 0x08;
    // Floor 255 is a champion and the last score the counter can show.
    if (++streak == 255) {
        menu(Finished);
        return;
    }
    if (phase == Fight) {
        FxRead::bytes(Tower::trades + 3u * rival, ids, 3);
        FxReadCounter::transitionExact(1);
    }
    menu(phase == Fight ? Win : OwnWin);
}

} // namespace shipping
} // namespace arena
#endif
