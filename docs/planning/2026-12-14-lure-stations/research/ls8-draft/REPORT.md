# LS8 prep draft · first-town station content

Status: READY-FOR-INTEGRATION-DRAFT (PREP). No shipping files edited, no bead claimed/closed,
no `make gen`, no AVR/device lane. Tool revision: `cgfx-tools 0.3.0+gf8a71965`
(sha256 `c8b842213370e0ccf8c0acea3fb509e92a765feca12d3d7a9e354c185bb748f3`,
CreatureGathererTools HEAD `7dbf24d`, LS2 schema commit `5628c7a`).

## Artifact paths

- Isolated candidate project: `build/reports/vxr9/85t8/LS8-draft/candidate/`
- Verbatim authored content: `build/reports/vxr9/85t8/LS8-draft/authored-content.txt`
- Compiled row/record hex: `build/reports/vxr9/85t8/LS8-draft/row-bytes.txt`
- Shipping-vs-draft patches: `beta-area.patch`, `world_map.patch`
- Logs: `logs/` (CLI, determinism, profile check, world-validate, hashes, tool identity)

## Authored content (summary; verbatim in `authored-content.txt`)

- `data/beta-area.toml` (append-only; shipping sha `6190da9e…`, draft sha `c7507d48…`):
  - five `[[labels.creature]]` display-width rows for species 9/10/12/13/14 (canonical
    bell/ember/hedge/cloud/rock; required by the LS2 station validator);
  - `[[station]] id=0 x=9 y=2 habitat="town" tracks=6 ready=12 frame_base=4 reveal="visitor"`
    with ordered groups type0 `[9,0,6]`, type1 `[6,3,9]`, type2 `[0,13,9]`, type3 `[3,14,9]`.
- `maps/world_map.json` (shipping sha `71742b9e…`, draft sha `002bb0b6…`): exactly four
  script strings replaced (ids 15 box, 10 guide, 24 refused, 28 draw_hit). All unrelated map,
  NPC, collision, encounter, WFC, stamp and tileset bytes preserved.
- Immediate starter preserved: box script keeps `if !flag_started picker starter;` before
  `station 0;`. `Rewards.offerSpecies` is byte-identical (starter triple + current regular trios).
- Cues/waiting/refusal: guide teaches lure → 6 steps → return by 12; `on draw_hit` teaches
  set/return; `on refused` states the visit is kept; busy-elsewhere text authored per design.
  All says ≤18 glyphs/line and ≤3 pages on any path (queue cap 6).

## Validation (host only)

1. `PATH=<Tools>/target/release:$PATH cgfx-tools --project cgfx-project.json` from the candidate
   → rc 0, no diagnostics. (`logs/cli-project.log`)
2. `… --emit-fixtures` → rc 0; emitted `stations.txt`, `station_data.hpp` and all other
   generated/fixture files. (`logs/cli-project-fixtures.log`)
3. Determinism: re-ran generation and byte-compared all outputs; every payload artifact is
   identical. Only `manifest.json` differs, and only in its `generated_at` timestamp.
   (`logs/determinism.diff`, `logs/generated-*.sha256`)
4. `world-script-profile-check` (compiled from `tools/check-world-script-profile.cpp`, run on the
   candidate `scripts.bin`/`text.bin`) → `world-script-profile: 2060 slots (2048 local + 12
   global), event profile valid`, rc 0. (`logs/world-script-profile-check.log`)
5. Deterministic compiled row: `00 09 02 06 0c 04 00 0f 09 00 06 06 03 09 00 0d 09 03 0e 09`.
   Box face record (chunk 1): `02 09 02 22 0f 00 04 04 01 01 00 08 0f 00 04 01 04 0f 00 10 01
   15 1c 00 04 04 01 01 00 09 1c 00 04 01 04 1b 00 00` — IfNotFlag gift Say; IfNotFlag gift Stop;
   IfNotFlag started PickerStarter; IfStation busy Say; IfStation busy Stop; Station 0; End.
6. Fixture parity: only `tst/fxdatatest/generated/station_data.hpp` differs from the shipped
   fixture set; `rewards.txt` and `flags.hpp` are byte-identical to shipping.
7. Both integration patches pass `git apply --check` against the current shipping tree
   (read-only check; nothing applied).

## Integration checklist (after LS7 lands)

1. Apply `beta-area.patch` to `data/beta-area.toml` (append labels + station block; re-check the
   file did not gain conflicting station/label rows).
2. Apply `world_map.patch` to `maps/world_map.json` (replace script ids 10/15/24/28; the JSON is
   otherwise byte-identical).
3. Confirm the map face at (9,2) is still GID 545 and the station script still opens `station 0`.
4. Run the full shipping lane: `make gen`, `make verify-generated`, `make test-manifest`,
   `make test-pack-parity`, `make test-world-script-profile`, `make world-script-profile-check`,
   `make test-beta-area`, `make testvm`, `make test`, `make final-gate`, `make suite-report`.
5. Expect regenerated `stations.txt` sha `333439e8…` and `station_data.hpp` sha `69a1ba3b…`
   if LS7 adds no map/text content; re-verify `scripts.bin`/`text.bin` after LS7 and record the
   final hashes. Do not hand-edit generated files.
6. Expect `dialogPanels.bin` to change: it is baked from the new text pages. Record the new hash.

## Divergences / limits

- **LS6 report absent**: `build/reports/vxr9/85t8/LS6/report.md` does not exist yet (LS6 in
  flight). 6/12 thresholds and frame base 4 were verified against shipped LS6 source
  (`LureStation.hpp` `TRACKS_STEPS=6`/`READY_STEPS=12`, `boxFrame()` = `4+phase`) and the LS6
  fixture row site0 6/12, plus the LS1/design contract. Re-check when the LS6 report lands.
- **`world validate` blocked (Tools gap, not content)**: `cgfx-tools world … validate` on the
  copy fails `WORLD_SCRIPT_COMPILE_FAILED: … station 0 requires an authored station table` even
  though the copy's TOML contains it. Cause: `crates/core/src/world/snapshot.rs` eagerly calls
  `compile_scripts(&map)` / `compile_event_scripts` with a default `EventBuildContext`, so the
  snapshot path does not pass the station table (the `--project` generation path does, and passes).
  Route/landmark static validation must wait for a Tools fix; flag to cg-tooling/producer.
- The busy-elsewhere message is unreachable while only site 0 exists; it is authored for the
  fixture's second habitat but shipping stays one-site (task requirement).
- `on refused` is a shared global also reached by the pre-station starter picker. Its new
  "Your visit is kept" page describes the station commit; a starter-only refusal (party/journal
  edge) would read slightly broadly. No separate station refusal hook exists in LS6.
- The station status/ready page ("Lure Set"/"Fresh tracks") is firmware-owned (LS6/LS7 overlay);
  this draft supplies content text only and does not edit firmware or text tables.
- No manual visual review, no GUI editor launch, no AVR build, no device suite. Those remain in
  the LS8 acceptance lane after integration.

## Storage / time

- Draft + evidence size: candidate project ≈3.6 MB; free disk 39 GiB.
- Active wall time: unmeasured (session start clock unavailable).
