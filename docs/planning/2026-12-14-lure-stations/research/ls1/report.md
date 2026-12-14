# LS1 · Lure-station complete return visit and AVR cost

Bead: CreatureGathererFX-85t8.1 · isolated experimental candidate (shipping working tree unchanged).
Base revision: `0a2c917994c44a5adffbd783628b0bfc50610534` (firmware sources identical to `037c148` plus tracked `tst/fxdatatest/flag_operand.hpp`); repair round re-applied the candidate to this tree and rebuilt fresh control + candidate.
Tool identity: cgfx-tools `0.3.0+g78457294` (repo `784572940c4042c87dfc64c9f7bd00ea65ec117f`), sha256
`d00348d7aa558c5689b5f72ffb7d8af5c7ee346f0de147423c97639d4ff1c60f`.
Fresh control and candidate were built from separate `git archive HEAD` source copies plus allowlisted
generator inputs (`data/music/*.bin`, `fxdata/generated/*`, `fxdata/Sprites.txt`, `tst/fxdatatest/flag_operand.hpp`).
Lane: `BUILD_DIR=build/reports/mmgg/lane`; `ARDUINO_DIRECTORIES_USER=$BUILD_DIR/empty-sketchbook`;
`ARDENS=$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens`; cgfx-tools on PATH.
Retained: `candidate.patch` (applies `-p1` to a clean HEAD tree), `candidate.elf`, `candidate.hex`,
`control.elf`, `sha256.txt`, `logs/`. Source copies were removed after patch verification.

## Proven contract

### Two saved bytes, story-flag limit, wallet reservation
- v3 snapshot stays 64 B. `SaveFile`: `flags[6]` at wire offsets 2..7 (48 story bits = bits 0..47),
  `stationIdentity` at offset 8, `stationProgress` at offset 9; offsets 10..62 unchanged; `future[1]`
  at offset 63 remains reserved as the proposed wallet byte and validates for any 0..255 value.
- Identity byte = `(site_id << 5) | (lure_id + 1)`, site IDs 0..7 (LS1 fixture defines sites 0..1),
  lure IDs 0..23 (supported groups types 0..3 => lure IDs 0..11 in LS1 validation). Progress saturates
  at ready (12 in fixture). Both bytes zero = idle; identity 0 with progress != 0 rejected; unknown site,
  low-5 zero, unsupported lure (>11) and progress >12 rejected by host validator. Host helper also rejects
  a saved hold with no matching inventory count.
- Story flag limit enforced in candidate profile guard (`kMaxFlags = 48`, bytes 0..5); generated flag IDs
  0..4 fit; bit 48/56 would alias old flag bytes 6/7, now station bytes, so profile rejects them. Generated
  `FLAG_BIT_ARRAY` is currently 1 B (5 flags); `SaveController` copies `sizeof(FLAG_BIT_ARRAY)` into `flags[6]`
  with a static_assert bound, so a future 48-bit backing array (LS2/Tools) fits without wire change.
  Full 6-byte generated backing was not hand-edited in LS1.
- Station bytes are captured/restored explicitly beside the generated flags in `SaveController`; cache and
  held lure are rebuilt on load; all-zero legacy bytes mean idle.

### Local command encoding and widths
- Existing opcodes 0..23 (`End`..`Move`) unchanged. Planned append assignments: `Field=24` (`[24,source_id]`,
  payload 1), `Shop=25` (`[25,shop_id]`, payload 1), `Arena=26` (`[26,arena_id]`, payload 1),
  `Station=27` (`[27,site_id]`, payload 1, total 2 B), `IfStation=28` guard
  (`[28,site_id,phase,skip]`, payload 3, total 4 B). Phase values: 0 empty, 1 baited, 2 tracks, 3 ready,
  4 busy elsewhere; invalid site returns 0xFF (no guard match).
- `skip` equals the encoded byte length of the single guarded instruction (2 for `Station`, 1 for `Stop`).
- Critical allocation note: the current guard predicate is a contiguous range 14..19 (`IfFlag..IfStage`);
  it must NOT be extended contiguously to 28 because ordinary opcodes 24..27 precede `IfStation=28`.
  Candidate VM checks raw 28 explicitly before existing guards; candidate profile still rejects 27/28
  (fail-closed) until LS2 adds generated enum/parser/builder/profile support. Shipped scripts are unchanged
  and pass `world-script-profile-check`.
- Proven in host `ScriptVm::runLocal` tests and on device fixture slot
  `[2,9,2,8, 28,0,4,1,4, 27,0, 0]` (`if station 0 busy stop; station 0;`): guard-skip width + terminal request.

### Step timing
- `StepEvent::onStep` calls `LureStation::onManualStep()` before plant tick/encounter roll. `onStep` is
  invoked only from `WorldEngine::moveChar` on a completed manual tile step when `scriptSteps == 0`, so
  blocked movement, idle frames, dialogs, menus, combat frames, warps and scripted moves do not advance;
  the manual step that starts a battle is counted before `enterBattle()`.
- Fixture thresholds cached on activation/load (`tracks=6`, `ready=12`); saturation at ready. Boundaries
  5 baited / 6 tracks / 11 tracks / 12 ready proven host; device walk proves 4 -> save/reload -> 5/6/11/12
  including blocked box move and scripted move (steps stayed 4).
- Box stock `pocketProps` frames are placeholders until LS4: idle 4 (existing box), baited 0, tracks 1,
  ready 2 (GID 545 collision/face unchanged; plot GID 551 unchanged). Art direction remains LS4.

### Held inventory
- Placement leaves raw saved total unchanged and sets `item::setHeldLure(lure)`; `inventorySpendableCount`
  subtracts one for a matching lure. All existing display/filter paths are routed through spendable counts:
  `inventoryNonZeroCount`/`inventoryNthNonZero` omit held-only stacks, `InventoryMenu` draw uses
  `inventorySpendableCount`, LureZone picker list/count and `boxCommit` refusal use spendable filtering,
  `BattleFlow` gather-footer cache uses spendable post-grant count, and `inventoryTake` protects the hold.
  Raw counts remain only for stack-cap/full checks and save capture (`inventoryAdd` saturates at 99 including held).
- Successful station commit releases hold to its own `boxCommit` (single unit spent, visit cleared, hold
  released); refusal restores raw unit and hold so visit stays ready. Withdrawal/clear releases hold without
  adding an item. Host tests cover cap 99, 98 available, take refusing reserved unit, and raw-preserving
  withdraw.

### Offer cache and sequence controls
- Ready entry calls `LureZone::openStationOffers(lure)` reusing existing `gOfferSpecies/gOfferName/gOfferCursor`
  cache: one 3-byte offer triple read + three indexed24 creature-name reads = 4 transition FX reads declared
  with `transitionExact(4)`. Device real cart for lure ID 1 (type spirit, group 1) cached species [9,0,6]
  and nonzero names; reveal/choice/update frames reported 0 metadata reads. Commit validates cached
  lure/group/species and reuses existing `boxCommit` and chosen/refused globals only after commit attempt.
  Stable authored triples mean no reroll on skip/cancel/reload; no offer RNG seed stored.
- Sequence proven on device: empty station Place page (A confirms single compatible lure, B cancels) ->
  walk/save/load -> ready opens Reveal page -> A skip goes to Choice and consumes that edge (no selection) ->
  fresh A selects -> Confirm page -> B backs -> fresh A confirms -> exactly one lure spent, one record
  stored at slot 1 species 9, starter stays in party, regular recruit stays in COLLECTION -> chosen page;
  empty station after recruit leaves bag unchanged.

### Measured resource deltas (fresh same-source control)
| Whole image | Control | Candidate | Delta | Planning cap |
|---|---:|---:|---:|---:|
| Flash (B) | 28,026 | **29,160** | +1,134 | ≤29,184 (24 B under) |
| Static RAM (B) | 1,707 | **1,716** | +9 | ≤2,160 (444 B under) |
| Static free (B) | 853 | 844 | −9 | — |
| ELF sha256 | 4efd2d93… | 6f615e28… | — | — |

Painted stack (`test_stack`, Paint 0xC5, A01/AUDIO=0):
- Control: mode transition 657 B, save chain 591 B, menu chain 518 B.
- Candidate: mode 629 (−28), save 565 (−26), **station chain 509** (new painted coverage), menu 509 (−9).
- All ≥219 B minimum reserve. Device sketch static RAM: test_lure_station 2,030/2,160 (flash 28,208);
  test_stack 1,848/2,160 (flash 25,246); test_beta_area 1,899/2,160 (flash 28,428).
- Device frame timing (Ardens `test_lure_station`, overlay draw + commit frame; 52 fps budget 19,230 µs):
  place render 628 µs, reveal render 1,476/1,472 µs, choice render 1,480 µs, confirm render 1,428 µs,
  commit frame (World runMap + store/box commit + chosen hook) 1,672 µs. These timings exclude the world
  map/player render path (not timed here); control has no station frame to compare.

## Test and device evidence
- `make doctor`: READY (logs/doctor.log).
- Host `make test`: control 232,828 passed / 0 failed; candidate 233,129 / 0 (new/repaired LureStation suite
  305 checks: 219 contract/flags/save, 45 state/timing/busy/restore, 15 held inventory, 10 VM command
  widths, 16 held display/footer; net +301 because existing save-flag padding loops now iterate 6 flag
  bytes instead of 8).
  World host 346/0 both. `make testvm`: 946/0 both. `test-world-script-profile`: pass.
- Ardens: candidate `test_lure_station` 111/0 PASS (including held-direction opening-frame checks);
  `test_beta_area` 40/0 PASS (control also 40/0); `test_stack` candidate 15/0 PASS, control 12/0 PASS.
- `make ram`: control/candidate values above in logs/control-ram.log and logs/cand-ram.log.

## Repair round (reviewer CHANGES_REQUIRED)
1. **Held-lure accounting** fixed across existing paths: `inventoryNonZeroCount`/`inventoryNthNonZero`
   exclude held-only stacks; `InventoryMenu::drawInventoryMenu` draws spendable count; `BattleFlow` gather
   footer cache uses `inventorySpendableCount`; redundant held checks removed from LureZone list/count after
   shared filtering. Added host `LureStationHeldDisplayTest`: held-only stack excluded from bag rows,
   held raw-2 stack renders identical pixels to unheld raw-1 stack, and a gather hit with held loot shows
   raw 2 / spendable 1 / footer cache count 1.
2. **Host fixture body length** fixed to 9 bytes including terminating End in
   `LureStationCommandProfileTest` (slot[3]=9); host `make test` passes.
3. **Station modal opening-frame input** fixed: post-interaction guard now computes
   `modal = interactionDialogActive() || pickerOpen() || LureStation::openOverlay()` before both
   `input(world)` and `moveChar(world)`. Device journey opens the station with `RIGHT+A` (place) and
   `LEFT+A` (ready reveal) held edges and asserts motion step stays 0 and player stays on the face
   (111/0 pass); control-free sequence check is non-vacuous (old guard would start step 1).

Fresh repair measurements: control 28,026/1,707 (ELF 4efd2d93…); candidate 29,160/1,716 (ELF
6f615e28…, patch sha 9f3d92e4…, hex sha d333206f…). Flash delta +1,134 (24 B under 29,184 cap); static
+9. Painted stack candidate station/menu 509, save 565, mode 629. Device timings above. Repair round
elapsed clock 17:40:16–18:01 (~21 min).

## Limitations / substitutions / dependent-scope impact
- **LS1 reduced fixture** deliberately trims non-journey UI to fit the region cap: placement shows the
  first compatible lure's tier name only (no counts/multi-lure row selection or skipped-type name+action
  copy); no-lure/busy/early-status requests close without a dedicated view (phase/busy state still proven);
  explicit interactive status/withdrawal confirmation pages are deferred to LS3/LS6 (direct `withdraw()`
  API tested); reveal page is static and immediately skippable (no 52-frame/1 s animation or 48px fronts;
  LS7 owns); only one habitat fixture site pair (sites 0..1) with existing offer groups; no second-habitat
  triple fixture; stock text/box frames, no new art. LS4/LS6/LS7/LS8 scopes still need these pieces.
- Fixture substitutions: local station script bytes replace the packed chunk slot one-shot via an
  `FX_READ_COUNTER`-only World seam (global hooks still read real cart); `test_beta_area`/journey use
  seeded property window/RNG from existing beta fixture; journey uses real guide gift, starter picker,
  plant harvest, walk/step, save/load, box offer cache, boxCommit and store.
- No interactive human visual review or manual playtest; pixel legibility/dark cave contrast not claimed.
- Proven facts affect dependents: LS2 must append EventOpcode 24..28 and use an explicit guard list (not
  a contiguous range), enforce 48 story bits in Tools/generator and provide 6-byte backing if needed;
  LS3 must implement the interactive withdrawal/status pages and full saved-hold validation; LS6/LS7 must
  replace the reduced fixture UI/reveal with full picker/status/busy/no-lure copy and animated reveal;
  LS4 art must replace placeholder stock pocket-prop frames. Dependents remain unstarted/blocked.
