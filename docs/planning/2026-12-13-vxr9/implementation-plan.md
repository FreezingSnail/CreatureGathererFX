# Playtest feedback implementation plan • CreatureGathererFX-vxr9

13 December 2026 · FX `mmgg-candidate` at `0bc78ec` · sibling CreatureGathererTools at `6d495cf` with local work in progress

**Player outcome.** Start alone, receive a lure from the guide, set it at the box and pick one of three starters. In a wild battle, try GATHER for a chance at a lure determined by the opposing creature. Bring it back to the box, choose one creature from several, put it in the party and use it. Finish the area, SAVE and reload. **Only the box adds creatures. Only a completed choice spends a lure.**

The owner clarified FB-7 during planning. This supersedes the win → deposit → capture lesson in the [previous plan](../2026-12-12-playable-demo/implementation/plan.md), including its first-catch metric. Keep the area, duel, collection, boss, ending and manual saves. Use fresh development saves and regenerate the compiler, cart and firmware together. No migration, parallel ruleset or compatibility shim.

**Scope.** `vxr9` is the single observation log. Keep it open for evidence. These are proposed work boundaries for a separate implementation effort in FX Beads, including work in Tools. No fixes dispatched from the log. `CreatureGathererFX-mmgg.19` retains its narrow playtest remit. Do not charge a mechanics rewrite to a prompt edit.

## 1. What was observed and what changes

| Feedback | Finding in the reviewed build | Disposition and proof |
|---|---|---|
| FB-1 unreadable dialog | `CreatureGathererFX-umpb` changed glyph polarity in `0bc78ec`. Play resumed. | Fixed in code. Keep the pixel regression across pages and battle. Explicit participant confirmation still missing. |
| FB-2 longer text | One `say` supplies two rows. The menu already queues six pages. | Design for one paged command in P06–07. One fresh A per page. |
| FB-3 party contents | `drawParty` shows slot numbers. Collection has a membership mark. | P02 shows current members and vacancies before moving anyone. |
| FB-4 swap locations | Swaps currently work from the field. | Owner deferred this. Preserve access for this slice. Later, author permitted locations and enforce at both entry and apply. Allow viewing everywhere. |
| FB-5 battle text | World VM borrows a slot overlaid by the battle session. | P08, P12 run authored text at safe battle boundaries. |
| FB-6 scripted movement | Normal motion shares that slot with the VM. | P13 adds a bounded move and completion event. Test separately from onboarding. |
| FB-7 GATHER seems broken | `StepEvent.cpp` requires an active zone. `BattleSession.cpp` fills a track, `BattleFlow.cpp` stores a foe, and `on wild_win` grants material. No input trace establishes what the participant pressed. | Owner clarified the mechanic. P03–05 and P11 replace the entire path. Prove success and miss against different species, including without an active lure. |
| FB-8 empty start | Ordinary boot installs all three beta members and calls `seedParty`. | Owner specified the sequence. P01, P09–11 prove all three mutually exclusive choices and reload. |
| FB-9 lure menu | A spends immediately in `LureZone::pickerInput`. | P09–11 propose a reversible selection flow with counts, choice and confirmation. Validate with a player. |
| FB-10 battle communication | The current cue teaches a capture gauge. No specific missed frame was recorded. | P08, P12 propose controls, risk, resolution and next action. Validate comprehension in P15. |

### Evidence for mmgg.19

The log records a pre-fix opening stall, a relaunch and subsequent play. The description and notes name different post-fix session IDs. Keep both references as recorded. There is one participant. The screenshot and test report are under `build/reports/mmgg/landing/mirror-fix/`. The observed cart SHA-256 was `909aa8741ce7886b93534223ad63fd1180ffd4af85a92ca6f99c7161d4a10230`.

Local checks on 13 December found different firmware hashes for `18/package/CreatureGathererFX.ino.hex` (`a4ac3a23…`) and `landing/launch-1/CreatureGathererFX.ino.hex` (`37955582…`) under `build/reports/mmgg/`. The launch save and participant-1 save both match the clean package template (`2d864c0b…`). This establishes no recorded manual save. It cannot establish how far the player went.

**Run incomplete.** Opening readability after relaunch remains unconfirmed. No times or reliable observations for finding the rest, plot or box, first win, deposit, lesson start, stored catch, swap, new action, boss challenge/win, ending or reload. Help, exact cues read and completion time unknown. Preserve the original `19/OBSERVATION.md` and package as historical evidence. Do not count this as a successful run on the replacement build.

## 2. Rules for the replacement slice

The gift, three starter choices, opponent-dependent chance, box choice and consumption on selection are owner requirements. The following concrete tuning and interaction choices are **proposed defaults** so implementation can be estimated and tested. Record them in the implementation bead designs before dispatch.

| Decision | Proposed first implementation |
|---|---|
| Opening | Spawn at (12,4), zero records, empty bag. Guide at (16,4) gives one spirit tier-1 lure (item 1) and explains the box at (9,2). A saved gift flag selects the starter offer until a starter is stored. No special inventory type. |
| Starter offer | Species 0, 3 and 6 at level 3, full HP with authored moves. Show name, type and level. Only the selected instance enters storage and party slot 1. Species 0 is valid. |
| Battle | B opens actions, A commits GATHER. Available in ordinary wild battles from the first turn without a lure. One attempt costs one turn, the opponent acts normally. Retry misses. Limit to one successful draw per battle, then disable further attempts with a reason. Trainers including boss 24 exclude GATHER. |
| Chance and reward | One `rng_.roll(100) < chance` for a valid committed attempt. Start with 75% for species 0/3/6/9 and 50% for 10/12/13/14. Reuse the existing primary-type fold and tier-2 item mapping. Award one lure immediately on success, even if the reply KOs the actor. Retain it on escape or defeat. Full stack blocks the attempt without RNG or turn cost. |
| Other rewards | Remove automatic victory lures. Retain authored heals and XP on ordinary wins and the existing optional plant after the starter. Keep recovery and boss rewards unchanged. No capture meter, capture outcome, deposit-triggered battle, active lure timer or zone-dependent wild availability. |
| Repeat offers | Offer three distinct species at level 3. For the four supported lure groups take the first three distinct IDs in their authored table order. Spirit 9/0/6, water 6/3/9, wind 0/13/9, earth 3/14/9. Same lure gives the same preview. Duplicate owned species may be separate instances. Store the choice in COLLECTION and teach filling an open party slot. |

Keep the core loop playable if movement scripting slips. Test the first solo battle for every starter. If the enemy consistently knocks out the player before they can learn, measure encounter level and damage first. Tune data separately. Do not add hidden guaranteed rolls or require the plot to progress.

### Box transaction and save boundaries

1. Face the box and press A. Up/down selects a named lure with quantity. A sets it for preview. B backs out. With no lures show where to get one according to the current story stage.
2. Show the three names, type and level, selected lure and cost. A opens a confirmation naming the chosen creature. A again confirms, B returns one screen. A held through a transition must have no effect. Preview, scrolling, cancellation and reset spend nothing.
3. At confirmation recheck stage, party vacancy for a starter, offer membership and quantity. Use one synchronous owner of inventory and storage. Take one unit, call `storeAdd` once and restore that exact unit on refusal. No frame, SAVE, callback or success message between operations. Failed validation and refusal leave all counts, slots and flags unchanged. Distinguish journal pressure (SAVE and retry) from exhausted collection capacity (no space). Never promise SAVE frees a full collection.
4. After success only, install the first member from the returned record slot using `storeAssign`, live stats and HP. The current valid-index assign cannot refuse. Emit the typed success event once in this update, before control returns. Script sets the stage flag and queues the next instruction. Later recruits stay in collection. No story flag on a failed write.
5. SAVE only at stable world boundaries. Reload returns to the last complete checkpoint, including the gift, starter, inventory, party slots and HP. No persistence of UI cursors or pending commands. Power cuts before the next completed checkpoint cannot publish a half exchange.

### Script and engine boundary

Author the sequence in `maps/world_map.json` through Tools. Native code provides validated inventory, storage, combat, rendering and tile movement operations. No guide coordinates, story text, starter IDs, one-shot lesson checks or scripted path choices in C++. Proposed event vocabulary below is a contract to implement, not valid input to today's compiler.

| Hook | Authored behavior |
|---|---|
| `start`, guide `face` | Direct the player east. If already started, remind them about GATHER. If already gifted, repeat directions. Otherwise `give_lure 1`, set `flag_gift` only on success and explain setting and choosing. A refused grant can be retried. |
| Box, plot and boss `face` | Before gift, point to guide. Between gift and starter, box requests `picker starter`, plot and boss point to box. After starter, box requests `picker regular`, plot and trainer resume. Rest safely skips empty slots. |
| `chosen`, `refused` | First success sets `flag_started` and teaches the first wild step. Later success teaches COLLECTION. Use copied refusal reason for a precise next action. No battle launch from either event. |
| `battle_open`, `draw_hit`, `draw_miss`, `draw_full` | Scripted pages explain B, GATHER and risk, then the result. Gate the initial lesson in script. Use a copied battle fact for eligible wild entry. Show the actual item and count in the result view. |
| `wild_win`, `defeat`, `trainer_win` | Keep heals/XP, recovery/warp and the trainer-24 ending. Remove material, guided capture and repeat-deposit advice. |
| `move DIR N`, `moved`, `blocked` | World-only terminal request after any text. Dispatch completion or obstruction once. Prove with an authored fixture. Keep opening player-controlled unless a specific walk is designed. |

## 3. Implementation packets for Luna

One small reviewed change per packet. Start with the failing example, implement the named seam, run the assigned proof plus the common checks below and return the diff, commands, measurements and missing evidence. Translate **after** to blocking edges when scheduling in FX. Do not treat packet numbers as Beads IDs. Work in an isolated candidate until P11 joins the changes. Avoid intermediate builds that strand an empty player or simultaneously award old and new rewards.

**P00 • Producer · establish the baseline first.** Record both checkout revisions, existing changes, exact CLI, board profile, cart/HEX/save hashes and a clean normal launch under `build/reports/vxr9/00/`. Trace ordinary wild B menu, ordinary win inventory, deposit and party picker. Record what the build does separately from human observations. Measure flash/static/stack. Freeze the event table, row widths and data fixtures below for all owners. Publish one expected good route and negative cases for each transaction. Proof • generation, RAM, beta_area, readcounter and stack.

**P01 • Gameplay · empty and sparse parties · after P00.** In `CreatureGathererFX.ino`, `src/save/SaveController.cpp`, `src/engine/world/Encounter.cpp` and battle party iteration, implement an empty initializer and restore path. Defer switching ordinary boot until P11. `storeFresh` already leaves three 255 slots. Clear live ID to 255, level, moves and HP to zero on each vacancy. Guard random and scripted battle entry when no member can fight. Average occupied levels only. Test empty reload, a valid species 0 alone at level 3, gaps, fainted members, rest, XP and promotion. No phantom member or species-255 lookup. Proof • save, encounter, world_player, duel_session.

**P02 • Gameplay · show actual party · after P00.** Own `src/engine/menu/CollectionMenu.{hpp,cpp}` and collection tests. Replace numeric-only rows with three rows at y=12/26/40, cursor and slot, name up to 80 px and level or EMPTY. Keep the selected incoming identity visible in the header or footer. Rebuild cached rows at page boundaries, including B return. Use live members and stable store indices. Preserve the existing outgoing-vacancy skip, refusal behavior and membership marks. Verify two identical species in different slots, one empty target, longest name, cancel and post-swap reload. Proof • collection, readcounter and native-size frames.

**P03 • Tooling · draw and offer data · after P00.** Own `data/beta-area.toml` and Tools `crates/core/src/{rewards,builder,fixtures}.rs` plus corresponding packing and contract tests. Replace the starting party and renewable capture math with empty boot, starter options, species draw chances and generated offers. Reuse `fxdata/data/encounters.txt` and validate group order against the beta tables. Pack an indexed pair of bytes per foe (item, percent, absent 255/0), and five triples of species bytes (starter then groups 0–3). Derive one shared level from the contract. Reject missing, duplicate or unsupported mappings, invalid percentages, insufficient unique choices and out-of-area species. Prove emitted bytes for every row including type fold of 10 and 12. Proof • Tools core, isolated pack and beta data assertions.

**P04 • Gameplay · resolve a committed draw · after P03.** Own `src/engine/battle/{BattleSession,BattleState,ActionResult}` and session tests. Read the pair at battle entry, reuse space released by the gauge. Separate the attempt result (hit, miss, unavailable or full) from battle outcome. One accepted input owns the bag mutation, never feedback playback. Use injectable RNG and distinguish AI rolls. At 75%, 74 succeeds and 75 misses. Also cover 49/50, enemy reply, reserve promotion, final KO, blocked action, full 99 stack, retry, replay and second success prevention. Assert no store write. Proof • duel_session, duel_resources, items.

**P05 • Gameplay · remove combat acquisition and wire ordinary actions · after P01, P04, P06.** Own `StepEvent.cpp`, wild selection, `BattleMenu.cpp`, `BattleFlow.cpp` and battle outcome plumbing. Populate B actions from the foe rule. Remove the capture counter, timed capture flee, guided classification, `commitGathered`, capture result dispatch and zone decay/bias in ordinary play. Keep normal escape and trainer restrictions. Replace old material/win and deposit handlers in the candidate fixture in step with P06. Prove a plain win adds no lure, GATHER plus win adds exactly one, no battle adds a creature, and trainer and recovery paths still work. Proof • battle_duel, duel_session, duel_ui, encounter, win_exp.

**P06 • Tooling · event contract and author validation · after P00.** Own Tools `crates/core/src/processor/ast.rs`, `script/{mod,event}.rs`, text allocation, builder and golden fixtures. Encode `say {a|b|c}` as one guarded instruction with page count followed by that many big-endian u16 text indices. Pack each two-line page independently using the existing glyph set, 18 characters per line, 1–12 lines. Count pages on each reachable path, maximum six including adjacent commands. Repeated text may reuse indices. Reject blank or overlong lines, page seven, slot overflow and illegal contexts with source locations. Pin world and battle hook order and operands for the table in §2. Remove obsolete gather cue, deposit, material and guided commands with their callers. Keep each slot 128 bytes. Proof • Tools core, golden byte fixtures including a false guard skipping all pages, malformed cases and isolated candidate compilation.

**P07 • Tooling · run paged text in world · after P06.** Own `tools/check-world-script-profile.cpp`, VM instruction decoding in `src/vm/ScriptVM.cpp` and `DialogQueue.cpp`/`DialogMenu.cpp`. Match the generated widths, global count, offsets and terminal restrictions. Validate the full span and room before any enqueue. Invalid spans, indices or zero counts cannot partially display or advance into operands. Advance one page per fresh A, show a continuation marker and keep the last dismissal from reopening menus. Test one, odd, maximum, repeated and skipped pages, exact-width final glyph and original polarity regression. Proof • testvm, script profile, scripts, dialog, readcounter.

**P08 • Gameplay · safe battle VM text · after P05, P07.** Own battle text dispatch in `BattleFlow.cpp`, `BattleFeedback.cpp`, VM battle reader and mode tests. Execute the compiled text-only subset at battle entry and after a committed draw. Restrict to say, fact/flag guards, lesson flag and stop. Reject movement, item effects and mode changes. Read bounded instruction bytes by FX offset at transition, enqueue page indices by value. Never borrow `world.script` in battle. Freeze playback, timers and input while showing pages. Acknowledge before the next choice or terminal return. Test a hit followed by KO, held A, duplicate delivery, and zero leaking pages on return. Proof • mode_state, scripts, duel_session, dialog, stack, readcounter.

**P09 • Gameplay · one exchange transaction · after P01, P03.** Own the box commit interface in `src/engine/world/LureZone.{hpp,cpp}` and store refusal reporting in `src/save/Compaction.{hpp,cpp}`. Implement §2 transaction independently of input. Use actual `storeAdd` results. Test all starter identities, later duplicates, missing unit, stale preview, second confirmation, 16 pending distinct journal entries, full storage, invalid slot and SAVE cuts. Verify exact bag count, valid attack mask, HP and stable slot after reload. Proof • save, save_cuts, journal_boot, save_flags, collection.

**P10 • World · reversible lure menu · after P09.** Own picker state/input in `LureZone.cpp`, `LureZoneView.cpp` and world input routing. Reuse the five visible lure rows and their name cache. The offer view has three rows, a cost header and an A/B footer. Read names and options only on entry or scroll. Replace immediate spend and deposit dispatch with modal selection, confirmation and a single result. Test empty, multiple stacks, scroll, long names, every B edge, held A, refusal and success. Screen proof at 128×64 plus world_bag, world_player, readcounter.

**P11 • Story and world · connect the normal build · after P02, P05, P07, P10.** Own `maps/world_map.json`, `World.cpp`, remaining world VM effects, boot selection and route fixtures. Switch fresh boot to P01. Implement generic give, picker and copied choice/refusal facts, including the bounded transition from the picker to a fresh world dispatch. Author §2 using actual landmarks. Remove the pending deposit battle and all `flag_caught` branches. Keep callbacks independent of P08 until P12. Prove guide skip, repeat gift prevention, cancel and reload before/after choice, no early plot or trainer bypass, and a second recruit from a drawn lure with no forced duel. Test all three starters to the boss. Proof • test-beta-area, testvm, scripts, beta_area, world_player, save_flags.

**P12 • Story and gameplay · communicate the duel · after P08, P11.** Own battle hooks in the map, `BattleMenu.cpp`, `DuelView.hpp` and result presentation. Teach B → GATHER, the possible miss and enemy response. Show resolved action, damage/HP, faint and replacement, draw result and named lure, stack full or retry advice, escape and final outcome in causal order. No overlapping prompts, capture language or stale bar. Show first lesson once and retain a discoverable action cue. Verify turn-by-turn frames, dismissal without spending a turn, no guidance in trainer fights and a save/reload between battles. Proof • duel_ui, battlepresentation, duel_session, beta_area.

**P13 • World · bounded scripted walking · after P07, P11.** Own movement effect in VM and `WorldEngine::moveChar` integration. Copy one cardinal direction and 1–8 steps out of the slot. Wait for dialog dismissal, then use normal collision, facing, animation and chunk updates. Ignore manual movement, encounter rolls and nested triggers during the walk. Stop at the last legal tile on obstruction. Clear motion before dispatching one result, restore control even if no handler exists. Test all directions, bounds, occupied tile, chunk seam, flags, held input and a follow-up page. No teleport or live script pointer. Proof • scripts, world_player, encounter, stack, readcounter.

**P14 • Tooling · editor round trip · after P06.** Own Tools `src-tauri/src/lib.rs`, `ui/src/scriptPane.tsx`, global handler controls and editor tests. Use the same core diagnostics. Show page limits, permitted hooks and motion bounds. Open an isolated FX project, edit each new operation and battle text, save, reopen, compile and compare bytes with CLI output. Reject invalid contexts before export. Preserve unrelated map fields and existing local work. Proof • Tools app, UI, core and actual editor smoke.

**P15 • Producer · integrated candidate and fresh observation · after P12, P13, P14.** Reconcile the gameplay guide, affected `docs/game-design-spec/` chapters, controls and current test oracles. Search active source, editor help and player-facing text for capture, gauge and win-lure assumptions. Keep independent arena/test entry points building. Run §4 and package matched firmware, cart, clean save, checksum manifest and controls. Record human results separately from deterministic coverage. A playable candidate and a successful playtest are distinct milestones.

**Scheduling.** P01, P02, P03 and P06 can start after baseline. Use one owner at a time for `World.cpp`, battle dispatch, VM tables, Tools builder and the generated/AVR lane. P03 and P06 share builder integration, P08 and P11 share VM integration. Serialize those edits. Bring the scripted loop to review at P12 while movement and editor verification finish. Keep FB-4 out of this release.

## 4. Verification and handoff

### Integration contract

- P00 freezes a small fixture map and corresponding source data. P03 and P06 supply updated data and scripts for it before normal-world wiring. Keep the last working package available while the candidate moves across formats. P11 owns the combined normal-world switch. Never hand-edit generated opcodes, flags, headers, assets or binaries.
- Proposed global order from slot 2048 is `start, wild_win, defeat, trainer_win, chosen, refused, battle_open, draw_hit, draw_miss, draw_full, moved, blocked`. The existing eight-global assumption in Tools, fixtures and `tools/check-world-script-profile.cpp` must change together. Reject incompatible slot counts, unbound names and bad text references before packing. Exercise both the first and last global. World effects use the existing four-byte by-value terminal request where applicable.
- Reuse the 36-byte script text staging buffer. No retained slot pointers or second script buffer. Keep `ModeState.hpp` assertions for the 193-byte world overlay, ≤191-byte battle and 27-byte battle UI. Metadata reads belong at transitions. Prove idle frames, held buttons and redraws add no metadata reads.
- The recorded mirror-fix RAM log shows 27,232 / 29,696 bytes flash and 1,871 / 2,160 bytes project static RAM. That leaves 2,464 flash and 289 static before reserves. Rebaseline on P00. Spike the smallest end-to-end change in each budget-sensitive packet, record linked deltas and painted stack. Remove obsolete gauge/zone paths early. Stop for a measured trim before exceeding the project limits or eroding the reserve. Use [dev flow](../../dev-flow.md) and [repo instructions](../../../AGENTS.md).

### Commands for the implementer

Run in paired candidate roots. Use one build directory and AVR worker, preserve local edits and keep changed-input CLI builds local. Use ordinary shipping timing. Record exact inputs, pass counts, hashes and logs per packet. A skipped check is missing proof.

```sh
# From CreatureGathererTools for core changes
cargo test --locked -p cgfx-core
cargo build --locked --release -p cgfx-core --bin cgfx-tools
# For P14
cargo test --locked -p cgfx-app
npm --prefix ui test && npm --prefix ui run build

# From CreatureGathererFX in the paired workspace
export PATH="$PWD/../CreatureGathererTools/target/release:$PATH"
export BUILD_DIR="$PWD/build/reports/vxr9/lane"
export ARDUINO_DIRECTORIES_USER="$BUILD_DIR/empty-sketchbook"
mkdir -p "$ARDUINO_DIRECTORIES_USER"
export ARDENS="$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"
command -v cgfx-tools && test -x "$ARDENS"
make gen && make doctor && make verify-generated
make testvm && make test
make test-beta-area test-world-script-profile world-script-profile-check
make test-encounter-profile test-generated-libs test-pack-parity
make ram
# Example device spike and focused set. Substitute the packet's named suites.
make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_beta_area.ino
make fxtest-headless FXTEST_INOS="tst/fxdatatest/test_beta_area.ino tst/fxdatatest/test_readcounter.ino"
# Shared headers, fixtures or build contract changes
make fxtest-compile-all && make test-contracts
# Settled candidate
make final-gate ARDENS="$ARDENS" && make suite-report
```

### Release proof

1. With a clean save, visit the box before the guide. Verify no encounter, gift bypass or premature trainer. Save before and after the gift. Reload each checkpoint. Cancel a preview, return to the guide and confirm the bag still holds exactly one lure.
2. In three independent runs choose each starter once. Verify the other two are absent. Confirm a separate fresh input is needed to leave the box. Save and reload. Check party, HP, moves, empty slots and zero gift lures.
3. Show a scripted lesson in a real ordinary wild battle. Force a miss and a hit in deterministic tests, record enemy replies and prove the bag delta is exactly one, storage unchanged. Also win without GATHER. Return, spend the drawn lure, fill an empty party slot, use the recruit in battle, then test replacement with a full party. Prove no battle ending writes a new creature.
4. Exercise blocked movement, stale choice, capacity refusal, interrupted save, defeat and rematch. Beat the full-health boss, read the ending once, SAVE and reload. Verify party identity, HP, inventory, boss flag and no repeat gift or victory reward.
5. Package matching HEX, cart and clean save with SHA-256 for each. Use three fresh players and independent saves, controls only. Record times for guide, gift, starter, first GATHER attempt and result, first earned lure, second box choice, party change, new member action, boss, ending, SAVE and reload. Note exact missed cues, help and stalls. Record whether players can explain where lures and creatures come from unaided. Proposed pace measure is first **earned-lure recruit** by minute five, separate from the free starter. Retain the prior 15–20 minute target and two unaided completions out of three as evaluation goals. Report faster completions and probability-related delays honestly. Do not transfer old results to the new build.
