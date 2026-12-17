# Scripted lure stations · CreatureGathererFX-85t8

## Overview

Make a return visit feel like discovering wildlife. Keep the first creature immediately available from the guide's gift. Later, a lure attracts visitors as the player explores. New art signals the visit before the player presses A. The player can leave the visitors undisturbed or bring one home.

The following is a proposed implementation contract for the first experiment. Record measured revisions in the epic and affected tasks before downstream implementation. The approved direction and proposed tuning are separated in [idea honing](../idea-honing.md).

## Detailed requirements

- Keep the empty start, gift, immediate three starters and automatic lead assignment. Keep GATHER, wild rolls, plant, trainer, collection and explicit SAVE rules. Regular recruits enter COLLECTION.
- At an empty station show compatible lures and counts. A confirms placement. Skip row selection with only one valid type but show its name and the placement action. B cancels. Teach the player to explore and return when a visitor appears. With no compatible lure, explain GATHER and leave the bag unchanged.
- Reserve one unit from the selected stack. Keep it in the saved total until a successful choice. Show its held status and subtract it from spendable counts everywhere, including any future fishing path. New pickups still respect the total stack cap. Withdrawal releases the hold without adding an item.
- Proposed single active station across up to eight authored sites. A second site directs the player back to the active site without replacing it. A visit never expires. At any active stage allow explicit withdrawal with confirmation. B alone always preserves an existing visit.
- Use completed manual steps, including the step that starts a battle. Start at zero, show tracks after six steps and a visitor after twelve. Blocked movement, scripted walks, warps, idling, dialogue, opening menus and combat do not advance the clock. Preserve the visit through chunk changes, defeats, map reload and SAVE. Do not bias the encounter roll.
- Ready stations reveal the same three species each time. A skips the animation to the choice list. Consume that input and require a fresh press to select. Up/down highlights a creature, A selects, a separate confirmation recruits. B backs out. An explicit withdraw action remains accessible from the ready view. No rerolls on cancel, refusal or reload.
- Fit the approved 128×64 monochrome style at 16×16 world scale. Preserve the box's non-walkable face interaction, nearby NPCs and encounter properties. Keep normal player contrast in dark caves.

## Architecture overview

```mermaid
flowchart TD
  Editor[Native project editor] --> Config[Area station rows and map face scripts]
  Config --> Compiler[Tools validator and compiler]
  Compiler --> FX[Packed FX scripts, offers and art]
  FX --> VM[VM guard and terminal request]
  VM --> World[World interaction]
  Steps[Manual steps] --> State[Persistent visit]
  State <--> Save[Explicit save]
  State --> VM
  State --> Draw[World stage sprite]
  World --> Picker[Lure picker]
  Picker --> State
  World --> Scene[Reveal and choice]
  Scene --> Commit[Box commit]
  Commit --> State
  Commit --> Hooks[Chosen or refused]
```

## Components and interfaces

**Authoring.** In the native project add station rows to the selected area TOML. Each has a stable id 0–7, face coordinate, habitat key, two step thresholds, a four-frame base, reveal style and supported lure groups referencing ordered triples. Require 1 ≤ tracks < ready ≤ 255. Validate distinct allowed species, display widths, frame bounds, non-void accessible face placement, supported groups, matching face scripts, unique IDs and coordinates. Keep the existing starter triple and regular level. Use the first town's four current offer groups and a second test habitat whose same lure attracts a different plausible trio. No new playable region is needed.

**Scripting.** Proposed syntax below. The guard checks a station phase. A terminal request opens placement, checks progress or reveals visitors according to that phase. Use the same request for status and withdrawal. Compile only local face handlers. Reject global, battle, ambiguous or misbound uses. The request returns immediately. World owns the interactive sequence and outcome.

```text
on face;
if !flag_gift say {See the guide|to the east};
if !flag_gift stop;
if !flag_started picker starter;
if station 0 busy say {Another box|holds your lure};
if station 0 busy stop;
station 0;
```

In the example the busy branch exits after dialogue. The active box itself always opens the station controls. Its status page can show “Fresh tracks!” alongside withdrawal. Keep dismissal and selection on separate button edges. Where multiple sites exist, use the station request’s own busy view to name the active site.

Provisional encoding after the planned Field, Shop and Arena range is `Station=27,id` and `IfStation=28,id,phase`. Phase values 0 empty, 1 baited, 2 tracks, 3 ready, 4 busy elsewhere. Prove sparse assignments in Tools and consumers or settle a coordinated allocation in LS1. Existing bytes, 128-byte script slots and 12 global hooks stay stable. Preserve old picker commands. Authoring selects the reveal via the station definition. Reuse the existing chosen/refused hooks only after a commit attempt.

**Rendering.** Bind sprite selection to the authored object at its coordinates. Cache active thresholds and frame identity on transitions. Read no FX metadata per frame or per step. Reuse the world overlay and the existing offer cache. Show four distinct frames from empty through a peeking visitor. On interaction, briefly rustle, show each candidate in order using its existing front art, then present all three names. Reuse a single 48×48 preview area, with a short name or index beside it. Default to about one second total at 52 fps, skippable. Check clipping with the longest names. Provide a brief joining cue on success.

## Data models

```mermaid
stateDiagram-v2
  [*] --> Empty
  Empty --> Baited: reserve one lure
  Baited --> Tracks: 6 steps
  Tracks --> Ready: 12 steps total
  Ready --> Ready: back out or store refusal
  Ready --> Empty: successful recruit
  Baited --> Empty: withdraw
  Tracks --> Empty: withdraw
  Ready --> Empty: withdraw
```

Proposed v3 encoding keeps the 64-byte snapshot. Reserve the last two bytes of the saved flags range, offsets 8 and 9. Offset 8 holds `(station_id << 5) | (lure_id + 1)` for lure IDs 0–23. Offset 9 holds elapsed steps saturated at ready. Both zero means idle. Reject invalid codes, unknown sites, unsupported groups, a hold with no matching inventory or inconsistent progress in authoring and host checks. Limit generated story flags to bits 0–47 for this profile and prove no aliases. Explicitly copy and restore the two bytes beside generated flags. Rebuild cached state on load. Former all-zero bytes mean idle. Preserve all other wire offsets, byte 63, plant slots, journal and version. Measure this before adoption.

Use the same generated station/group mapping for preview and commit. Revalidate station, ready phase, reserved lure, choice and offered species before the existing store transaction. Clear the visit only on success or explicit withdrawal. The combination of stable authored triples and saved identity needs no stored RNG seed.

## Error handling

For full collection or journal, keep the visit ready and the reserved lure intact. Explain how to free space or SAVE. Retry must add exactly one record. Reject stale identity without spending. Never save an animation or a transient menu pointer. Resume from the last completed checkpoint on interrupted writes. Keep unrelated flags, inventory, party HP and plant growth intact.

## Testing strategy

Write failing fixtures alongside each increment. Cover timing boundaries, stack limits, early exit, duplicate inputs, two sites, blocked movement, interrupted saves, starter and regular acquisition. Check negative compiler fixtures and packed bytes, native editor round trips and on-device frames. Compare current and candidate flash, static RAM and painted stack using one serial build lane. See [plan](../implementation/plan.md) for per-step demonstrations and integration commands.

## Appendices

**Technology choices.** Use CreatureGathererTools, its Store, the existing VM, FX assets and the current save transaction. Keep scene timing in firmware and select the scene from authored data.

**Research findings.** [Source review](../research/findings.md) covers the plant clock, transient zone state, save bytes and proposed opcode overlap.

**Alternative approaches.** A shared plant tick can make a short visit take hundreds of steps. A real-time timer rewards idling. A dedicated general animation language would need extra playback state. The first experiment uses a short manual-step counter and one reusable reveal. Multiple simultaneous locations would require another storage and pacing decision.
