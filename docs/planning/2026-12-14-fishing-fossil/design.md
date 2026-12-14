# PROPOSED · Fishing and fossil acquisition after the first-beta baseline

**Status: PROPOSED design artifact for CreatureGathererFX-jp8.12.1.** Docs/design only. No maps,
contracts, code, beads, or shipping sources were edited. Choices below are proposals for
producer/owner adoption; no owner-gated claim is made. This design does not adopt retired November
fishing/Shellstone prose, does not invent currency, and does not replace the current box/gather
loop.

Date: 2026-12-14 · Scope: post-beta fishing and fossil acquisition layered on the accepted first
area (`first-beta`) and the PROPOSED seven-regions content contracts (A2 Shellstone Bay, A7 Fossil
Grotto). Current source facts are inputs; no implementation or build was run for this design.

## 1. Observed current constraints and reuse choices

- **First-beta and areas**: `data/beta-area.toml` owns the first-beta contract (x8..23, y0..11,
  hired starter/box/plant/boss). `data/beta-area.toml` has no field-source or fishing/fossil
  concept. The seven-regions design proposes `data/areas/<slug>.toml`, A2 Shellstone Bay
  (x24..47, y8..19) and A7 Fossil Grotto (x48..71, y32..43), with gated entry and ungated return.
  A2 has a jetty, non-walkable water and tide-exposed spiral fossils; A7 has a lake, non-walkable
  water and a four-tile ammonite landmark.
- **Maps/tiles**: 10-bit GIDs (1..1023). `maps/tiles.tsx` has 768 frames (GIDs 1..768); the
  approved Six Habitats atlas is the PROPOSED append source for GIDs 769..848. The packed property
  word and `TilePropertyWindow` use all six property bits (`walkable`, `water`, `plantable`,
  `lure_box`, `encounter`, `spare`); there is no spare tile-property bit for `fishable`/`fossil`.
  Decorative water or flowers never imply gathering, encounters, or field interactions.
- **Interactions/scripts**: local scripts are 128-byte records per chunk (`on face`/`on stand`)
  with 2048 chunk slots plus exactly 12 fixed global slots (2060 total). Existing opcodes are
  0..23 (`End`..`Move`); existing guards include `if flag`, `if !flag`, `if ok`, `if !ok`, etc.
  Existing interaction effects return an `EventRequest` consumed by World; there is no wild-battle
  or source-roll opcode.
- **Items/storage**: `item::lureId(type,tier) = type*3+tier`; inventory is 24 lure slots + 8
  consumable slots, stack max 99 (`item::Inventory`, 32 bytes in save). Water-group lures are
  inventory IDs **3, 4, 5** (type 1, tiers 0..2) via `item::lureId`, not the legacy LureZone packed
  byte. Consumable IDs 0..7 are existing `tonic..crystal`; only Heal is active in battle, and
  there are no new item IDs without changing the save layout. `KeyItems` is 8 bits (1 saved byte).
- **Acquisition/store**: the box transaction (`LureZone::boxCommit`) exchanges one lure for one
  stored record through `storeAddDetailed`; refusal (`CollectionFull`, `JournalBlocked`) restores
  the lure and changes nothing. Collection capacity is 128 slots, shared by every acquisition
  path. Party size is 3; field acquisition must not auto-install a party member. `StoreRecord` is
  8 bytes; full HP is encoded as `hpEncoded = 0`, exp is `levelExpThreshold(level)`, attack mask is
  `readCreatureMask(species)`.
- **Save v3**: `SAVE_VERSION = 3`, fixed 64-byte snapshot, wire offsets unchanged. `flags[8]`
  has bits 0..4 used; seven-regions proposes appending bits 5..11 for area bosses. `keyItems[4]`
  has runtime byte 0 only; plant stages/pairs/ticker are existing fields. There is no free
  arbitrary-byte field; `future[1]` is the reserved byte. Field actions propose **no new save
  fields and no new flags/key bits**.
- **Encounters/profile**: `fxdata/data/encounters.txt` authors 10-byte zone defs and 12-byte
  ten-slot tables; `cgfx-tools` expands them to fixed 16-byte per-chunk rows (32,768 B already
  allocated). Encounter/checker currently caps species at 31; placeholders 21/22 are forbidden;
  ids 32..63 require `ed7.2`. Current ordinary play uses the zone base table; GATHER draws lure
  rewards from the species draw pair. This design leaves encounters and GATHER unchanged.
- **Measured budgets supplied**: whole-image flash 28,038 B, static SRAM 1,708 B, cart
  `dist/fxdata.bin` 829,952 B; planning cap ≤29,184 B flash, hard ≤29,696 B; static ≤2,160 B;
  painted stack ≥219 B (including ~69 B ISR allowance), leaving ~1,146 B planning flash headroom
  shared with all seven-regions runtime work. Every resource-changing leaf needs a fresh
  same-source control and candidate measurement.

## 2. Shared field-acquisition model (PROPOSED)

Both fishing and fossil acquisition use one thin, data-directed **field source** interaction. Both
choose a **direct store result** (no battle) in this proposal: facing an authored interaction tile
and pressing a fresh A runs one source roll and commits at most one creature to the existing
128-slot collection. The alternative battle loop is an open decision below; it is not assumed.

### Why a new single VM opcode

Existing vocabulary cannot express this transaction:

- `train N` starts a fixed opponent-row trainer battle; trainers never gather and have no
  collection-store path.
- `picker`/`picker regular` opens the box offer picker; it cannot consume tiered water-lure bait
  or roll a field source.
- `plant`/`harvest` are plot-stage operations and hardwire the first-beta harvest item.
- `give_lure` grants a lure; `clear_lure`, `heal`, `warp`, `move`, `say`, flag and guard ops cannot
  perform a table roll plus collection transaction.
- `on step`/encounter tiles (or decorative water props) would require walkable water or a new tile
  property bit; water is non-walkable and all six property bits are occupied.

**Proposed opcode**: append `EventOpcode::Field = 24`, encoded `[Field, source_id]` with
`payloadWidth = 1`. It is legal only in local chunk `on face`/`on stand` bodies (rejected in global
hooks and battle-text profiles). Like `Train`, it is terminal and returns one by-value
`EventRequestKind::Field` with `a = source_id`; the VM does not perform RNG, inventory, or store
writes. Host compiler/profile validation checks the source id against the generated source count,
updates skip widths, and preserves all existing opcode values/widths. No new guard opcode, no new
global slot, and no change to the 12 global hook order/ABI.

World consumes `Field` once per fresh A after restoring motion, reads only the 4-byte source def
and one 12-byte source row at that transition (counted FX reads; never per-frame), resolves the
result, and queues one outcome page through the existing dialog queue. No new input mode is added.
Outcome text lives in `data/text/strings.txt` as generated fixed two-line pages (≤18 chars/line,
one page per result; copy is authored in the runtime leaf, cg-story/cg-gameplay per convention):
success for fish/fossil, need-water-lure, collection-full, and save-then-retry. Species is observed
in COLLECTION; dynamic name compositing is intentionally avoided for flash/cart economy.

### Fresh-input, refusal, and persistence freeze

- A fresh face-A edge triggers at most one action. The world is frozen while the outcome page is
  open; dismissing it requires a fresh A, and a held A cannot immediately trigger a second cast.
- Field actions do not call `onStep`: no encounter roll, no plant tick, no lure-zone change, and
  no movement step occurs.
- No battle, defeat, or escape timing exists in the direct-result baseline. A refused action
  leaves collection, bag, flags, party, and source state unchanged; the outcome page is the only
  effect.
- All state uses existing persistence: the collection write goes through `storeAddDetailed` (and
  its journal), and the bag is the existing save snapshot. There is no autosave and no new save
  field; explicit SAVE and existing journal/replay/refusal semantics apply identically to the box.
- No per-spot state, cooldown, or depletion flag is introduced. A reloaded save can attempt the
  same source again; the 128-slot collection is the finite limit.

### Source data format and ownership

Field sources are authored in the per-area contract as optional `[[field_source]]` entries using
the existing constrained TOML subset (tables, bare keys, strings, ints, int arrays):

```toml
[[field_source]]
id = 0                  # global stable source id; unique, no gaps 0..N-1
kind = "fish"           # "fish" | "fossil"
level_min = 4
level_max = 6
tier0 = [6, 6, 3, 6, 17, 6, 17, 3, 6, 14]   # ten species slots
tier1 = [6, 6, 17, 17, 24, 18, 6, 17, 24, 18]
tier2 = [7, 18, 24, 6, 17, 18, 7, 24, 18, 17]

[[field_source]]
id = 1
kind = "fossil"
level_min = 4
level_max = 6
tier0 = [3, 14, 15, 3, 14, 15, 9, 3, 14, 15]   # fossil uses row 0 only
```

Generator output is separate from `encounters.txt` and its fixed per-chunk row block:

- `fieldSourceDefs`: one 4-byte def per source in id order:
  `kind` (0 = fish, 1 = fossil), `tableBase` (uint8 table-row index), `tableCount` (uint8; 3 for
  fish tiers 0..2, 1 for fossil), reserved 0.
- `fieldSourceTables`: 12-byte rows `{species[10], level_floor, level_ceil}`. A fish source maps
  lure tier to `tableBase + tier`; a fossil source uses `tableBase`. This reuses the existing
  encounter table row shape and host row validation style, but not the encounter ABI or chunk
  rows.
- Caps: source ids 0..15 (planning cap; operand is u8), total table rows ≤255, levels 1..31,
  exactly 10 slots per row, fish requires `tier0..tier2`, fossil requires only `tier0` and rejects
  `tier1`/`tier2`. Species must be allowed by the current validator cap (≤31 now; 32..63 only
  after `ed7.2`), existing in creature/name/art support, and never placeholder 21/22.
- Initial authored sources are 0..3 (four sources, eight rows = 96 B tables + 16 B defs = 112 B
  generated); ids 4..15 remain reserved. Authority lives in
  `data/areas/shellstone-bay.toml` and `data/areas/fossil-grotto.toml`; generator/validator/profile
  ownership is `../CreatureGathererTools` (cg-tooling) as in W0-1/W0-3. No separate runtime path
  reads PNGs or TSX to infer a source.

Level resolution for both kinds: `level = clamp(partyAverageLevel(party), level_min,
level_max)`, where an empty party average 0 clamps to `level_min`; species slot uses one existing
production RNG bounded draw 0..9. Store record fields match box records (full HP `hpEncoded=0`,
`exp = levelExpThreshold(level)`, `attackMask = readCreatureMask(species)`). Host validates content;
firmware trusts generated ids/rows and only keeps real player-state checks (missing bait, full
collection, journal busy).

## 3. Fishing contract (PROPOSED)

- **Outcome loop**: fresh face-A on an authored fishing tile → World reads the fish source def
  and picks the highest-tier water lure present (inventory ids 5, 4, 3; `item::lureTypeOf(id)==1`,
  tier = `item::lureTierOf(id)`) → one source roll 0..9 from row `tier` → store the selected
  species at the resolved level through `storeAddDetailed` → one outcome page. There is **no
  battle and no gather/draw-pair roll** in the baseline; "cast → encounter → result" is the bite
  roll and direct collection store.
- **Failure timing**: if no water lure (ids 3..5) is present, no RNG or store write occurs and the
  need-water-lure page is queued. Otherwise take the chosen lure only after the species/level
  construction and immediately before `storeAddDetailed`; on `CollectionFull` or
  `JournalBlocked` restore that exact lure unit and leave collection unchanged (save-then-retry
  page for journal busy). Successful casts spend exactly one water lure; no cast has a damage or
  defeat outcome. Empty/all-fainted party is not a combat gate for a direct store (no battle is
  entered), but a normal post-beta game has a starter; the record is stored in COLLECTION and
  never auto-installed in the party.
- **Item/consumable and ownership contract**: reuse existing lure items only. Water lures IDs
  3/4/5 are renewable via existing sources (A2's proposed plant source item 4, and water-species
  GATHER draws item 5 in first-beta). No new lure type, consumable ID, key item, rod, or currency
  is introduced. Tier is the only equipment-quality axis; there is no separate rod/equipment id.
  No lure stack beyond 99, bag slots, collection slots, or save fields change.
- **World command**: local face record calls `field 0` (or `field 2` in A7); no flags are toggled
  and no global hook is involved. The face target is an explicit authored tile (e.g., water/jetty
  bank tile) with a reachable walkable dry access tile; water remains non-walkable. No TSX
  property is added.
- **Encounter/source table**: fish sources use three 10-slot tier rows with floor/ceil levels as
  above; every slot is one equally weighted RNG result (repetition is weight). Initial sources:
  - **0 · Shellstone Bay jetty** (`fish`, levels 4..6): `tier0` [6,6,3,6,17,6,17,3,6,14];
    `tier1` [6,6,17,17,24,18,6,17,24,18]; `tier2` [7,18,24,6,17,18,7,24,18,17].
  - **2 · Fossil Grotto lake** (`fish`, levels 14..16): `tier0` [6,6,17,6,17,18,6,24,17,18];
    `tier1` [6,17,18,24,7,17,18,24,17,18]; `tier2` [7,18,24,17,18,7,24,18,7,24].
  Shipping-safe ids only (≤31, no 21/22); target expansion water/fossil species (40..47, etc.)
  are added only after `ed7.2`.
- **Resource caps**: water-lure cost ≤1/cast; bag stack 99; collection 128 shared; output 12 B
  per source row, 4 B/source def; no save bytes; no per-frame reads.

## 4. Fossil contract (PROPOSED)

- **Outcome loop**: fresh face-A on an authored fossil/ammonite tile → World reads the fossil
  source def (`kind=fossil`, one row) → one source roll 0..9 → store the selected species at the
  resolved level through `storeAddDetailed` → one outcome page. No battle, no consumable, no
  equipment item, and no cast resource. "Scan/excavate → encounter → direct result" is the
  single roll plus collection store; the existing four-tile ammonite/tide-fossil landmark is the
  visible anchor.
- **Failure timing**: `CollectionFull` refuses with the full page; `JournalBlocked` refuses with
  save-then-retry; both leave collection and all other state untouched. There is no item refund
  because nothing is consumed. Source spots are repeatable on each fresh dismissed A; the
  collection cap is the finite limit. No party requirement or party install (same direct-store
  rule as fishing).
- **Item/consumable and ownership contract**: no new item, currency, key item, or consumable ID.
  Existing `Charge` consumables (IDs 6/7, essence/crystal) remain untouched and are **not**
  repurposed; no fossil-only inventory or save field is added. Reuse the box's collection record
  and refusal semantics only.
- **World command**: local face record calls `field 1` (Shellstone tide fossil) or `field 3`
  (Fossil Grotto ammonite), in the owning chunk's existing 128 B script slot. No new global, no
  flag writes, no TSX property bit; explicit scripted face target with walkable adjacent access.
- **Encounter/source table**: fossil sources use one 10-slot row (take `tier0` only; validator
  rejects tier rows):
  - **1 · Shellstone Bay tide fossil** (`fossil`, levels 4..6):
    [3,14,15,3,14,15,9,3,14,15].
  - **3 · Fossil Grotto ammonite** (`fossil`, levels 14..16):
    [14,15,3,9,14,15,3,14,15,9].
  Shipping-safe ids only; expansion fossil roster (e.g., 40,41,42,43,44,45,46,47,58,59,62) is
  gated on `ed7.2` and is not authored in the initial sources.
- **Resource caps**: 1 row (12 B) per fossil source, 4 B def; 0 items consumed; collection 128
  shared; no save bytes; no per-frame reads.

## 5. Resource caps and budget estimates (estimates labeled)

- **Hard/planning caps**: fresh whole-image flash target ≤29,184 B (hard ≤29,696 B), static
  ≤2,160 B, painted stack ≥219 B, from a fresh same-source control; current supplied baseline
  28,038 B flash / 1,708 B static / 829,952 B cart. Static/stack/whole-image are measured, not
  inferred from data size or static free bytes.
- **Data/cart**: initial 4 sources = 112 B generated tables/defs; 5 fixed outcome pages in
  `data/text/strings.txt` (each ≤2×18 chars; estimate ~0.2–0.5 KiB packed including existing text
  packing overhead); scripts are inside existing local chunk slots (zero-filled slots already
  allocated), not new map/script arrays. No fixed 32,768 B encounter row growth; no new GID frames
  beyond approved W0-2 tiles. Confirm exact packer/cart ceiling in the pack leaf; this is an
  estimate, not a measured result.
- **Flash**: thin shared opcode/decode + source def/row read + store transaction + outcome queue,
  plus two small kind branches: planning estimate **~500–850 B** for the full slice (fossil-only
  first slice likely ~300–500 B; fishing add ~150–300 B). This consumes a large fraction of the
  ~1,146 B headroom shared with seven-regions W0-4/W8 runtime work. Implement as the smallest
  measured end-to-end slice first; stop and file a bounded trim if combined cap fails. No
  duplicate box/store code or new dialog/modal subsystem; reuse the existing transaction helpers
  where measurement proves it cheaper.
- **Static/stack**: aim for **0 new persistent file statics** (resolver reads rows at transition
  and reuses caller locals); local estimate +12 B source row + 8 B `StoreRecord` + small request
  locals (stack delta to be measured raw/effective). Run `test_stack` with the touched device
  suite; do not claim fit from static bytes.
- **Save/bag/collection/source limits**: save v3 64-byte snapshot and offsets unchanged (0 new
  bytes); bags unchanged (24 lures ×99, 8 consumables ×99); collection 128 records shared;
  journal 256 records/one sector; 4 initial source ids of 16 cap; table rows 8/255; species ids
  ≤31 shipping / ≤63 after ed7.2; GIDs 10-bit ≤1023; local script slot ≤128 B; outcome pages
  ≤6 per reachable path and one page here.

## 6. Bounded dependent leaf tasks (PROPOSED, bead-ready splits)

Symbolic ids are proposals; the producer files/links actual beads. Ownership follows
`docs/agent-roles.md`; runtime AVR/save/opcode/resource slices are Sol-led for high-risk work with
independent review before landing, while bounded tables/tests/docs/native tooling may be Flash
after the contract is pinned. All shared map/contract/generated edits serialize in one lane.

| Leaf | Owner / paths | Deliverable | Depends on | Acceptance / exact standard checks |
|---|---|---|---|---|
| **FF-1** Source contract, validator, and profile/compiler tooling | cg-tooling (`../CreatureGathererTools` core + generator/compiler/profile); FX generated output only via `make gen` | Extend area TOML reader/validator with `[[field_source]]` schema/negative checks; emit `fieldSourceDefs`/`fieldSourceTables` + `fxdata.h` constants; add `Field` opcode 24 to tooling/profile, local-only validation, payload width/skip profile checks; preserve existing opcodes/scripts byte-identically. | This design adopted; seven-regions W0-1/W0-3 foundation landed or this leaf folds the field additions into those contracts. | `cargo test --locked -p cgfx-core`; Tools profile/validator tests; negative cases (bad kind, wrong 10 slots, fish≠3/fossil≠1 rows, placeholder 21/22, species cap violation, duplicate/gap source id, tableBase overflow, `Field` in global/battle body); existing beta/encounter/script profile fixtures unchanged. |
| **FF-2** Runtime thin slice A: `Field` opcode + resolver + collection transaction + fossil + outcome page | Runtime AVR owner (Sol-led; `src/vm/`, `src/engine/world/`, `src/item/` only if proven; generated `src/vm/opcodes.hpp`/`src/fxdata.h` via `make gen`; `data/text/strings.txt` copy) | Add terminal `Field` request and World consumer; read source def/row at transition; resolve fossil direct result; reuse box store record/refusal; fresh-A/dialog freeze; fixed outcome pages. No new save/flags/global/party install. | FF-1; seven-regions W0-4 measured baseline sequencing/lane (shared flash budget). | Fresh same-source control ELF vs candidate; thin end-to-end fossil path; `make test`, `make testvm`, `make test-world-script-profile`, `make world-script-profile-check`, focused existing device suite; `test_stack`; whole-image flash/static/stack recorded and within caps. |
| **FF-3** Runtime slice B: fishing bait tier + refund/refusal | Runtime AVR owner (Sol-led; `src/engine/world/`, generated data via FF-1/FF-6) | Add fish branch: highest-tier water lure selection, tier row, consume/restore around storeAddDetailed, missing-lure/refusal pages; keep fishing/fossil shared path minimal. | FF-2; FF-1. | Additive fresh control/candidate measurement; host tests for all tiers/missing/full/journal; `make test`, `make testvm`, `make test-beta-area`, focused device suite and `test_stack`; stop/trim if combined cap fails. |
| **FF-4** Shellstone Bay authoring | cg-world (`data/areas/shellstone-bay.toml`, `maps/world_map.json` A2 region/chunks; serial with W2-A) | Author sources 0 (jetty fish, levels 4..6) and 1 (tide fossil, levels 4..6), explicit face scripts `field 0`/`field 1` on accessible targets using W0-2 GIDs, dry reachable access tiles, no new props/flags; validate script slots/pages. | Seven-regions W0-2 tiles; W2-A Shellstone authoring (or coordinate in same authoring sequence); FF-1 schema. | Host area validator: source ids/rows/species/levels, face target adjacency/walkable route, chunk slot ≤128 B, GIDs ≤1023/TSX props explicit, no first-beta changes; packed reachability check in FF-6. |
| **FF-5** Fossil Grotto authoring | cg-world (`data/areas/fossil-grotto.toml`, `maps/world_map.json` A7 region/chunks; serial with W7-A) | Author sources 2 (lake fish, levels 14..16) and 3 (ammonite fossil, levels 14..16), explicit face scripts `field 2`/`field 3` at lake edge and four-tile ammonite landmark with dry access; no new props/flags. | W0-2 tiles; W7-A Fossil authoring (or same sequence); FF-1 schema. | Same host checks as FF-4 for A7; non-walkable water/lake preserved; landmark/face target accessible; GIDs/TSX explicit; beta unchanged. |
| **FF-6** Generated data + packed/profile integration | cg-tooling + cg-world (generated outputs via `make gen`; one generation lane) | Regenerate `fxdata` sources/constants for sources 0..3 from FF-4/FF-5; pack; extend/validate packed profile and chunk map reachability so every field face has access and every `Field` operand names a packed source; verify cart/image growth. | FF-1, FF-4, FF-5. | `make gen`, `make verify-generated`, `make test-manifest`, `make test-generated-libs`, `make test-pack-parity`, `make encounter-profile-check`, `make encounter-packed-profile-check`, `make world-script-profile-check`, `make test-beta-area`; fresh generated diff leaves first-beta rows/bytes unchanged; cart size and packer ceiling confirmed; cleanup staging. |
| **FF-7** Permanent host/device integration proof | Runtime-test owner with cg-world/cg-tooling (host `tst/`, device `tst/fxdatatest/`, Makefile list wiring) | Permanent host unit cases for source validation/VM/runtime (including fresh-A, dialog hold, missing lure, tier selection, full/journal refund, reload persistence, box/gather regressions); add `test_field_source` device suite to existing fxtest selection. | FF-2, FF-3, FF-6. | Host cases run by `make test` (and existing VM/profile targets); `make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_field_source.ino`; `make fxtest-headless` includes the new suite; `test_stack` included; settled `final-gate` run by orchestrator after edits settle; no worker closure. |
| **FF-8** Expansion roster follow-on (not initial shipping) | cg-world + cg-tooling + cg-art/runtime validation owner | Add species 32..63 target water/fossil rosters to sources 0..3 only after ed7.2 raises encounter/checker cap and supplies battle/collection name/art support; preserve source ids/table layout. | `CreatureGathererFX-ed7.2`, FF-1, FF-6/FF-7. | Validator/source tests at expanded cap, battle/art/name support check, regenerated pack/manifest/profile checks; no placeholder 21/22; fresh resource measurements if runtime paths change. |

Dependency sequence: **FF-1 → FF-2 → FF-3 → FF-7** and **FF-1 + W0-2 + W2-A/W7-A → FF-4/FF-5 →
FF-6 → FF-7**. FF-8 is blocked on `ed7.2`. FF-2/FF-3 must be sequenced against W0-4/W8 so one
fresh control covers the combined image rather than each leaf assuming the same 1,146 B headroom.

## 7. Invariants preserving first-area and beta behavior

1. `data/beta-area.toml` and all first-beta bounds, coordinates, starter/box/plant/item 1, allowed
   species, five encounter tables/levels, boss row 24/species 31/level 8 and `flag_beta_complete`
   remain unchanged. No field source or field face is added inside first-beta bounds.
2. Existing flags 0..4 and proposed area flags 5..11 keep ids/meanings; field actions allocate no
   flags or key bits and never renumber flags. `SAVE_VERSION=3`, 64-byte snapshot, wire offsets,
   and zero-extension rules remain fixed; no new save fields.
3. Existing 12 global hooks keep their order/indices and content; no 13th global slot. Local
   chunk scripts remain ≤128 B; existing scripts/compiled bytes stay unchanged except additive
   area chunks. New opcode 24 is append-only and old opcode semantics/guards/widths remain.
4. Existing GIDs 1..768, `maps/tiles.tsx` properties, and approved W0-2 additions remain the only
   tile authority; no new property bit, no change to `TilePropertyWindow`/10-bit GID packing, no
   inference from PNG/flower/water decoration. Existing encounter zone/table ABI, packed 16-byte
   chunk rows, GATHER draws, lure-zone behavior, and box offer math remain unchanged.
5. Collection remains 128 slots and box/party semantics unchanged; field direct results never
   install a party member or alter starter/box flags. Refusals leave bag/collection/party/flags
   byte-identical; successful orders match box record encoding. First-beta wild_win/defeat/trainer
   behaviors and gathers are unchanged.
6. No new tile property/global/opcode behavior is assumed in content validation without Tools
   generator/profile changes; WFC studies and decorative art do not prove routes or interactions.
   All existing first-beta/area host and device suites remain green before a field leaf lands.

## 8. Risks and pitfalls to pin in implementation leaves

- **Flash/cart headroom**: ~1,146 B planning flash headroom is shared with seven-regions runtime
  work; ~500–850 B estimate can blow the cap when combined. Measure a fresh control and thin
  candidate; do not add a new UI mode or duplicate transaction logic; stop and file a bounded trim
  if combined budgets fail.
- **Opcode/profile coupling**: `opcodes.hpp`, compiler, skip widths, packed script profile, and
  `fxdata.h` generation are one ABI surface. Append only; reject `Field` in globals/battle bodies;
  update generator/profile tests while keeping existing compiled scripts byte-identical; never
  hand-edit generated files.
- **Persistence/refusal**: bag snapshot vs collection journal timing is subtle. Take/restore the
  exact water lure unit around `storeAddDetailed`; refusal must not consume bait or write
  partial state; `JournalBlocked` requires SAVE-and-retry, CollectionFull does not. Do not add
  autosave or `future` save use.
- **Data/table compatibility**: source tables are separate from `encounters.txt`; do not widen or
  repurpose the 16-byte per-chunk encounter rows, the zone sentinel layout, or the draw-pair
  rewards. Host validator must reject wrong row counts, duplicate/gap ids, level/species out of
  caps, placeholders 21/22, wrong fossil tier keys, tableBase overflow, and source ids outside
  packed defs.
- **Species/art/economy**: ids ≤31 only initially (17/18/24/7 are shipping-safe targets; check
  name/collection/battle support in the leaf), expansion 32..63 gated on `ed7.2`. No new items or
  currency; do not repurpose Charge consumables or legacy LureZone packed IDs. Unlimited fossil
  scanning and water-lure-gated fishing differ in pacing; collection cap 128 fills over time.
- **Map/interaction proof**: source face target must have a reachable walkable dry adjacent tile
  and no collision/trigger conflict; scripts share chunk slots; WFC/decorative tiles are not
  proof. Validate packed collision reachability from entries with required flags, not just JSON
  shape or pixels.
- **Stack/time**: 12 B row + 8 B store record + dialog/outcome locals can cost painted stack even
  with zero statics; run `test_stack` alongside the device suite. No per-frame FX metadata reads;
  source/table/name text reads only at the action transition.
- **Text/pages**: fixed outcome copy must fit 2×18 chars, one page, no blank/overlong lines, and
  not displace existing area scripts under the ≤6-pages-per-path rule; generated text/profile
  validation catches regressions.

## 9. Open creative decisions (max 3, PROPOSED)

1. **Battle vs direct result**: baseline proposes direct store results for both kinds (lowest
   flash and no battle-result ABI change). Alternative: fishing casts enter a wild battle and
   award the fish on victory (needs battle-result acquisition hook/extra AVR and defeat/escape
   rules); fossil could similarly use a wild encounter. Owner direction needed before FF-2/FF-3.
2. **Cost and equipment progression**: baseline proposes no rod/tool item; fishing consumes the
   highest-tier water lure (ids 5→4→3) and tier selects the source row; fossil is free but
   collection-limited. Alternatives: one-time key-item rod/scanner with key/tier upgrades, a lure
   picker for bait choice, or a Charge-consumable fossil cost. These change UI, flash, and
   gating; choose before content authoring.
3. **Spot repeatability and persistence**: baseline proposes repeatable face-script spots with no
   per-node state. Alternative: finite one-time fossil/tide nodes or cooldown fields using spare
   flags (or future save revision), which changes save/flag budget and route replayability.
   Choose before FF-4/FF-5 and before any flag allocation.

## 10. Verification scope of this design

This was a read-only design pass. Inspected: `bd show CreatureGathererFX-jp8.12.1`,
`data/beta-area.toml`, `fxdata/data/encounters.txt`, `maps/tiles.tsx`, `maps/world_map.json`
(header/scripts excerpt), `src/item/*`, `src/engine/world/*` (`World.cpp`, `StepEvent.*`,
`Encounter.*`, `LureZone.*`, `TileProps.hpp`, `TilePropertyWindow.hpp`, `Chunk.hpp`),
`src/vm/ScriptVM.*`/`opcodes.hpp`, save/store headers (`SaveFile.hpp`, `StoreRecord.hpp`,
`Compaction.*`, `SaveController.cpp`), `data/consumables.csv`, `data/text/strings.txt`,
`data/json/creatures.json`, `docs/overworld-habitats.html`, and
`docs/planning/2026-12-14-seven-regions/design.md`. No tests, compiler runs, map edits, contract
edits, or owner-gated decisions were performed; implementation children remain open.
