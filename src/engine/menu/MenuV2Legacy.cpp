#include "MenuV2.hpp"
#include "MenuNav.hpp"
#include "../battle/BattleSession.hpp"
#include "../draw.h"
#include "../../common.hpp"
#include "../../globals.hpp"

namespace {
static_assert(LEFT_BUTTON == MENU_NAV_LEFT && RIGHT_BUTTON == MENU_NAV_RIGHT &&
              UP_BUTTON == MENU_NAV_UP && DOWN_BUTTON == MENU_NAV_DOWN &&
              A_BUTTON == MENU_EDGE_A && B_BUTTON == MENU_EDGE_B,
              "menu edge bits must mirror button masks");
uint8_t menuEdgeButtons() {
    return static_cast<uint8_t>(
        arduboy.currentButtonState & ~arduboy.previousButtonState);
}
} // namespace

MenuIntent MenuV2::run(battle::BattleSession &session) {
    return run(session, menuEdgeButtons());
}

void MenuV2::printMenu(const battle::BattleView &view) {
    (void)view;
    if (menuPointer < 0) return;
    if (!drawMenu) {
        Blit::fillRect(0, 48, 128, 16, WHITE);
        return;
    }

    switch (stack[menuPointer]) {
    case BATTLE_OPTIONS:
        Blit::draw(0, 48, 128, 16, battleOptions48 + 4,
                   FRAME(cursorIndex < 0 || cursorIndex > 3 ? 0 : cursorIndex), Blit::OVERWRITE);
        break;

    case BATTLE_MOVE_SELECT:
        Blit::fillRect(0, 48, 128, 16, WHITE);
        printMoveMenu(cursorIndex, moveSnapshot, moveNameAddresses,
                      moveInfoPacked);
        break;

    case BATTLE_CREATURE_SELECT: {
        const battle::PartySnapshot &party = partySnapshot();
        printCreatureMenu(party, cursorIndex, creatureNameAddresses);
        if (party.count != 0) {
            const uint8_t selected =
                cursorIndex < 0 ? 0 : static_cast<uint8_t>(cursorIndex);
            if (selected < party.count && party.choices[selected].id < Creature::SPECIES_COUNT) {
                Blit::draw(0, 0, 48, 48, battleSprites48 + 4,
                           FRAME(party.choices[selected].id * 2), Blit::PLUSMASK);
            }
        }
        break;
    }

    default:
        break;
    }
    printCursor(cursorIndex);
}
