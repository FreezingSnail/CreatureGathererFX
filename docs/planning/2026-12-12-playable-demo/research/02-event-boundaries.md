# First-area event ownership and mode transitions

## Current path and memory constraint

[WorldEngine::runMap and interact](../../../../src/engine/world/World.cpp) handle menus, movement, direct tile interactions and script invocation. Script execution reads the **player's** chunk. The player standing at (15,4) faces a guide in the next chunk, but reads slot 33. At (16,3) the player reads empty slot 2. The guide is in slot 34. Approaches from (17,4) and (16,5) read slot 34. Its Msg lacks a facing condition, so unrelated A presses in that chunk can also show the guide. The current [device case](../../../../tst/fxdatatest/scripts_test.hpp) uses (16,5). A target filter alone leaves the cross-boundary case unsolved.

[WorldTransient](../../../../src/engine/ModeState.hpp) overlays the 128-byte script slot and movement state. [ModeState](../../../../src/engine/ModeState.cpp) replaces that entire world object with the battle, then reconstructs the world on return. The VM holds borrowed pointers. An opcode that starts a battle immediately and returns into the existing motion restore would write into battle storage. No script buffer, pointer, session reference or old UI reference can span this boundary.

## Candidate event flow for design

```mermaid
sequenceDiagram
  participant W as World
  participant S as Authored handler
  participant B as Battle
  participant P as Player and store
  W->>S: Dispatch a matching event at a transition
  S-->>W: Return requested action and small values
  W->>W: Finish VM and restore movement
  W->>B: Start battle and consume input edge
  B->>B: Apply normal rules and show selected cues
  opt Gathered
    B->>P: Try to add captured creature
    P-->>B: Stored or refused
  end
  B->>B: Copy only required result facts
  B->>W: Reconstruct world once
  W->>S: Dispatch result before fresh input
  S->>P: Apply eligible effects and flags
  S-->>W: Show next cue
```

Prefer independent, short handlers at state transitions. A suspended instruction pointer would require stable script identity, a resume offset, cancellation and replay rules. Fresh dispatch is a smaller candidate. The diagram describes a design direction. No such result dispatcher exists today.

| Authored decision | Current site to migrate | Reusable native responsibility |
| --- | --- | --- |
| Guide, directed dialogue, standing doors | [World.cpp](../../../../src/engine/world/World.cpp), [map](../../../../maps/world_map.json) and [chunk addressing](../../../../src/engine/world/Chunk.hpp) | Deliver current and faced tile separately. Resolve one matching action per fresh press. Preserve standing TpIf on both doors and local crossing. |
| Rest, defeat destination and boss challenge | REST_TILE, START_X/Y, BOSS_TILE and BOSS_TRAINER_ID in World.cpp | Heal occupied party, reposition safely, start a trainer by validated ID. Lose and Draw recover before input. |
| Plot stage responses, harvest, box and successful deposit | World.cpp, [LureZone](../../../../src/engine/world/LureZone.cpp) | Grow plants, check capacity, spend the chosen item once, cache the table and charge. Picker cancel and empty inventory must not trigger guidance. |
| Ordinary win, lure type, heal drops, XP eligibility | [BattleFlow::finishBattle](../../../../src/engine/battle/BattleFlow.cpp) and [area data](../../../../data/beta-area.toml) | Supply result facts, typed table lookup, inventory mutation and journaled XP application. Preserve foe level and species before battle storage goes away. |
| First gatherable foe and instructional steps | [StepEvent](../../../../src/engine/world/StepEvent.cpp), [BattleMenu](../../../../src/engine/battle/BattleMenu.cpp) and [BattleScene](../../../../src/engine/battle/BattleScene.cpp) | Apply an authored opponent choice and cue IDs. Render cues at appropriate input states. Keep combat resolution native. |
| First successful capture, retry, completion and ending | [BattleFlow](../../../../src/engine/battle/BattleFlow.cpp), World.cpp | Report actual storage success, trainer identity and outcome. Author victory effects once and show the ending immediately. |
| Party guidance and manual SAVE prompt | [CollectionMenu](../../../../src/engine/menu/CollectionMenu.cpp), [SaveController](../../../../src/save/SaveController.cpp) | Preserve exact HP, stable slot assignment and player-initiated checkpoint publication. |

**Data access.** The [encounter cache](../../../../src/engine/world/Encounter.hpp) keeps ordinary steps RAM-only. Use the deposit or encounter transition to select an authored override. Fetch no extra script metadata on idle frames or ordinary steps. The default lure decays before the roll. If the first opponent must be guaranteed, merely biasing an existing random table cannot guarantee the player sees it before expiry.

**Input and UI.** The [sketch](../../../../CreatureGathererFX.ino) draws the popup queue only in WORLD. BattleFlow clears it. A world Msg cannot teach the B page inside combat. Candidate approaches include transition-selected battle cues with script-authored text or a tiny preselected cue sequence. Measure the memory cost. Consume a fresh edge once, including opening, dismissing, returning from a menu and restarting after defeat.

**Risk to avoid.** A command that calls the whole previous beta-specific C++ sequence would preserve hardcoding. Demonstrate script ownership by editing an actual event condition, opponent or message and changing the outcome through generation alone, without changing firmware source.
