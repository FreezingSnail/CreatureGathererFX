# R2 feedback implementation · CreatureGathererFX-ygud

## Order and scope

Start with the collision fix. The existing [lure-station plan](../2026-12-14-lure-stations/implementation/plan.md) starts with an isolated hardware experiment. Both can use the original r2 input. Use one shared device build lane. Prepare the trainer alongside the station artwork and reconcile both overlays before measuring the assembled game.

| Work | Bead | Needs |
|---|---|---|
| C1 · Fix misleading movement cues and verify every mapped tile | CreatureGathererFX-ygud.1 | Ready |
| B1 · Create a distinct masked boss trainer sprite for the route | CreatureGathererFX-ygud.2 | Ready |
| B2 · Match the native Tools preview to the second NPC frame | CreatureGathererFX-ygud.3 | B1 |
| B3 · Render the boss NPC on device and preserve trainer 24 behavior | CreatureGathererFX-ygud.4 | B1, B2 |
| PT1 · Run a fresh playtest of the integrated return-visit build | CreatureGathererFX-ygud.5 | C1, B3, LS8 |
| LS1–LS8 · Persistent stations and reveal | CreatureGathererFX-85t8 | [Internal order](../2026-12-14-lure-stations/implementation/plan.md) |
| Optional recoil and HP changes | CreatureGathererFX-kg30, CreatureGathererFX-asxt | Owner decisions |

The dependency edges cover required inputs. Prefer collision first, then LS1, then the two art efforts. The optional battle decisions can use the integrated build to judge remaining space. PT1 records the features actually present. The feedback collection `35he` and ongoing r2 observation `v1q0` retain their existing scopes. The later request to make recruitment less immediate governs the station work.

## Shared verification

Use the selected [FX project](../../../cgfx-project.json), native CreatureGathererTools project loader and [FX layout](../../../fxlayout.toml). Check the CLI, disk space and current revisions, keep one serial lane and work from isolated candidate inputs for generated changes. Keep participant files untouched. Capture the first failing example for each change, then integrate its regression check. Retain before/after views and actual hashes.

For device steps, set `ARDENS` to the verified headless executable and use the indicated sketch name. For example, run `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_world_player.ino ARDENS="$ARDENS"` for the player and stack checks. Use `make fxtest-headless FXTEST_INOS="tst/fxdatatest/test_beta_area.ino" ARDENS="$ARDENS"` for the area suite. Record a fresh control and candidate, frame timing, flash, static allocation and painted stack. Planning targets are ≤29,184 B flash, ≤2,160 B static and ≥219 B painted headroom. Use one settled `make final-gate ARDENS="$ARDENS" && make suite-report` for identical integrated sources. Repeat on a revised assembled candidate when earlier evidence no longer covers it.

## C1 · Fix misleading movement cues and verify every mapped tile

cg-world with cg-art. R2 uses 52 nonzero GIDs. The packed map matches the source, yet walkable paving 275 and blocked 616–618 look identical. Check authored intent, final visuals and movement for the whole mapped world. Preserve playtest history.

Start with collision-baseline.md. Classify every GID and void, including the sealed south fixtures and dormant west room. Reproduce each problem from adjacent cells with WorldEngine movement and final overlays. Add a regression case before fixing it. Use the existing starter-area builder in isolation and the native Store for map edits. Give (18–20,2) a clearly solid shop base and 627–629 solid cave edges in the approved style. Keep the current route unless a movement error is demonstrated. Correct proven errors at the owning source, regenerate shipping/editor sheets, manifest and TSX together. No blanket property changes. Account for the guide override, rest, props, crossing, doorway warp and trigger cells. Preserve actual start (12,4) despite the old builder preview at (11,5).

**Proof** — Run make gen, make verify-generated, make test-beta-area, make test-manifest, make test-pack-parity and make test. Run device test_world_player, test_beta_area and test_stack. Compare all 65,536 packed words and provide before/after exceptions for all used art collisions, including overlays. Show the shop, route and cave barriers at 128×64. Verify the 93 authored walkable cells or explain any deliberate delta, no new access to fixtures, two-way landmark access, unchanged scripts, guide blocking and trainer reachability.

[All 52 used GIDs and the packed r2 baseline](collision-baseline.md) show zero encoding differences. Keep the distinction between a blocked tile that looks like floor and incorrect movement. Compare final pixels at the shop, both door jambs, gate, rest and cave borders. Base pixels shared by the box and floor, or plant and sprouts, have distinct overlays. Validate actual props and the guide's coordinate override before flagging duplicates. Verify adjacent movement across chunk edges, void (13,8), approach and return from (20,9), warp behavior and the sealed test bank. Retain the boss cell as a blocked interaction.

The [builder](../../../tools/build-starter-area.mjs) writes the map, sheets, TSX, manifest and project. Generate in isolation, compare unrelated records and repeat for reproducibility before adopting. Fix stale preview metadata without relocating the live start.

## B1 · Create a distinct masked boss trainer sprite for the route

cg-art. The player meets only a spiral at (21,9). Supply a 16×16 left-facing trainer silhouette that reads as a challenge beside the existing guide and hero. Ardu remains the trainer’s battle creature.

Use the approved Six Habitats visual language. Preserve all guide pixels in frame 0. Prepare a two-frame horizontal 32×16 candidate of images/npc_16x16.png, boss at frame 1. Use binary black and white with transparency. Show it over actual GID 631 from the west approach (20,9), including the hero and dark edge tiles. Adjust the mask or silhouette if the spiral competes. Deliver a candidate asset and native review views for B2 and B3. Leave the production sheet and its one-frame checks intact until B3.

**Proof** — Verify both frames with the existing PNG decoder and a repeatable asset check. Confirm the guide matches byte-for-byte after RGBA decode, both masks have opaque and transparent pixels, and no partial alpha or intermediate grays are introduced. Provide 1× and enlarged unfiltered views, pixel dimensions, SHA-256 and reusable source path. Run node --test tools/tests/world-authoring_test.mjs on the unaffected production inputs.


## B2 · Match the native Tools preview to the second NPC frame

cg-tooling in ../CreatureGathererTools. Its world preview currently draws only the guide. Use the B1 candidate as a fixture for the native idle preview and retain support for existing one-frame projects.

Work through the existing snapshot and world/preview.rs path. Resolve the NPC sheet from the manifest and fxlayout. Match the first-beta boss position in data/beta-area.toml, masked draw order and clipping. Update preview metadata and relevant tests. Keep raw terrain views free of overlays. Preserve one-frame behavior and prevent a missing frame from aliasing the guide. Record the paired Tools issue and revision per sibling workflow.

**Proof** — In Tools run cargo test --locked -p cgfx-core including one- and two-frame fixtures. Preview the candidate project from (20,9) and (13,4), check boss and guide masks over terrain and viewport edges, and supply the two reference frames for B3. No map, script, terrain, GID or collision changes.


## B3 · Render the boss NPC on device and preserve trainer 24 behavior

cg-gameplay. Adopt B1 through fxlayout.toml and match B2 in the shipping renderer. Keep the existing boss script, reminder after victory and level-8 Ardu fight.

Prove the thin overlay cost before adoption. Promote frame 1 in images/npc_16x16.png. In src/engine/draw.h draw the masked trainer after terrain and before the player at (21,9) only. Preserve guide frame 0 at (16,4). Pin coordinates to beta-area.toml in tests. Keep the boss present after victory for its existing reminder. Update the single-frame assumptions in tools/tests/world-authoring_test.mjs and tst/fxdatatest/test_world_player.ino. Do not add another script or treat all anchor NPC records as drawable. Reconcile any concurrent LS7 renderer changes.

**Proof** — Run make gen, make verify-generated, make test-beta-area, make test-manifest, make test-pack-parity, make testvm, make test and make ram. Run device test_world_player, test_beta_area and test_stack. Prove exactly two packed masked NPC frames, guide unchanged, Tools/device parity at both viewpoints and no clipping or stale pixels on scroll. Face from (20,9), remain blocked, verify pre-starter cue, trainer 24 species 31 level 8, victory once and reminder after SAVE/reload. Report resource deltas.


## Battle presentation

Both owner-only Beads remain open. The existing patches each passed a read-only `git apply --check` against FX `1f8ea21`. Each changes the same six files. If adopting both, use one Result clock, scene signature, production call and combined fixture registration. Check the visible result, pause handling, fresh input, 29/68 tick timing, absence of new metadata reads and unchanged battle state. Keep an unmodified control for the combined comparison.

### Recoil · CreatureGathererFX-kg30

Use one elapsed Result tick and current damage and faint flags. Only living targets taking damage recoil inward two pixels at ticks 0–1 and one at ticks 2–3. Clear the full union and settle at tick 4. Check both targets, miss, escape, KO/replacement, switch and GATHER reply. Keep the immediate HP display unless asxt is also selected. Capture pixels at ticks 0, 2 and 4, both-target trade, zero-damage and promotion. Verify the player-only reply on GATHER. Compare fresh cost to the earlier +102 B result. [Prior measurements](../2026-12-14-battle-reactions/REPORT.md) and [saved candidate](../2026-12-14-battle-reactions/candidate.patch) are evidence for a decision. A decision to keep the default needs a recorded reason only.

### HP drain · CreatureGathererFX-asxt

Evaluate after the recoil decision if possible. Only interpolate displayed values and bars, from clamped pre-hit HP at tick 0 to exact final HP by tick 16. Keep numbers and bars in sync and living HP visible. Preserve immediate resident HP and KO/promotion. Verify healing before damage, switches and GATHER. If kg30 is present, integrate using a single Result clock, flags and scene call and keep both sets of fixtures. Check ticks 0, 8, 16 and 67, both sides, zero damage, low HP, KO, heal-then-hit and switch. Compare fresh cost to the earlier +228 B result. Measure any combined build directly against the no-polish control and the recoil-only image. [Prior measurements](../2026-12-14-hp-drain/REPORT.md) and [saved candidate](../2026-12-14-hp-drain/candidate.patch) are evidence for a decision. A decision to keep the default needs a recorded reason only.

The earlier separate deltas plus the existing 12 B treatment total an estimated 342 B. This exceeds the 256 B target and leaves 58 B below the 400 B ceiling. Shared code can change the final result. Count the existing treatment once and measure the complete image. For any adopted change run `make test`, `make ram`, the duel UI spike with stack, then the duel UI2, resources, session, battle duel and battle presentation suites enumerated on both Beads. Use the shared gate above.

## PT1 · Run a fresh playtest of the integrated return-visit build

Producer. Assemble a separate candidate including the collision changes, visible trainer and scripted lure visits. Include only battle effects actually adopted by the owner. Preserve v1q0, vxr9, the r2 template and all old saves. Coordinate with the active observation to avoid reusing participants as fresh players.

Use the LS8 candidate if hashes cover all landed changes. Otherwise rebuild the normal matching HEX and cart and run the settled batch gate. Record the included effects explicitly. Give each owner-supplied new player a separate clean copy and controls only. No outreach. Observe movement surprises, recognizing the trainer, GATHER and lure placement, spontaneous exploration, tracks and ready cues, reveal, joining, party use, battle comprehension, boss and ending. Observe GUI SAVE and reload of a pending visit and progress after recruitment. If a participant needs prompting, record the stall before any targeted follow-up.

**Proof** — Verify shasum -a 256 -c SHA256SUMS per clean package. Record revisions, hashes, actual package, help, elapsed times, first stall, exact reactions, saved and restored lure, visit, party, HP and progress. Compare with the existing five-minute first earned recruit and 15–20 minute run references and two unaided completions among three first-time players. Separate prompted and automated evidence. Keep missing observations pending. File concrete follow-ups with build and reproduction evidence. No inferred success or duplicate manual SAVE claims.

Record whether the player thought blocked terrain was traversable, recognized the trainer before interacting, noticed the box changes and understood who took damage. Capture spontaneous comments before asking specific follow-up questions. Keep timing for the immediate starter separate from the first earned recruit. Participant results remain pending until observed.
