#pragma once
#include "../creature/Creature.hpp"
#include "../lib/Move.hpp"
#include "../lib/MoveIds.hpp"
// #include "../external/Font4x6.h"
#include "../common.hpp"
#include "../lib/Text.hpp"
#include "../globals.hpp"
#include "../lib/ReadData.hpp"
#include "PpGlyph.hpp"
#include "menu/PackedMoveInfo.hpp"
#include "menu/InventoryMenu.hpp"
#include "menu/CollectionMenu.hpp"
#include "../lib/FxRead.hpp"
#include "world/Chunk.hpp"
#include "world/TilePropertyWindow.hpp"
#include "world/World.hpp"
#include "battle/BattleSession.hpp"
#include "battle/BattleView.hpp"
#include "battle/BattleLayout.hpp"

#include <ArduboyFX.h>
#include <stdint.h>

[[gnu::naked, gnu::noinline]]
static void fx_read_data_bytes_raw(uint24_t addr, void *dst, size_t num) {
    // addr: r22,r23,r24
    // dst:  r20,r21
    // num:  r18,r19
    asm volatile(R"ASM(
            cbi   %[fxport], %[fxbit]
            ldi   r25, %[sfc_read]
            out   %[spdr], r25
            in    r25, %[sreg]          ;  1
            lds   r0, %[page]+0         ;  2
            add   r23, r0               ;  1
            lds   r0, %[page]+1         ;  2
            adc   r24, r0               ;  1
            rcall L%=_delay_10          ; 10
            out   %[spdr], r24
            rcall L%=_delay_17          ; 17
            out   %[spdr], r23
            rcall L%=_delay_17          ; 17
            out   %[spdr], r22
            rcall L%=_delay_16          ; 16
            out   %[spdr], r1

            ; skip straight to final read if num == 1
            movw  r26, r20              ;  1
            subi  r18, 1                ;  1
            sbci  r19, 0                ;  1
            rjmp .+0                    ;  2
            breq  2f                    ;  1 (2)
            rjmp .+0                    ;  2

            ; intermediate reads
        1:  rcall L%=_delay_7           ;  7
            cli                         ;  1
            out   %[spdr], r1           ;  1
            in    r0, %[spdr]           ;  1
            out   %[sreg], r25          ;  1
            st    X+, r0                ;  2
            subi  r18, 1                ;  1
            sbci  r19, 0                ;  1
            brne  1b                    ;  2 (1)

            ; final read
        2:  rcall L%=_delay_9           ;  9
            in    r0, %[spdr]
            st    X, r0
            sbi   %[fxport], %[fxbit]
            in    r0, %[spsr]
            ret

        L%=_delay_17:
            nop
        L%=_delay_16:
            rjmp .+0
        L%=_delay_14:
            lpm
        L%=_delay_11:
            nop
        L%=_delay_10:
            nop
        L%=_delay_9:
            rjmp .+0
        L%=_delay_7:
            ret       ; rcall is 3, ret is 4 cycles
        )ASM"
                 :
                 : [page] ""(&FX::programDataPage), [sfc_read] "I"(SFC_READ), [spdr] "I"(_SFR_IO_ADDR(SPDR)), [spsr] "I"(_SFR_IO_ADDR(SPSR)), [sreg] "I"(_SFR_IO_ADDR(SREG)),
                   [fxport] "I"(_SFR_IO_ADDR(FX_PORT)), [fxbit] "I"(FX_BIT));
}

static void fx_read_data_bytes(uint24_t addr, void *dst, size_t num) {
    FxReadCounter::record();
    fx_read_data_bytes_raw(addr, dst, num);
}

// TODO: Refactor to only 1 func call
static void printType(Type t, uint8_t x, uint8_t y) {
    switch (t) {
    case Type::SPIRIT:
        drawText(x, y, spirit, 35, FRAME(0));
        break;
    case Type::WATER:
        drawText(x, y, water, 30, FRAME(0));
        break;
    case Type::WIND:
        drawText(x, y, wind, 25, FRAME(0));
        break;
    case Type::EARTH:
        drawText(x, y, earth, 30, FRAME(0));
        break;
    case Type::FIRE:
        drawText(x, y, fire, 25, FRAME(0));
        break;
    case Type::LIGHTNING:
        drawText(x, y, lightning, 50, FRAME(0));
        break;
    case Type::PLANT:
        drawText(x, y, plant, 30, FRAME(0));
        break;
    case Type::ELDER:
        drawText(x, y, elder, 30, FRAME(0));
        break;
    case Type::STATUS:
        drawText(x, y, status, 35, FRAME(0));
        break;
    }
}

static void drawInfoRec(uint8_t x, uint8_t y) {
    Blit::fillRect(x - 3, y - 3, 60, 30, BLACK);
    // Arduboy2::drawRect(x - 2, y - 2, 58, 28, BLACK);
}

static uint16_t packedMoveInfo(const uint8_t *packed, uint8_t slot) {
    return PackedMoveInfo::read(packed, slot);
}

static void printMoveInfoValues(uint8_t type, bool isPhysical,
                                uint8_t movePower, uint8_t x, uint8_t y) {
    drawInfoRec(x, y);
    printType(Type(type), x, y);
    if (isPhysical) {
        drawText(x, y + 8, physical, 25, FRAME(0));
    } else {
        drawText(x, y + 8, special, 25, FRAME(0));
    }
    drawText(x, y + 16, power, 35, FRAME(0));
    drawStatNumbers(x + 33, y + 17, movePower);
}

static void printMoveInfo(uint8_t index, uint8_t x, uint8_t y, Move m) {
    if (!validMoveId(index)) {
        return;
    }
    printMoveInfoValues(m.getMoveType(), m.isPhysical(), m.getMovePower(), x, y);
}

static void printPackedMoveInfo(uint8_t moveId, uint8_t slot, uint8_t x,
                                uint8_t y, const uint8_t *packed) {
    if (!validMoveId(moveId) || slot >= 4) {
        return;
    }
    const uint16_t info = packedMoveInfo(packed, slot);
    printMoveInfoValues(static_cast<uint8_t>((info >> 6) & 0x0f),
                        (info & 1u) != 0,
                        static_cast<uint8_t>((info >> 1) & 0x1f), x, y);
}

static void printBattleMenu(int8_t index) {
}

static void printCursor(int8_t index) {
    switch (index) {
    case 0:
        FX::setCursor(0, 46);
        break;
    case 1:
        FX::setCursor(58, 46);
        break;
    case 2:
        FX::setCursor(0, 54);
        break;
    case 3:
        FX::setCursor(58, 54);
        break;
    }
    // FX::setFont(arduboyFont, dbmReverse);
    //  FX::drawChar('*');
    // FX::setFont(font4x6, dbmNormal);
}

static void printMoveMenu(int8_t index, const battle::MoveSnapshot &moves,
                          const uint24_t *nameAddresses,
                          const uint8_t *moveInfo) {
    if (nameAddresses == nullptr || moveInfo == nullptr) {
        return;
    }

    uint8_t selected = index < 0 ? 0 : static_cast<uint8_t>(index);
    if (selected >= 4) {
        selected = 3;
    }
    uint8_t color[4] = {1, 1, 1, 1};
    if (validMoveId(moves.moveIds[selected])) {
        color[selected] = 0;
    }
    for (uint8_t slot = 0; slot < 4; ++slot) {
        const uint8_t moveId = moves.moveIds[slot];
        if (!validMoveId(moveId)) continue;
        const bool rightColumn = (slot & 1u) != 0;
        const uint8_t nameX = rightColumn ? 68 : 4;
        const uint8_t nameY = slot < 2 ? 48 : 56;
        if (slot == selected)
            Blit::fillRect(rightColumn ? 64 : 0, nameY, 64, 8, BLACK);
        // The width is also the packed color-frame stride. Every name fits
        // its 63-pixel column; PP belongs in the selected-move panel above.
        const uint8_t nameWidth = readMoveNameWidth(moveId);
        drawText(nameX, nameY, nameAddresses[slot], nameWidth,
                 FRAME(color[slot]));
    }
    Blit::fillRect(48, 0, 32, 48, BLACK);
    if (validMoveId(moves.moveIds[selected])) {
        const uint16_t info = packedMoveInfo(moveInfo, selected);
        const uint8_t type = (info >> 6) & 0x0f;
        if (type <= static_cast<uint8_t>(Type::STATUS)) {
            const char *codes = PSTR("SPWAWIEAFILIPLELST");
            drawGlyph(50, 4, pgm_read_byte(codes + type * 2), Blit::OVERWRITE);
            drawGlyph(56, 4, pgm_read_byte(codes + type * 2 + 1), Blit::OVERWRITE);
        }
        drawGlyph(70, 4, (info & 1u) ? 'P' : 'S', Blit::OVERWRITE);
        drawStatNumbers(55, 14, (info >> 1) & 0x1f);
        PpGlyph::draw(50, 29, 0b001001111101111);
        PpGlyph::draw(54, 29, 0b001001111101111);
        if (moves.remainingUses[selected] == 255) {
            PpGlyph::draw(66, 30, 0b010111010);
        } else {
            PpGlyph::digit(61, 29, moves.remainingUses[selected]);
            PpGlyph::draw(65, 29, 0b001001010100100);
            PpGlyph::digit(69, 29, (moves.useLimitsPacked >> (selected * 2)) & 3);
        }
    }
}

static void printCreatureMenu(const battle::PartySnapshot &party, uint8_t index,
                              const uint24_t *creatureNames) {
    Blit::fillRect(0, battle_layout::menuY, 128, battle_layout::menuHeight, WHITE);
    Blit::fillRect(0, 0, 128, battle_layout::spriteSize, BLACK);
    if (creatureNames == nullptr || party.count == 0) {
        return;
    }

    const uint8_t count = party.count > 2 ? 2 : party.count;
    const uint8_t selected = index < count ? index : 0;
    for (uint8_t row = 0; row < count; ++row) {
        const uint8_t id = party.choices[row].id;
        drawText(6, static_cast<uint8_t>(49 + row * 7),
                         creatureNames[row], readCreatureNameWidth(id),
                         FRAME(row == selected ? 0 : 1));
    }
}


static uint8_t battleHpBarWidth(uint8_t hp, uint8_t maxHp) {
    if (maxHp == 0) {
        return 0;
    }
    const uint8_t boundedHp = hp > maxHp ? maxHp : hp;
    return static_cast<uint8_t>((static_cast<uint16_t>(boundedHp) * 28) / maxHp);
}

// Both health panels share the same native layout and rendering code.
#ifdef __AVR__
__attribute__((noinline))
#endif
static void drawBattleHP(const battle::ActiveView &creature, uint8_t y) {
    if (menu.menuPointer >= 0 && menu.stack[menu.menuPointer] == BATTLE_MOVE_SELECT) return;
    Blit::fillRect(48, y, 32, 20, BLACK);
    static const uint16_t labels[] PROGMEM = {4815, 31599, 29391, 9389, 31599, 31597};
    const uint8_t labelY = y == 0 ? 2 : y;
    for (uint8_t i = 0; i < 3; ++i)
        PpGlyph::draw(50 + i * 4, labelY, pgm_read_word(labels + (y == 0 ? 0 : 3) + i));
    if (y != 0) {
        const uint8_t slashX = PpGlyph::number(50, y + 7, creature.hp);
        PpGlyph::draw(slashX, y + 7, 0b001001010100100);
        PpGlyph::number(slashX + 4, y + 7, creature.maxHp);
    }
    const uint8_t barY = y == 0 ? 10 : 35;
    Blit::fillRect(49, barY, 30, 3, WHITE);
    Blit::fillRect(50, barY + 1, 28, 1, BLACK);
    Blit::fillRect(50, barY + 1, battleHpBarWidth(creature.hp, creature.maxHp), 1, WHITE);
}

static void drawPlayerHP(const battle::BattleView &view, int8_t = 0, int8_t = 0) {
    drawBattleHP(view.active[static_cast<uint8_t>(battle::Side::Player)], 20);
}

static void drawOpponentHP(const battle::BattleView &view, int8_t = 0, int8_t = 0) {
    drawBattleHP(view.active[static_cast<uint8_t>(battle::Side::Opponent)], 0);
}

static constexpr uint8_t kBattleSpeciesCount = 64;

static void clearBattleSprite(int16_t x, int16_t y) {
    // Creature art is masked, so transparent pixels do not replace pixels
    // left by the outgoing creature when a switch redraws the scene.
    Blit::fillRect(x, y, battle_layout::spriteSize, battle_layout::spriteSize, BLACK);
}

static void drawOpponent(const battle::BattleView &view, int8_t shakeX, int8_t shakeY) {
    const battle::ActiveView &creature = view.active[static_cast<uint8_t>(battle::Side::Opponent)];
    clearBattleSprite(shakeX, shakeY);
    if (creature.id >= kBattleSpeciesCount) {
        return;
    }
    Blit::draw(shakeX, shakeY, 48, 48, battleSprites48 + 4,
               FRAME(creature.id * 2), Blit::PLUSMASK);
}

static void drawPlayer(const battle::BattleView &view, int8_t shakeX, int8_t shakeY) {
    const battle::ActiveView &creature = view.active[static_cast<uint8_t>(battle::Side::Player)];
    clearBattleSprite(battle_layout::playerX + shakeX, shakeY);
    if (creature.id < kBattleSpeciesCount) {
        Blit::draw(80 + shakeX, shakeY, 48, 48, battleSprites48 + 4,
                  FRAME(creature.id * 2 + 1), Blit::PLUSMASK);
    }

}

static void drawScene(const battle::BattleView &view, int8_t shakeX = 0, int8_t shakeY = 0) {
    // The party menu already drew the selected preview; don't replace it with
    // the opposing active creature during the following render phase.
    if (menu.menuPointer >= 0 && menu.stack[menu.menuPointer] == BATTLE_CREATURE_SELECT) return;
    // No battle field art: keep combatants and UI legible on the black canvas.
    drawPlayer(view, shakeX, shakeY);
    drawOpponent(view, shakeX, shakeY);
    drawOpponentHP(view, shakeX, shakeY);
    drawPlayerHP(view, shakeX, shakeY);
}

// The world camera and the player sprite share one anchor. Keeping the tile
// constants in one place prevents the sprite from drifting off the map grid.
constexpr uint8_t PLAYER_VIEW_TILE_X = 3;
constexpr uint8_t PLAYER_VIEW_TILE_Y = 2;
constexpr uint8_t PLAYER_DRAW_X = PLAYER_VIEW_TILE_X * 16;
constexpr uint8_t PLAYER_DRAW_Y = PLAYER_VIEW_TILE_Y * 16;
// Authored first-beta boss NPC cell (data/beta-area.toml [area] boss_x/boss_y).
constexpr uint8_t FIRST_BETA_BOSS_X = 21;
constexpr uint8_t FIRST_BETA_BOSS_Y = 9;
// Authored Shellstone Bay prop cells (data/areas/shellstone-bay.toml [area]
// box_x/box_y and plant_x/plant_y). The production map keeps the shared town
// prop GIDs 545/551, so the second plot/site is resolved by its cell.
constexpr uint8_t SECOND_BETA_BOX_X = 27;
constexpr uint8_t SECOND_BETA_BOX_Y = 10;
constexpr uint8_t SECOND_BETA_PLOT_X = 28;
constexpr uint8_t SECOND_BETA_PLOT_Y = 12;
constexpr uint8_t SECOND_BETA_PLOT_INDEX = 1;
constexpr uint8_t SECOND_BETA_SITE = 1;

static uint8_t drawMapFast(WorldTransient &world) {
    const uint16_t loc = WorldEngine::location();
    const ViewOffset view = WorldEngine::view(world);

    // Convert 1D location to 2D coordinates
    const int16_t playerX = loc & 0xFF;   // X coordinate (0-255)
    const int16_t playerY = loc >> 8;    // Y coordinate (0-255)

    // Calculate the top-left corner of the viewport in world coordinates.
    // The player occupies the same viewport cell the sprite is drawn into.
    const int16_t viewportStartX = playerX - PLAYER_VIEW_TILE_X;
    const int16_t viewportStartY = playerY - PLAYER_VIEW_TILE_Y;

    int8_t xOffset = view.x;
    int8_t yOffset = view.y;
    uint8_t rows = 4;
    int16_t readStartX = viewportStartX;
    int16_t readStartY = viewportStartY;
    if (view.mask != 0) {
        switch (view.mask) {
        case 0b10000000:
            --readStartX;
            xOffset -= 16;
            break;
        case 0b01000000:
            // do nothing
            break;
        case 0b00100000:
            rows = 5;
            --readStartY;
            yOffset -= 16;
            break;
        case 0b00001000:
            rows = 5;
            break;
        }
    }

    TilePropertyWindow propertyWindow(world.propertyWindow);
    propertyWindow.begin(readStartX, readStartY);
    uint8_t rowReads = 0;
    // TODO: need to lock rows to 2 when text is drawn
    for (uint8_t i = 0; i < rows; i++) {
        uint16_t rowbuf[TilePropertyWindow::WINDOW_WIDTH] = {};
        const int16_t mapY = readStartY + i;
        const int16_t firstMapX = readStartX < 0 ? 0 : readStartX;
        const int16_t endMapX = readStartX + TilePropertyWindow::WINDOW_WIDTH > 256
                                    ? 256
                                    : readStartX + TilePropertyWindow::WINDOW_WIDTH;
        if (mapY >= 0 && mapY < 256 && firstMapX < endMapX) {
            const uint8_t firstColumn = static_cast<uint8_t>(firstMapX - readStartX);
            const uint8_t cellCount = static_cast<uint8_t>(endMapX - firstMapX);
            const uint32_t byteOffset =
                (static_cast<uint32_t>(mapY) * 256u + static_cast<uint16_t>(firstMapX)) * 2u;
            const uint24_t address = raw_map_data + byteOffset;
            fx_read_data_bytes(address, rowbuf + firstColumn,
                               static_cast<size_t>(cellCount) * sizeof(uint16_t));
            ++rowReads;
        }
        propertyWindow.writeRow(i, rowbuf);

        const int16_t y = static_cast<int16_t>(i * 16) + yOffset;
        for (uint8_t j = 0; j < TilePropertyWindow::WINDOW_WIDTH; j++) {
            const uint16_t tileId = TileProps::tileId(rowbuf[j]);
            // Out-of-map cells keep the zeroed rowbuf word, so tileId 0
            // already skips them without a separate bounds check.
            if (tileId == 0) continue;
            const int16_t mapX = readStartX + j;
            const int16_t x = static_cast<int16_t>(j * 16) + xOffset;


#ifdef CGFX_LURE_WEDGE
            if (mapX >= 4 && mapX < 16 && mapY < 8) {
                // Artwork only: propertyWindow still receives the authored map words.
                Blit::draw(x, y, 16, 16, lureWorldTiles + 4,
                           FRAME(mapY * 12 + mapX - 4), Blit::OVERWRITE);
            } else
#endif
            uint24_t image = tiles;
            uint16_t frame = static_cast<uint16_t>(tileId - 1);
            if (tileId == 551) {
                image = pocketProps + 4;
                const uint8_t plot =
                    (mapX == SECOND_BETA_PLOT_X && mapY == SECOND_BETA_PLOT_Y)
                        ? SECOND_BETA_PLOT_INDEX
                        : FIRST_BETA_PLOT_INDEX;
                frame = plants.plantStages.getStage(plot);
            } else if (tileId == 545) {
                image = pocketProps + 4;
                const uint8_t site =
                    (mapX == SECOND_BETA_BOX_X && mapY == SECOND_BETA_BOX_Y)
                        ? SECOND_BETA_SITE
                        : 0;
                frame = LureStation::boxFrameForSite(site);
            }
            Blit::draw(x, y, 16, 16, image, FRAME(frame), Blit::OVERWRITE);
            // Masked NPCs draw over their terrain cell, before the player
            // (drawPlayer runs after drawMapFast); Blit clips at the edges.
            const bool npc = mapX == FIRST_BETA_NPC_X && mapY == FIRST_BETA_NPC_Y;
            if (npc || (mapX == FIRST_BETA_BOSS_X && mapY == FIRST_BETA_BOSS_Y)) {
                Blit::draw(x, y, 16, 16, npcSprites + 4, FRAME(npc ? 0 : 1),
                           Blit::PLUSMASK);
            }
        }
    }
    return rowReads;
}

static void drawPlayer(const WorldTransient &world) {
    Blit::draw(PLAYER_DRAW_X, PLAYER_DRAW_Y, 16, 16, worldPlayerSprites + 4,
               FRAME(WorldEngine::playerFrame(world)), Blit::PLUSMASK);
}
