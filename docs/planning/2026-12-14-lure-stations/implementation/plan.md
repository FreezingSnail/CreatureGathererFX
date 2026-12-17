# Lure-station implementation plan · CreatureGathererFX-85t8

## Delivery checklist

This is the design index. Beads owns live status. Each task includes its own tests and demonstration.

- [ ] LS1 · CreatureGathererFX-85t8.1 · Prove a complete return visit and measure AVR cost
- [ ] LS2 · CreatureGathererFX-85t8.2 · Compile station definitions and local script commands
- [ ] LS3 · CreatureGathererFX-85t8.3 · Persist one active station and reserve a lure safely
- [ ] LS4 · CreatureGathererFX-85t8.4 · Draw four readable station stages and habitat reveal art
- [ ] LS5 · CreatureGathererFX-85t8.5 · Author and preview habitat stations in the native editor
- [ ] LS6 · CreatureGathererFX-85t8.6 · Run scripted placement, return and recruitment in World
- [ ] LS7 · CreatureGathererFX-85t8.7 · Show visible visitors and a skippable three-creature reveal
- [ ] LS8 · CreatureGathererFX-85t8.8 · Ship the first-town station content and playable candidate

See the [design contract](../design/detailed-design.md) and [verified starting points](../research/findings.md). LS1 is the only starting task. Keep the pre-existing playtest independent.

```mermaid
flowchart LR
  LS1 --> LS2
  LS1 --> LS3
  LS1 --> LS4
  LS2 --> LS3
  LS2 --> LS5
  LS4 --> LS5
  LS2 --> LS6
  LS3 --> LS6
  LS4 --> LS7
  LS6 --> LS7
  LS5 --> LS8
  LS7 --> LS8
```

## Working agreement

- Begin each task with a failing fixture or a captured baseline for the stated player outcome. Keep tests in the existing native suites. Carry forward the LS1 demonstration as each component replaces a fixture. Leave the default game playable at every boundary.
- The producer coordinates game and sibling Tools revisions. For Tools implementation, follow the sibling's Beads rules and record any linked work ID in the owning FX task. Preserve the existing editor, Store, `cgfx-project.json`, map, block library and unrelated work. Use a candidate CLI for early integration and `make gen` for generated data. Keep participant packages intact.
- Use one serial AVR and generation lane. Check free space before and after. Record the source revisions, CLI identity, flags, asset hashes, control and candidate measurements and test totals. For gameplay work compare a fresh common control with `make ram`, the touched suite and `test_stack`. Use the planning targets from the [region budget](../../2026-12-14-seven-regions/design.md) of ≤29,184 B flash, ≤2,160 B static and ≥219 B painted stack headroom. Confirm actual headroom including other landed changes. If over, trim and measure before adoption. Never remove save or interaction guarantees to fit.
- From the FX root, set `ARDENS` to the verified headless executable. For each device suite named below, substitute its exact name, for example `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_beta_area.ino ARDENS="$ARDENS"`. This target includes `test_stack`. Use `make fxtest-headless FXTEST_INOS="tst/fxdatatest/test_save.ino tst/fxdatatest/test_save_cuts.ino" ARDENS="$ARDENS"` for additional suites. Use focused checks per task and one integrated gate at LS8.
- Review the assembled journey, including skipped inputs, visual legibility and cancellation. Keep observation claims tied to named builds and real sessions. Record the first earned recruit time, whether the player waited or went exploring, recognition of the ready box, and any help needed. Compare with the existing five-minute recruitment goal as a reference. No automated result establishes player comprehension.

## LS1 · Prove a complete return visit and measure AVR cost

**CreatureGathererFX-85t8.1** · cg-gameplay · isolated candidate and measured contract

**Integration**  Start from the current game and compiler revisions.

**Objective**  Build the smallest playable path from an immediate starter through setting a regular lure, walking, saving, returning to a changed box, skipping a reveal and recruiting. Use stock art and an isolated fixture. Compare to a fresh same-source control. Leave shipping behavior unchanged in this step.

**Implementation**  Start with a failing journey fixture. Prove the proposed two saved bytes, story flag limit, step timing, held inventory, local command widths and offer cache. Check planned Field, Shop and Arena assignments and the wallet reservation. Record exact encoding, frame and table limits, sequence controls and resource deltas in the epic and update dependent scopes if the proof changes them. Retain a reproducible candidate and report.

**Verification**  Run make doctor, make test, make testvm, make ram and device test_beta_area plus test_stack. Compare actual shipping flash/static/painted stack and frame timing. Demonstrate save during a visit, load, reveal and single successful spend. Fit the planning reserves or document a measured reduction and keep dependent work blocked until feasible.

**Demo**  A player can complete one delayed visit in Ardens and the team can see the measured cost.

## LS2 · Compile station definitions and local script commands

**CreatureGathererFX-85t8.2** · cg-tooling · CreatureGathererTools core and FX profile contract

**Integration**  Requires LS1.

**Objective**  Give authors validated habitat tables, a phase guard and a terminal station interaction through the native compiler. Use a two-site fixture and keep the production map unchanged.

**Implementation**  Extend the existing area schema, AST, parser, builder, opcode writer, validation, traversal and profile checks using LS1 assignments. Emit bounded FX rows and generated constants through the normal pipeline. Validate story flag capacity and maintain existing bytecode, skip widths, 128-byte slots and global hooks. Keep starter and normal offer fallback data stable.

**Verification**  In Tools run cargo test --locked -p cgfx-core. Prove two habitats can map the same lure differently. Reject duplicate IDs, bad site/phase/group/triples, unsupported species, invalid threshold/frame ranges, overlapping flags, global or battle use, malformed widths and slot overflow. In FX run make gen, make verify-generated, make test-world-script-profile and make world-script-profile-check with the candidate CLI. Record paired tool identities and old-script parity.

**Demo**  A two-site fixture compiles to inspectable, distinct FX rows. Illegal usage reports a source error.

## LS3 · Persist one active station and reserve a lure safely

**CreatureGathererFX-85t8.3** · cg-gameplay · station state, manual steps and save path

**Integration**  Requires LS1 and LS2.

**Objective**  Keep an active visit independent of temporary lure zones, plant slots and battle state. Introduce it through a working candidate interaction using the LS1 fixture and LS2 data.

**Implementation**  Implement the LS1 save contract, initialization, explicit capture/restore, cached thresholds, spendable quantity and withdrawal. Advance on completed manual steps before any encounter. Retain the visit on chunk changes, defeat and old-zone clearing. Preserve v3 length and journal. Keep the existing box spend authority.

**Verification**  Run make test, make testvm and device test_save, test_save_flags, test_save_cuts, test_world_player and test_stack. Cover idle legacy bytes, flag boundaries, item 0, max supported ID, full stack, blocked and scripted moves, 5/6/11/12 steps under defaults, saturated readiness, competing sites, cut recovery and reload. Show stable party, plant and inventory totals.

**Demo**  Place a lure, travel, SAVE, reload with progress intact, then withdraw without changing the total.

## LS4 · Draw four readable station stages and habitat reveal art

**CreatureGathererFX-85t8.4** · cg-art · native prop and presentation assets

**Integration**  Requires LS1.

**Objective**  Use the Six Habitats style to show an empty box, visible lure, tracks and a peeking visitor. Supply a compact reveal cue and joining cue, using existing front sprites for species identity.

**Implementation**  Use LS1 frame limits and the existing pocketProps source and native asset path. Keep GID 545, plot frames, object footprint and collision unchanged. Preserve existing frame ordering. Show the box in town beside the hero and in a dark habitat fixture. Provide frame indices, native stills and a contact sheet for review.

**Verification**  Run make gen, make verify-generated, make test-manifest and make test-beta-area on the candidate. Check packed frame ordering, masks, contrast and no clipping at 128x64 1bpp, 16x16 object size. Compare the four frames at native scale, including with a neighboring sprite. Document visual review separately from mechanical checks.

**Demo**  The four states can be compared at device scale without text, including on a black cave floor.

## LS5 · Author and preview habitat stations in the native editor

**CreatureGathererFX-85t8.5** · cg-tooling · CreatureGathererTools editor and Store

**Integration**  Requires LS2 and LS4.

**Objective**  Expose the station definition and interaction in the existing area, map and script workflow so designers can reuse the box across habitats.

**Implementation**  Use the selected cgfx-project.json, native TOML and GameMap. Bind a face cell to an authored site, edit thresholds, habitat, ordered lure groups and presentation frames, and preview stages. Preserve unrelated scripts, WFC, NPCs, tile and block data. Use LS2 diagnostics and LS4 frame mapping.

**Verification**  In Tools run cargo test --locked -p cgfx-core, npm --prefix ui test and npm --prefix ui run build. Open the candidate manifest, edit and reopen both fixture sites, compare deterministic compiled rows and verify invalid edits produce actionable diagnostics. Check GID to frame conversion at the real box.

**Demo**  An author changes the wait and visitors for one fixture, previews the art, and sees exactly that change after reopening.

## LS6 · Run scripted placement, return and recruitment in World

**CreatureGathererFX-85t8.6** · cg-gameplay · VM, World and LureZone interaction

**Integration**  Requires LS2 and LS3.

**Objective**  Execute the station guard and terminal request and connect them to a fully usable box loop with an immediate starter and delayed regular choice. Use the existing list presentation until LS7.

**Implementation**  Cover phase lookup, request decoding and skip widths. Reuse the picker and chosen/refused hooks. Handle empty or unsupported bag, one or many lures, placement, waiting, busy elsewhere, confirmed withdrawal, B cancellation, ready re-entry and stable triples. Revalidate site, phase, reserved ID, group and species on commit. Spend once on store success, restore on refusal. Keep the incoming button edge out of the next page.

**Verification**  Run make testvm, make test, make test-beta-area, make world-script-profile-check and device test_scripts, test_beta_area, test_beta_area_refusals, test_collection and test_stack. Prove starter installed once, no immediate regular offers, stale choices rejected, refusal and save-retry safe, normal recruits go to COLLECTION, and no duplicated outcome or input.

**Demo**  Use a scripted box from a fresh game to place a lure, leave, return and recruit exactly once.

## LS7 · Show visible visitors and a skippable three-creature reveal

**CreatureGathererFX-85t8.7** · cg-gameplay · world renderer and box presentation

**Integration**  Requires LS4 and LS6.

**Objective**  Bind the four LS4 frames to the LS6 interaction and stage a short arrival sequence using actual offered species.

**Implementation**  Use the view and offer cache. Draw at the authored station, preserve the plant and guide overlays, read metadata only at transitions. Reveal three 48px fronts one at a time, then three names and confirmation. Support skip, fresh edges, back, retry and a short joining cue. Do not alter rolls or encounter timing.

**Verification**  Run make test, make testvm, make ram and device test_world_player, test_beta_area, test_beta_area_refusals and test_stack. Capture native light and dark scenes plus normal and skipped transitions. Verify long-name fit, stable candidates, no accidental confirm, unchanged collision, measured frame times and FX reads.

**Demo**  Tracks and a visitor are visible before A. The reveal can be watched or skipped and both paths give the same choices.

## LS8 · Ship the first-town station content and playable candidate

**CreatureGathererFX-85t8.8** · cg-world and producer · authored town, cue text and integrated build

**Integration**  Requires LS5 and LS7.

**Objective**  Author the first-town station, guide and GATHER cues, waiting and refusal messages and return interaction. Deliver a distinct playable candidate with a controls-only observation guide. Preserve the active r2 package and participant saves.

**Implementation**  Bind site 0 at (9,2) to the current regular trios and immediate starter. Use native editor and make gen. Keep the second habitat in a fixture. Verify the route, save and boss ending on the assembled build. Record candidate hashes, actual budgets, review and observation protocol. Separate human observations from automated evidence.

**Verification**  Run make gen, make verify-generated, make test-manifest, make test-pack-parity, make test-world-script-profile, make world-script-profile-check, make test-beta-area, make testvm, make test, then make final-gate ARDENS="$ARDENS" and make suite-report once for the batch. Verify package hashes and show ordinary controls from clean start through a regular recruit, SAVE/reload and boss. Record any unobserved playtest outcomes as pending.

**Demo**  A separate build lets a fresh player discover the new visit. Observe whether they explore, recognize the ready state and understand when the lure is spent.
