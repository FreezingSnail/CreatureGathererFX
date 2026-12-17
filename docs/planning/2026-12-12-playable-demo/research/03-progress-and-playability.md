# Progress, tutorial and playability

## Success must follow storage

[BattleSession](../../../../src/engine/battle/BattleSession.cpp) can return Gathered after resolving the round. In [BattleFlow](../../../../src/engine/battle/BattleFlow.cpp), commitGathered constructs the captured record while the foe is still resident and discards the boolean returned by [storeAdd](../../../../src/save/Compaction.cpp). A full collection or refused journal write can therefore produce a Gathered battle result without a new creature. The first-capture script needs the **actual add result**. Confirmation text and the saved completion bit must follow a successful write. Preserve the existing HP encoding and duplicate-instance behavior.

```mermaid
stateDiagram-v2
    [*] --> Learning
    Learning --> Learning: Ordinary win grants lure
    Learning --> Ready: Valid deposit
    Ready --> Guided: Suitable opponent enters
    Ready --> Learning: Lure expires
    Guided --> Learning: No capture or store refuses
    Guided --> Complete: Creature added
    Complete --> Complete: Later encounters use normal rules
```

This models the lesson, not extra persisted states. On failure, re-evaluate the actual lure and inventory. A remaining active lure can permit another guided encounter. Never infer success from a battle caption or from a party swap. The diagram allows retry without granting a free replacement or guaranteeing that every attempt wins.

## Progress within one development build

- [SaveFile](../../../../src/save/SaveFile.hpp) v3 is 96 bytes with eight flag bytes. [SaveController](../../../../src/save/SaveController.cpp) copies only the generated array size in each direction. [GameState](../../../../src/GameState.cpp) points into the generated array. The current [array](../../../../src/flags/flag_bit_array.hpp) is one byte and [bindings](../../../../src/flags/flags.hpp) use door 0 and beta completion 1. Six bits remain in this byte. A single completion flag fits without changing the save layout.
- Use generated symbolic bindings for completion and other script state. The same build must restore the correct meaning of each flag. Start fresh across incompatible development builds.
- Capture success updates live state. The normal SAVE action publishes the completion flag together with the collection. Unsaved success followed by reboot must restore the previous checkpoint consistently. Reloading after a completed save should bypass guidance. Exercise existing interrupted publication and journal refusal cases.
- Bag counts and plant state are saved. The active lure ID, charge, picker cursor and battle UI are transient in [LureZone](../../../../src/engine/world/LureZone.cpp). Loading a save made after a deposit can leave the player without the spent lure. Ensure an ordinary win still provides a route back. Never mark a deposit as permanent tutorial completion.

## The first five minutes

The [camera](../../../../src/engine/draw.h) shows x8–15, y3–6 from the fresh start (11,5). The guide, box and plot are all outside it. The existing walkable cell (12,4) would show x9–16, y2–5, including all three and rest. This is an experiment. Check fresh boot, the defeat return, navigation and readability at 128×64 before adoption.

The [reward fixtures](../../../../tools/tests/beta-area_test.mjs) give eligible ordinary foes one tier-2 lure. The [item rules](../../../../src/item/ItemIds.hpp) give this lure 64 steps and 4 progress per successful gather round. The plant gives a tier-1 lure with 32 steps and 2 progress. At [need 9–10](../../../../src/engine/battle/BattleSetup.cpp), that means three or five successful rounds. The first guided opponent must be viable with real post-battle HP. Test injured starters, empty or fainted slots, both lure tiers, low HP promotion and fleeing. The [existing fixture](../../../../tst/fxdatatest/beta_area_test.hpp) forces a level-3 species 9 encounter and five gathers costing 35 of 39 lead HP. It demonstrates one configuration. It cannot guarantee the same result across parties.

The [world dialog](../../../../src/engine/menu/DialogMenu.cpp) has two lines of 18 glyphs with fixed wrapping. The [queue](../../../../src/engine/menu/DialogQueue.cpp) holds six entries and refuses overflow. Check line endings and maximum visible bytes at authoring time. The battle action page opens on B. Script the cue for B, highlight GATHER and explain progress and repetition through the existing combat UI. Distinguish a failed attempt from failed storage. Verify guidance disappears on the first successful add.

## What the tests still leave open

Measure an unassisted fresh run in the normal main game. Record times to first ordinary win, deposit, actual capture, party swap, use of that instance in combat, full-health boss victory, ending and manual save/reload. Note the first point where help was needed. Target capture by five minutes and total time of 15–20 minutes. Evolution is optional. The older [recovery brief](../../../playable-demo-plan.md) proposed a shorter total time. The [confirmed decisions](../idea-honing.md) supersede it.

The [host journey](../../../../tst/beta_area_flow_test.hpp) controls random outcomes and heals between training fights. The device proof advances growth directly, forces an encounter and weakens the boss. Keep these fast regressions and add a normal, independent playthrough as evidence. No human pacing or visual acceptance was measured in this research.
