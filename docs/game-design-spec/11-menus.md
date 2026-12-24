# 11. Menus, modes and dialogs

| State | Meaning |
|---|---|
| `WORLD` | Overworld update/render; interactions, encounters, rest |
| `BATTLE` | Duel session + compact UI (menu/party/action pages, feedback) |
| `SAVING` | Advance-driven save state machine; renders a blank frame (no status screen) and performs no FX reads while flash is busy |
| `ARENA` | Opt-in arena demo only |

- `ModeState` is a single union (battle/world-transient/arena) so the device keeps one live mode object; entering battle installs the battle RNG and builds a fresh session; exiting re-initializes the world.
- The battle menu is a small page stack (pick row → optional action page → party page) with intents: select move, select party slot, gather, escape, back, wait/pass.
- The world menu lists BAG, COLLECTION, SAVE, COMPENDIUM and LURE BOOK. COLLECTION supports party swaps and release. SAVE publishes a checkpoint.
- Popups/dialogs belong to the full world VM profile only; the compact shipping profile queues no messages by design.
- The 193-byte mode state also hosts the compact battle facts (round, feedback kind, damage, revealed types) that the renderer reads directly.
