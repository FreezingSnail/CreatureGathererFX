# Playable demo plan

Proposal for 2026-12-12, reviewed against FX `fdd59c7` and Tools `67b2036`, including local changes in both repos. Beads remains the work queue.

**Keep the repos separate through the demo. Make the next milestone a stranger gathering a creature, using it, and finding it still there after a restart.** Finish the existing area with a readable boss encounter and an unmistakable ending. Keep the ordinary game as the demo build.

## Where the project stands

The first-area implementation epic `jp8.11` closed on November 16. The [integration report](../output.md) later recorded 36 passing Ardens suites, 25,818 B flash, 1,863 B static RAM and 301 B painted menu headroom. I checked the local report for run `20261118T005541Z-27429`. Its cart hash starts with `8dc8bdf1`, while the current cart starts with `3ebec3a3`. Local Shellstone edits changed the map and scripts. Treat the earlier run as historical evidence.

The [device test](../tst/fxdatatest/beta_area_test.hpp) advances growth with direct ticks, forces the encounter, places the player beside the boss and sets its HP to one. The [host test](../tst/beta_area_flow_test.hpp) controls encounters and heals between XP fights. Keep these regressions. They leave discovery, natural pacing, boss difficulty and whether the player understands saving open.

## What a new player sees

The [fresh start](../CreatureGathererFX.ino) is (11,5). The [camera](../src/engine/draw.h) shows eight by four tiles, with the player in column four, row three. This diagram uses the current packed map and [landmarks](../data/beta-area.toml). Letters annotate mechanics for the designer. They are absent on screen.

```text
       x  8      15 16
 y 2      #B....P. .
          +--------+
   3      |#.......|.       B  lure box       P  plot
   4      |#.R.....|G       R  rest           G  guide
   5      |#..@....|.       @  fresh start    .  encounter ground
   6      |#.......|.       #  blocked
          +--------+
```

- **The first instruction is out of view.** The guide, plot and box all miss the initial frame. Rest (10,4) uses the same GID 275 as the start. The boss (21,9) has its own tile, GID 631. Both require facing the tile and pressing A. Test whether players recognize them before commissioning art.
- **A visible guide can still be silent.** [World.cpp](../src/engine/world/World.cpp) reads the player's script chunk. From the west (15,4) this selects chunk 33, which holds a door. From the north (16,3) it selects empty chunk 2. The guide at (16,4) lives in chunk 34. The compact [Msg handler](../src/vm/ScriptVM.cpp) queues text without checking the faced tile. The [device test](../tst/fxdatatest/scripts_test.hpp) approaches from (16,5), inside 34. This is a code and packed-data finding. Reproduce it with ordinary controls, then cover all four sides and an unrelated A press. Preserve the door.
- **The fastest introduction already exists.** The guide says “Plant a lure. The pocket answers.” A planted plot needs two growth ticks, up to 256 steps at shipping speed. Nearly every walkable tile rolls for encounters at about 10% per step. An [ordinary wild win](../src/engine/battle/BattleFlow.cpp) already awards a tier-2 lure. It takes three successful gathers instead of five with the harvest lure. Teach the win route first. Keep gardening as a renewable option and verify it separately.

## Proposed sequence

| Checkpoint | Change or experiment | Evidence to move on |
| --- | --- | --- |
| Baseline | Use a clean FX checkout at local `fdd59c7` as the one-area control. Preserve the dirty map, generated fixtures, editor work and art studies together outside this control. Run one fresh game with ordinary random encounters. | Record build identity, time to first battle, lure, deposit, capture, first stall and boss result. If a step fails, keep that failure as the baseline. |
| First minute | Try starting at the existing walkable tile (12,4). The camera then covers x9–16 and y2–5, showing the plot, box, guide and rest together. Fix guide targeting and trial “Win a lure. Put it in the box.” | A new player finds the objective. A works from each valid side. No stray dialogue. Check the opening frame at 128×64. Keep the area contract, fresh boot, defeat return and route tests aligned. |
| First catch | Make the earned lure obvious after a win. Show where to deposit it and how to reach GATHER via B. Use the existing picker, action page and progress bar. Test loss, expired lure and a second attempt. | Player earns a lure, deposits it, gathers, finds the new creature in the collection, swaps it into the party and uses it in a duel. |
| Payoff | Clarify rest and the boss approach if players miss them. Show the ending on victory. Today the flag is set on victory and the ending text requires interacting again. Point to SAVE. | From a normal start, defeat and retry work, a full-health boss is beatable, and manual SAVE then restart preserves capture, party, HP and completion. Verify level-8 evolution in a separate longer run. |

**Proposed playtest targets** are first catch within five minutes and a complete run within fifteen. Start with three first-time players using fresh saves. Give only the controls. Record elapsed times, attempts, prompts needed and where each player hesitated. Aim for two of three to meet both targets unaided, with no lost saves. These are small-sample design signals. The existing 13–31 ordinary wins to first evolution make it a poor mandatory demo step. Measure before changing XP, plant speed, encounters or damage.

## A tighter development loop

One FX demo milestone, one active player-facing change, one person responsible for the playable build. Start each change with a specific failed player action. End it with the same action replayed on the updated cart. A Tools change earns priority only when it blocks that action. Keep the current Shellstone crossing (`jp8.12.2.1`) and Tools world-authoring experiment (`xty.2`) intact for later. Hold new areas, roster expansion, WFC work, music, alternate art pipelines and general refactors outside this milestone.

**First working session.** Spend the first 30 minutes getting a baseline and reproducing the guide issue. Use the rest of the session on guide targeting and the opening frame. Hand off a runnable candidate and a brief before/after observation. Repeat that cycle for the first catch, then the ending. If the first catch still needs coaching, spend the next session on the first missed cue.

| Repository | Decision and reason |
| --- | --- |
| CreatureGathererFX | Owns the playable result, content, Make targets, test evidence and demo decisions. Use [cgfx-project.json](../cgfx-project.json) as the editor entry point. |
| CreatureGathererTools | Retain the Rust compiler, packer and desktop editor together. FX CI already consumes a [checksum-pinned release](../tools/toolchain.lock). Ordinary game edits can ship without rebuilding Tauri or publishing a tool. |

The local Tools tag `v0.3.0` is two workflow-only commits ahead of local Tools HEAD. Tools issue `23k.3` and the [roadmap](game-design-spec/13-roadmap.md) still describe release work that FX `jp8.11.29` and `jp8.11.16` record as complete. Reconcile that evidence before scheduling another release. Track a cross-repo blocker once in FX and link the specific Tools change. Revisit combining FX and Tools after the demo if repeated changes require coordinated compiler and firmware edits and measured handoff delays exceed the cost of maintaining the release boundary.

## Reproduce and hand off

The default installed compiler here reports `0.3.0+g55501d10`. The manifest expects `0.3.0+gfe328be2`. The following local check passed using the cached macOS arm64 release. The cache is disposable. On another machine use the [locked release procedure](release-checklist.md). Keep the selected release first on PATH for the session. The editor installer replaces the installed CLI too.

```sh
# From the current FX root, before changing to an isolated demo checkout
pin="$PWD/build/rhs7-lane/tools/release-v0.3.0-bin"
. ./tools/toolchain.lock
printf '%s  %s\n' "$SHA256_CGFX_TOOLS_MACOS_ARM64" "$pin/cgfx-tools" | shasum -a 256 -c - &&
  export PATH="$pin:$PATH"
export ARDENS="$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"
make doctor && make verify-generated
```

In the selected demo checkout run `make gen && make run ARDENS="$ARDENS"`. Use a disposable fresh save, retain it for reload, and keep personal saves separate. Reserve `make dev` for iteration because it shortens growth to eight steps per tick.

Use [focused checks](dev-flow.md) while iterating. Run `make test-beta-area` for native content validation (no Node), `make test` for gameplay, `make testvm` for script changes and the affected Ardens suites such as `test_scripts`, `test_world_player` and `test_beta_area`. Include `test_stack` for call-depth or RAM changes. At the candidate boundary run `make final-gate ARDENS="$ARDENS"` and `make suite-report` on the same build. Retain the exact revision, tool identity, cart hash, matched firmware and data, blank save, launch instructions, gate report and unassisted playtest results together.
