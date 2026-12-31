# Map-native trainers and conditional rematches

Planning baseline 2026-12-24 · CreatureGathererFX 82e8628 · CreatureGathererTools 5c2b015 · Epic CreatureGathererFX-biug

## Decision and scope

Use the existing desktop Map tab and the project selected by cgfx-project.json. Keep every placed trainer and all of its encounter stages in maps/world_map.json. A designer should be able to place a captain, gate the battle, give a creature an unusual move, preview story outcomes and test the compiled result without editing another file. Keep global story definitions and species growth in their respective systems.

Development cutover is intentionally breaking. Convert the current authored content once. Delete the old CSV and its project reader, update fixtures and regenerate saves. Renumber rows freely. Require a fresh save after the change and invalidate stale snapshots if their bits change meaning. No old-map loader, save migration, duplicate authoring paths or long-lived conversion utility. Preserve gameplay intentionally via comparison tests. Changes to generated formats are allowed where measured to help.

The scope includes a rematch pilot and a proposed seven-captain rollout after playtesting. Repeatable grinding, rival arcs, new reward types, new AI algorithms and an embedded simulator are separate decisions. The balance pass uses existing JS research tools.

## Ground truth and first technical gate

| Evidence | Consequence |
|---|---|
| 121 data/opponents.csv records. Map scripts point to 97 distinct rows 24–120. Seven captains use 24–30. | Audit 0–23 individually for demo, preset, arena and test references. Keep only referenced non-world content. |
| src/save/SaveFile.hpp and src/engine/world/World.cpp use 16 defeat bytes. Index 128 starts chest bits. 255 is the absent trainer sentinel. | Assign dense world battle rows first. 97 initial fights plus seven rematches use 104 bits, leaving 24. Dialogue consumes no row. Disallow world row 128 even if the opponent table can address it. |
| Story storage is six bytes. src/flags/flags.hpp names 16 flags with holes. script/event.rs reserves ranges including arena and objectives. BattleFlow.cpp reads literal masks for XP. | Generate a real allocation report. Bind symbolic names once. Assert XP masks and other fixed consumers, reject collisions and unallocated names. Avoid spending a flag for each rematch by using its defeat bit. |
| 226 distinct two-line pages in map.scripts using the JS test method. This excludes NPC and other compiler inputs. ScriptVm::runGlobal reads 128 bytes. | Measure the final interned bank, each local slot, queue depth and encoded trainer_win body. Never infer 30 usable pages from that partial count. Check the complete build before accepting dialogue. |
| Last recorded shipping build used 29,532 of 29,696 program bytes, 1,905 static SRAM bytes and 2,095,927 FX data bytes. | Rebuild the control, compare ELF, stack, archive and address limits. Only 164 program bytes remained before reserve. Prefer compile-time dispatch. Require measured room for any VM change. |
| data/areas Market bouts reference 26, 27, 28. duel.toml, arena-demo.toml and battle-presets.toml contain team joins by species. | Rebind references to explicit keys. Prove winning the arena cannot clear a story captain or consume a rematch. Distinguish copied teams from shared progression. |

First experiment on a disposable project copy: assemble the most crowded captain chunk with all guard branches, greeting, victory and rematch. Compare generated guarded commands against a compact FX dispatch table if needed. Existing VM guards apply to single operations. Prove that the handler validator, terminal train rules and dialogue queue can express the selected path. Never assume general conjunctions or multiple train commands work. If lowering cannot express a valid stage, prototype a host-built decision table with short skip offsets and shared terminal actions. Require bounded reads, validator coverage and size evidence before adopting it. If neither fits, file a blocking optimization and update this decision before building dependent features.

## Source contract

Proposed illustrative record inside GameMap.trainers (dialogue lines are shown as strings with game line breaks). Coordinates are zero based. This abbreviated example only shows the gated first encounter. The complete precedence is below.

```json
{
  "key": "shellstone",
  "name": "Shellstone Captain",
  "role": "captain",
  "x": 36, "y": 80,
  "stages": [
    {"key":"cleared","when":{"set":["flag_shellstone_complete"]},"say":"All three crews|made it home."},
    {"key":"locked","when":{"unset":["flag_signal_bell"]},"say":"Three boats lost|in the fog!|Lighthouse cellar!|Ring the bell!"},
    {"key":"first","when":{},"battle":{
      "persona":"random",
      "team":[
        {"creature":"shieldshoe","level":8,"custom":["spirit","earth"]},
        {"creature":"spiresquid","level":10,"custom":["earth"]},
        {"creature":"biggestsquid","level":10,"custom":["water","fire"]}
      ],
      "before":"Shellstone Captain|Show your skill!",
      "win":{"set":["flag_shellstone_complete"],"say":"North to orchards|My crew thanks you"},
      "revisit":"All three crews|made it home."
    }}
  ]
}
```

Use this as a schema sketch. Resolve actual AI and overrides from packed data. Where a cleared branch and a battle revisit share a line, reference a single message in the editor model and intern once. Use one owner per interaction. Reject overlapping face scripts or NPCs. Preserve unrelated stand scripts, markers, tiles, NPCs and global operations. Reusable team definitions for surviving unplaced encounters live in a separate keyed team library within the project, with no dummy map coordinates.

- Trainer key plus stage key identifies a battle across edits. Keep display names independent. Sort keys deterministically for dense packing. Return row-to-key mapping to diagnostics, research, tests and fixtures. Make deletion or renaming reference-aware.
- A stage has exactly one body, dialogue or battle. All listed set and unset predicates must hold. First matching stage wins. Require a fallback. A selected defeated battle shows its revisit text and stops. It never falls through into a weaker fight. Optional win text is immediate, separate from repeat interaction. Keep ordinary trainers' current silence immediately after victory.
- Only victory commits the selected row's defeat bit and declared flag sets. Copy encounter identity before the battle union is reused. Commit once before returning control. A loss, inability to fight or interrupted greeting leaves progress unchanged. A win cannot auto-start the next stage. No repeatable reset in this pass.
- For Shellstone, prioritize the rematch when all seven captain completion flags are set, then the cleared reply, missing Bell hint and first fight. After the rematch show its own revisit. A compiler-derived all-cleared predicate may be shared. Verify equivalent truth tables before replacing it with a single final flag. Trail has two prerequisite hints whose relative order matters.
- One to three occupied slots, exactly three for captains. Check campaign level bounds against growth data. Omit custom for Natural. Resolve species defaults and learn events through the selected level with the same fold as the game. Custom replaces the entire mask with a nonempty subset of spirit, water, earth, fire and plant. Early or off-species moves get informational badges. Test every selected attack through setup and switching. Preserve existing kits explicitly on import.
- Retain random, reader, frequency and anti_repeat and the existing rate limits, defaults and slot retypes. Bind by battle key. Never infer a persona from the team composition. Reusing a team cannot change another trainer's AI.

## Compiler and editor boundary

Implement shared typed normalization in crates/core alongside model.rs. Feed Store, world/content.rs, world/snapshot.rs, builder.rs, duel.rs, arena_bouts.rs, battle presets and the packer from one validated registry. Use the script AST and existing validators for lowered events. Replace the trainer parts of the global win handler without clobbering unrelated effects. Validate links to area boss requirements and ensure every required completion flag has the intended producer. Detect self-locked prerequisites, conflicting guards, unreachable stages, missing replies, invalid text glyphs and over-budget chunks with key, stage and coordinates. Publish a machine-readable catalog containing keys, rows, coordinates, roles, guards, messages, effects, resolved slots, AI and move provenance from this same pass.

In src-tauri/src/lib.rs expose project-scoped preview and diagnostics via invoke on the current draft. Reject stale asynchronous responses. The React UI uses existing editor.tsx, canvas.tsx, state.ts and ScriptPane patterns. Add Trainers mode, searchable directory, normal/captain markers and filters for region, species, level and party size. Selecting a row centers the existing canvas and selecting a marker reveals the same inspector. Include three sprite slots, stage reorder, requirements, outcome flags, simulated saved state, two-line dialogue preview and size indicators. Use the same resolver for previews and builds. Allow incomplete drafts with visible errors, block invalid compile. Keep generated scripts read-only.

Trainers currently appear on solid terrain tiles. Do not paint over a destination or leave a ghost at the old location. Use existing terrain and sprite tools, require an explicit replacement tile when moving baked art and include art, coordinates and script ownership in one undo action. Test resize, copy, cancel, delete, project reload and failed save. Duplicating a captain must prompt for new progression bindings before publication.

## Cutover, verification and research

1. Snapshot initial encounter semantics by map coordinates and key, including all conditional dialogue, effective moves, levels, AI, retypes and outcomes. Extract regular and captain scripts with the parser, including the separate global win handler. Reject unrecognized effects for manual review. Inventory non-world joins before dropping any row.
2. Land schema, registry and lowering on a coordinated integration branch. Use small native fixtures for parallel UI work. Switch both repositories together once compiled content matches the baseline. Update area TOML, project contracts, generated fixtures, arena and demo references and docs. Remove obsolete project CSV CLI paths. Audit active references including tst/generated/generated_libs_test.cpp, tools/tests/open-bay-contracts_test.mjs and campaign-routes.mjs. Generate research data from the same catalog and verify it against the cartridge.
3. Rebuild selector saves from current keys. Verify no first-battle tutorial regressions, no pre-cleared rematches, no shifted chest bits. Test fresh, midgame and postgame snapshots. Cover each captain's locked and cleared states, win, loss, retry, revisit and reload. Verify first wins advance XP floors, routes and ending exactly once. Include unrelated wins and arena callbacks as negatives.
4. Pilot Shellstone through the editor. Compare postgame teams against original trios under the same seeded policies. Record roster availability, levels, switching, remaining HP, survivors and uncertainty. Include locally obtainable counters for each original fight. Review difficulty before authoring the remaining six. Do not tune from a single ideal party.
5. Run cargo test --workspace, npm --prefix ui test and npm --prefix ui run build in Tools. Launch the native editor with the FX manifest. In FX use the matching rebuilt CLI for make gen, make ram, make test, make testvm, node --test tools/tests/*_test.mjs, make playtest-saves, selector preflights, make fxtest-compile-all and make final-gate with Ardens. Serialize firmware builds. Attach budget deltas, catalog diff, UI smoke results and campaign evidence. Record hardware verification separately under ccss.2.

## Work graph

All tickets live under CreatureGathererFX-biug. Tools refers to CreatureGathererTools, Both spans the two repositories. Dependency numbers below refer to child suffixes.

```text
1 → 2 → 3, 4, 5
3 + 5 → 6
4 + 5 → 7
3 + 4 → 8
6 + 7 + 8 → 9 → 10 → 11
```

### CreatureGathererFX-biug.1 · Measure encounter, script, save and firmware limits

Both · Requires no predecessor

Trace all rows, arena callbacks, text interning, flag index consumers and dialogue queues. Prototype the worst captain with current VM and measure against control.

**Acceptance**

Record reproducible sizes, actual remaining pages and per-chunk/global limits, arena isolation and a selected lowering strategy. Demonstrate a loss, retry and rematch within budget or file a blocking size fix.

### CreatureGathererFX-biug.2 · Define native trainer schema and shared resolver

Tools · Requires 1

Extend GameMap, Store, IPC types and map transformations. Specify key uniqueness, stages, guards, outcomes, anchors and deterministic row allocation.

**Acceptance**

Round-trip nested records through Rust and TS including undo, crop and save. Reject dangling keys, collisions, contradictory guards and excess rows. Prove first-match truth tables.

### CreatureGathererFX-biug.3 · Compile teams, natural moves and AI by stage key

Tools · Requires 2

Produce one opponent registry for world, arena, demo and presets. Resolve growth kits at level and explicit five-type masks. Replace species triple joins and world duel overrides.

**Acceptance**

Golden tests cover learn thresholds, legal early and off-species attacks, duplicate species teams, retypes, rates and invalid masks. Export resolved catalog with provenance.

### CreatureGathererFX-biug.4 · Compile conditional interactions and victory effects

Both · Requires 2

Lower ordered stages into face and win dispatch using spike choice. Bind save bits and flags, update area validation and firmware consumers, enforce resource limits.

**Acceptance**

Test locked, loss, retry, initial win, revisit, rematch and reload. One selected encounter per face. Arena and unrelated wins cannot set captain flags. Fail overflow with source location.

### CreatureGathererFX-biug.5 · Build Map trainer overlay and searchable directory

Tools · Requires 2

Use existing Map canvas transforms, selection and filters. Show all pins, captain distinction, list, team preview, dialogue, stage and jump-to-tile.

**Acceptance**

Vitest covers pan, zoom, filters, selection and unsaved updates. All imported locations reachable in desktop smoke test at cutover.

### CreatureGathererFX-biug.6 · Edit placement, teams, moves and personas

Tools · Requires 3,5

Implement place, move, duplicate and delete with reference checks, tile art safety and undo. Add sprite slots, level input, natural preview, custom checkboxes and AI controls.

**Acceptance**

Create and reopen a trainer without hand edits. Duplicate has independent keys and no copied progression writes. Natural recomputes, Custom persists. Invalid teams block publication.

### CreatureGathererFX-biug.7 · Edit stages, dialogue and progression in Map

Tools · Requires 4,5

Add stage priority, requirements, win effects, defeat preview and flag simulation. Render actual two-line pages and expose validation per field.

**Acceptance**

Preview matches compiler for every captain branch. Demonstrate reorder, locked hint, win versus revisit, unreachable-stage diagnostics, and round-trip edits with unrelated scripts intact.

### CreatureGathererFX-biug.8 · Cut over world content and remove CSV dependencies

Both · Requires 3,4

Convert encounters once, preserve live non-world teams, rebind arena, area pins, presets and tests. Replace CSV joins in JS with resolved catalog. Remove legacy project inputs and rebuild fixtures.

**Acceptance**

Clean build without opponents.csv. Compare all 97 initial teams, locations, kits, effective AI and dialogue against baseline by key. Verify all seven gates, three arena bouts, demos, presets and refreshed saves.

### CreatureGathererFX-biug.9 · Prove editor-to-game round trip on Shellstone

Both · Requires 6,7,8

Author one conditional rematch through Map with a harder trio and custom move. Exercise Signal Bell, original victory, postgame and independent rematch defeat.

**Acceptance**

Desktop save and reopen, compile, Ardens loss and retry, reload before and after both wins. Original unlock and dialogue unchanged. Record sizes and pin a regression fixture.

### CreatureGathererFX-biug.10 · Run regional balance and author seven captain rematches

Both · Requires 9

Use resolved stages in existing JS simulator. Compare authored parties against available regional recruits and postgame parties, including switching. Tune the pilot and six more trios.

**Acceptance**

Publish seeds, teams, win rates and survivors. Verify each rematch is reachable only after all clears, offers a distinct harder team, and awards no duplicate progression.

### CreatureGathererFX-biug.11 · Gate clean builds, saves and authoring handoff

Both · Requires 10

Run both repositories' suites, campaign journeys and selector preflights. Update authoring, flag budget, save and research documentation and record release evidence.

**Acceptance**

Fresh checkout and new saves pass full gates. Verify all 97 initial battles and seven rematches in catalog, seven captain routes and no live CSV dependency. Record flash, SRAM, FX and text usage.

## Other session work and handoff

These existing FX issues stay independent of the trainer implementation graph.

| Track | Beads | Next evidence |
|---|---|---|
| Campaign and hardware | ccss.1, ccss.2 | Fresh player through postgame and real-device feedback, repeated at release |
| Desktop setup | 59kb.5 | Open the selected Open Bay project after cleanup |
| Battle feel | n5m4 | Measure attack input to visible response separately from result dwell |
| Gathering and book | dijq.2, dkoz | Make station readiness, recruitment results, gathering locations and lure choices clear while honoring discovery locks |
| Deferred collection design | 8ygq | Revisit lure costs for fishing and fossil hunting when design work resumes |

Use bd ready --parent CreatureGathererFX-biug to pick work. The Tools database reports pending shared schema migrations. Keep the cross-repository graph in FX and cite its IDs in both repositories.
