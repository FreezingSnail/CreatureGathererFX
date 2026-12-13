#pragma once

#include <stdint.h>

#include "../ModeState.hpp"
#include "Chunk.hpp"

#define EVENTCOUNT 6

enum class Direction : uint8_t {
    UP,
    RIGHT,
    DOWN,
    LEFT
};

struct ViewOffset {
    int8_t x;
    int8_t y;
    uint8_t mask;
};

// Battle-result global slots (design §5.1 order after the 2048 local chunk
// slots): start 0, deposit 1, wild_win 2, stored 3, refused 4, missed 5,
// defeat 6, trainer_win 7. BattleFlow copies these facts by value before
// exitBattle destroys the battle union; World keeps one pending result
// outside ModeState and dispatches it exactly once at the top of runMap,
// before any input processing.
struct BattleResultFacts {
    uint8_t globalSlot; // Chunk global index, or BATTLE_RESULT_NONE
    uint8_t identity;   // defeated species, or trainer row for a trainer battle
    uint8_t level;      // opponent active level
    uint8_t cue;        // 0 = none, 1 = gather, 2 = guided gather lesson
                        // (packet .13; design §5.2 wild cue operand + guided)
};
constexpr uint8_t BATTLE_RESULT_NONE = 0xFF;
// Global indices in the P06 slot order (plan SS4: start, wild_win,
// defeat, trainer_win, chosen, refused, battle_open, draw_hit,
// draw_miss, draw_full, moved, blocked). Names retained from the
// pre-P06 order until the P05/P11 battle rewiring renames the hooks.
constexpr uint8_t GLOBAL_WILD_WIN = 1;
constexpr uint8_t GLOBAL_STORED = 4;    // chosen
constexpr uint8_t GLOBAL_REFUSED = 5;
constexpr uint8_t GLOBAL_MISSED = 8;    // draw_miss
constexpr uint8_t GLOBAL_DEFEAT = 2;
constexpr uint8_t GLOBAL_TRAINER_WIN = 3;

struct EventRequest;

// Visible first-beta guide. The map NPC at this cell owns the compact Msg
// script; the sprite and collision guard are fixed to the same authored cell.
constexpr uint8_t FIRST_BETA_NPC_X = 16;
constexpr uint8_t FIRST_BETA_NPC_Y = 4;
constexpr uint16_t FIRST_BETA_NPC_TILE =
    static_cast<uint16_t>((static_cast<uint16_t>(FIRST_BETA_NPC_Y) << 8) |
                          FIRST_BETA_NPC_X);

// Stateless world operations use the active WorldTransient storage. Persistent
// coordinates live in GameState, outside ModeState.
class WorldEngine {
  public:
    static void init(WorldTransient &world);
    static void input(WorldTransient &world);
    static void inputFromButtons(WorldTransient &world, uint8_t buttons);
    static void runMap(WorldTransient &world);
    static void moveChar(WorldTransient &world);
    static uint8_t getTile();
    static void encounter();
    static bool moveable(const WorldTransient &world);
    static void interact();
    // Queue one by-value battle result for dispatch at the top of the next
    // world frame, before input; consuming it in the battle frame would let
    // the terminal return edge reach a fresh interaction. BattleFlow queues
    // only after exitBattle reconstructs the world, and only for the
    // globals wired live (refused, defeat in packet .11; wild_win in
    // packet .12); callback-owned battles never queue.
    static void queueBattleResult(const BattleResultFacts &facts);
#ifdef TEST
    // Host proof of the by-value capture: the pending facts, or nullptr once
    // dispatched/consumed.
    static const BattleResultFacts *pendingBattleResultForTest();
    // Packet .13: the latched deposit wild request, or nullptr once it
    // has started the lesson battle (or was abandoned by init()).
    static const EventRequest *pendingWildForTest();
#endif
    // Fire the authored `on start` global exactly once for an ordinary
    // fresh campaign (design §4.2): the shipping setup calls this only
    // after fresh party seeding. Save load, defeat recovery and battle
    // return never call it, so the opening cue cannot replay.
    static void fireStart();

    static void loadMap(WorldTransient &world, uint8_t mapIndex, uint8_t submapIndex);
    static void setPos(WorldTransient &world, uint8_t x, uint8_t y);
    static ViewOffset view(const WorldTransient &world);
    static uint8_t playerFrame(const WorldTransient &world);
    static uint16_t location();
    static void syncFromLocation(WorldTransient &world);
#ifdef TEST
    static void beginMoveForTest(WorldTransient &world, Direction direction);
#endif

  private:
    static void onChunkChange(WorldTransient &world, uint16_t newChunk);
};
