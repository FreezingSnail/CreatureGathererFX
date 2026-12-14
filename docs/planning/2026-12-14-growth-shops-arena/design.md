# PROPOSED · Broader growth, shops and arena after the shipped one-area beta

**Status: PROPOSED design artifact for CreatureGathererFX-jp8.12.3.** Docs/design only. No source,
maps, contracts, code or beads were edited; no build or test was run. Choices below are proposals
for producer/owner adoption. Budget/headroom numbers are estimates unless marked measured; the only
measured facts are the packet-supplied baseline and inspected source formats.

Date: 2026-12-14 · Scope: post-beta growth beyond six evolution edges and exact-XP/no-auto-learning,
a first coin economy, and a shipping arena mode layered on the accepted `first-beta` contract, the
PROPOSED seven-regions content contracts (A5 Market City), and the PROPOSED fishing/fossil design
(which reserves opcode 24 `Field`). Current source facts are inputs, not implementation results.

## 1. Observed current constraints (inspected)

- **Growth/evolution**: `src/creature/Evolution.hpp` resolves explicit edges from three parallel
  packed arrays (`evolutionSource`, `evolutionTarget`, `evolutionLevel`); declaration order is
  permanent ABI. `data/beta-area.toml` authors exactly six edges: 0→1@8, 1→2@16, 3→4@8, 4→5@16,
  6→7@8, 7→8@16. `BattleFlow::awardWildXp` grants `8 * foeLevel` to each living occupied party
  member, derives level from stored cumulative exp (cubic `levelExpThreshold`, cap level 31), and
  applies evolution by rewriting `StoreRecord.id`, adopting the target species authored
  `attackMask` (`readCreatureMask(target)`) and recomputing stats while preserving exp, slot and
  missing HP. `storeEvolve(slot)` performs the same in-place rewrite on collection open/assignment
  when stored exp already qualifies; a refused `storeWrite` leaves the record unchanged and
  retryable. `data/json/creatures.json` carries `evelevel`, `evolves_to` and per-species `moves`
  for all species (some later species have `evelevel > 0` with no authored edge yet).
- **Moves**: there is no move-slot list. `Creature.attackMask` / `StoreRecord.attackMask` is a
  folded 5-bit set (bits = earth/fire/plant/spirit/water; 0 = WAIT/no usable attack). The three
  spare `StoreRecord.reserved[3]` bytes were reclaimed from retired `moves[4]` and must stay 0.
  There is no per-level learnset table, no PP per move, and no automatic move learning.
- **Save/store**: `SAVE_VERSION = 3`, fixed 64-byte snapshot, wire offsets pinned by `static_assert`
  (`flags` 2, `partySlots` 10, `partyHP` 13, `plantStages` 16, `plantPairs` 24, `plantTicker` 26,
  `lures` 27, `consumables` 51, `keyItems` 59, `future` 63). `flags[8]` bits 0..4 are used
  (`flag_beta_complete`, `flag_door`, `flag_gift`, `flag_lesson`, `flag_started`); seven-regions
  proposes bits 5..11. `keyItems[4]` uses runtime byte 0 only; bytes 1..3 are canonical zero
  extension. `future[1]` is one reserved byte. There is **no currency field**. `StoreRecord` is
  8 B, collection capacity 128, party max 3; inventory and party HP are snapshot fields, store
  records use the 256-record/one-sector journal; saves are explicit, no autosave.
- **Items**: 24 lures (`type*3+tier`, 8 types × 3 tiers, stack max 99), 8 consumables (ids 0..7:
  Heal 16/32/64, Cure 1/2/3, Charge 16/32; only Heal is active in battle per prior design),
  8 key-item bits (one saved byte). No shop exists; A5 Market City's shop front is
  dialogue-only in the seven-regions design. No prices exist in data.
- **Arena**: `src/engine/arena/` (`ArenaDemo`, `ArenaView`, `ArenaNavigation`, `ArenaCatalog`,
  `ArenaTypes`) is landed but compiled to empty in shipping except tests: it is guarded by
  `CGFX_ARENA_DEMO`/`TEST`/`FX_READ_COUNTER`. The opt-in `make arena-demo`/`arena-package` build
  adds `-DCGFX_ARENA_DEMO -DCGFX_DUEL_BATTLE` (flash budget 29,184 B) and boots straight into a
  random preset 3v3 from `data/arena-demo.toml` (three level-31 preset player teams, five
  opponent teams via `data/arena.csv`); `finishBattle` re-rolls and loops forever; there is no
  world entry, return, player-party use, reward, persistence or save interaction. Under that
  define, `BattleSession` also substitutes demo persona/rate reads for trainer rows. `ArenaUiState`
  is 24 B, `ArenaContext` 2 B, `GameState_t::ARENA` exists, and `ModeState`'s union is sized by the
  193 B world arm. `ArenaView`/`ArenaNavigation` are the reusable UI/navigation pieces; the preset
  random-team demo bootstrap is not a shipping arena contract (and retired rental-menu contracts
  must not be revived).
- **Scripts/opcodes**: 2048 local chunk slots × 128 B + exactly 12 fixed global hooks (2060);
  shipping opcodes are 0..23 (`End`..`Move`); fishing/fossil proposes append-only `Field = 24`.
  Global hooks are fixed order/ABI; locals are `on face`/`on stand`, warps only on face/stand/
  defeat. No shop or arena opcode exists.
- **Measured baseline/budgets**: packet-supplied whole image 28,038 B flash / 1,708 B static
  (452 B static free), painted stack not supplied here, cart `dist/fxdata.bin` 829,952 B. Bead
  caps: planning flash ≤29,184 B (512 B reserve), hard ≤29,696 B, static ≤2,160 B, painted stack
  ≥219 B including ~69 B ISR (~150 B effective reserve). Planning flash headroom is **1,146 B
  total**, already shared with fishing/fossil (~500–850 B estimate) and seven-regions runtime
  W0-4/W8. Every resource-changing leaf needs a fresh same-source control ELF and candidate
  measurement in the single lane (`build/box-adoption-gate`, reports under its `reports/`).

## 2. Growth design (PROPOSED)

### 2.1 Later evolution prerequisites

- **Contract**: add one post-beta growth contract `data/growth.toml` (same constrained TOML
  subset as area contracts) holding only additions; `data/beta-area.toml`'s six edges remain
  authoritative and are never duplicated or rewritten. New edges are explicit rows
  `[[evolution.edge]] from_id, to_id, level` for species beyond the beta six, authored from
  `data/json/creatures.json`'s `evelevel`/`evolves_to` (no id-adjacency inference). Validation:
  level must equal source's authored `evelevel` (non-zero), target exists and has battle/name/art
  support under the current species cap (≤31 now; 32..63 only after `ed7.2`), no duplicate
  source, no self target, no cycles, no edge overriding a beta source id 0..8, no placeholder
  species 21/22. Generated arrays append after the beta six in stable authored order; 3 cart
  bytes per edge, zero new runtime code.
- **Frozen prerequisite semantics for this slice**: level threshold only. No item, currency, flag,
  location, time-of-day or friendship prerequisites; no mega/forme/branch choice; one target per
  source. Evolution continues to fire only on the two already-accepted transitions (wild-win XP
  award and collection open/assignment via `storeEvolve`), with the existing refusal/retry rule.
  Trainer/arena battles do not award XP and therefore never evolve anything. No evolution prompt
  UI is added; evolution remains automatic on the transition.
- **Interaction with moves**: on an evolving transition the target species authored kit remains
  authoritative (existing rule replaces `attackMask` with `readCreatureMask(target)`). Learn rows
  (below) for the pre-evolution species/level are not also applied on that transition; any learn
  row for the target at that level is applied after the kit adoption.

### 2.2 Move learning and replacement

Baseline keeps the 5-bit type mask model (no per-move slots, no PP, no `StoreRecord` bytes):

- `data/growth.toml` adds optional `[[learn]]` rows `{species, level, move}` where `move` is one of
  the five duel types (bit 0..4) and `level` is 2..31. Validation: species exists and in cap, move
  in range, no duplicate (species, level, move), no zero/empty mask row, rows sorted by
  (species, level) into generated packed rows read only on growth transitions (never per frame or
  per step; counted as a transition FX read like evolution).
- **Trigger**: a living party instance whose derived level rises on `awardWildXp`, and an accepted
  `storeEvolve` open/assignment transition at that derived level, apply every learn row for its
  (post-evolution) species with `level <= derived` whose bit is not already set. Already-known bit
  = no change. If adding a bit would exceed `MOVE_MASK_CAP = 4` bits (species 31 already has 4;
  all authored masks are ≤4 bits), deterministically drop the lowest-numbered set bit, then add
  the new bit. Empty/0 masks never occur for a valid species. The resulting mask is written in the
  same `StoreRecord` write/refusal as the level/evolution change, so a refused write leaves the
  accepted record byte-identical and the learn stays retryable.
- **Not in baseline**: learn-move prompts/replacement menus, per-move PP counters, TMs, move
  deletion, relearner NPCs, `StoreRecord.reserved[3]` use. The live party `Creature.attackMask`
  and stored `StoreRecord.attackMask` stay the single authority; no save bytes change.
- **Optional later data-only learn rows**: rows can also represent evolution capstone moves via
  the target species kit; no code branch per species.

## 3. Shop economy design (PROPOSED)

- **Currency**: one unsigned byte `coins` with `COIN_MAX = 255`, placed at existing
  `SaveFile.future[0]` (offset 63), renamed in source to `coins`; `SAVE_VERSION = 3`, 64-byte
  snapshot and all wire offsets unchanged. Existing v3 saves decode `coins = 0` (the byte was
  required zero). This is a wire-semantics change for byte 63 requiring explicit save-contract
  test updates and independent Sol review; `keyItems[1..3]` stay canonical zero extension.
- **Sources and sinks**: the only coin source is arena first-win rewards (§4); the only sink is
  the A5 Market City shop. First-beta grants no coins and contains no shop, so first-beta save
  payloads remain functionally identical (byte 63 remains 0). No selling, no new item IDs, no
  equipment, no key items, no bank/interest, no shop before A5.
- **Shop data**: `[[shop]]` rows in the owning area contract (A5 Market) with
  `{id, kind, item_id, price}`; `kind` is `consumable` (0..7) or `lure` (0..23); price 1..255;
  unique (kind, item_id) per shop; at most 8 rows per shop and 8 shops total (planning caps;
  index operand is u8). Generated compact rows (4 B each) plus a count; no PNG/TSX inference.
- **Transaction**: fresh A on a row buys exactly 1 unit atomically: refuse with no state change if
  `coins < price`, if the stack is already 99, or if the slot is otherwise full; otherwise take
  `price` coins and `inventoryAdd(kind, item_id, 1)`. Items and coins live only in the v3
  snapshot (`SaveFile` is snapshot authority, copied on explicit SAVE); no journal record, no
  autosave, refusal leaves bag/wallet/save-source unchanged. B exits. No bulk buy/sell.
  Prices baseline (PROPOSED, exact table in authoring leaf): Heal 16/32/64 → 10/20/35; Cure
  1/2/3 → 15/25/40; Charge 16/32 → 20/45; lures tier 0/1/2 → 10/25/50 for the four supported
  lure groups (ids 0..11) and 30/60/90 for the remaining types if ever stocked. With 255 cap a
  player holds at most a few purchases; arena rewards baseline 20–60 per first win.
- **Entry/UI**: append-only local-only opcode `shop N` (after fishing/fossil `Field = 24`,
  e.g., 25; coordinate numbering with the fishing/fossil leaf) returning a terminal
  `EventRequestKind::Shop` with `a = shop_id`; legal only in local `on face`/`on stand`, rejected
  in globals/battle-text bodies and in all first-beta bounds. World opens a thin list mode reusing
  existing `ListView` + two-row text rendering (same style as InventoryMenu/ArenaView), showing
  item name, price and balance; no new dialog/modal subsystem. Data is read only at open/selection
  transitions; never per frame. Exact flash size is measured; if the list menu exceeds budget,
  the fallback is a scripted single-item `buy` form (see open decision/trim guard).

## 4. Arena mode design (PROPOSED)

- **Relationship to landed demo**: the existing `CGFX_ARENA_DEMO` build stays an isolated opt-in
  package and is not the shipping mode contract. Shipping arena promotes only the reusable
  `ArenaView`/`ArenaNavigation` rendering/navigation patterns and the battle start/finish wiring;
  the random preset-team picker/catalog (`arena-demo.toml` presets, `arena.csv` demo opp rows,
  demo persona/rate override in `BattleSession`) is not used for shipping arena entrants and the
  retired rental-menu contract is not revived. `CGFX_ARENA_DEMO` must remain mutually exclusive
  with shipping arena defines so `BattleSession` keeps real trainer persona/rate reads in the
  shipping image.
- **Contract/data**: `[[arena]]` rows in the A5 Market area contract:
  `{id, trainer, reward, flag}` where `trainer` references an existing valid `data/opponents.csv`
  row (rows 0..24 now; 25..31 after seven-regions; no new opponent rows required), `reward` is
  1..100 coins, and `flag` names an appended arena flag (next free flag bits after seven-regions'
  0..11; never renumber existing bits). Caps: at most 8 bouts total (planning cap), contiguous ids
  from 0, unique flag per bout, trainer within packed row count. 4 B packed per bout.
- **Entry/flow**: authored A5 Market arena landmark face script calls new local-only opcode
  `arena N` (terminal `EventRequestKind::Arena`, `a = arena_id`; append after `Field`/`Shop`,
  e.g., 26; validated locally only). World records the overworld location (existing
  `playerLocation` is kept as the return/save location), transitions to `GameState_t::ARENA`
  using a new arena overlay arm (24 B, fits the existing 193 B `ModeState` union without growing
  it), and starts one standard trainer duel in `BattleSession` using the **player's actual party**
  (existing party load/HP; all-fainted/empty party refuses with a page and no state change). No
  arena save is possible; explicit SAVE exists only in world and reloads at the saved overworld
  location. B/exit at a pre-battle screen returns to world unchanged.
- **Rules**: standard 3v3 duel (max 3 party vs opponent row team), no gather/capture, no escape;
  no bag consumables is NOT assumed—use whatever the existing trainer battle menu allows without
  new code (if disabling the bag is cheaper/safer, record it in the leaf's contract before
  authoring). Damage/HP follows ordinary trainer battles (persisted live/stored HP via existing
  mechanisms); arena never grants XP or triggers evolution; arena XP=0 is inherent because only
  ordinary wild wins call `awardWildXp`.
- **Outcomes/rewards**: on Win, if the bout's flag is clear: set the flag, add `reward` coins
  clamped to 255, show/queue one short cleared/reward page, and return control to the overworld
  arena door; if the flag is already set, pay 0 and show cleared line (rematch allowed). On
  Defeat/Draw, return via the existing defeat dispatch (global `on defeat` behavior, no new
  defeat script) or the minimal existing trainer-loss path; no coin reward. All flag/coin writes
  occur once per terminal outcome in the world transition, not per frame or inside battle RNG.
- **Content**: initial A5 Market arena has ~3 authored bouts using shipping-safe opponent rows
  (e.g., market roster trainer rows 0..24 or area boss row 28 after seven-regions pack; pinned
  in authoring leaf), rewards 20/30/60, flags appended after bit 11.

## 5. Resource and budget estimates (estimates labeled; measure before landing)

- **Headroom arithmetic**: measured baseline 28,038 B flash; planning cap 29,184 B ⇒ **1,146 B**
  total for this design plus fishing/fossil (~500–850 B) and seven-regions runtime W0-4/W8. All
  three mechanics here cannot fit in planning headroom without measured trims or sequencing;
  hard cap 29,696 B leaves 1,658 B total. Static cap headroom is 452 B; stack reserve ~150 B.
- **Growth (estimates)**: evolution edges only add 3 B cart/edge (e.g., ~10 edges = 30 B) and
  **0 B runtime flash** (existing code/arrays), making later-evolution prerequisites the cheapest
  slice. Learnset runtime adds transition lookup/bit logic + generated rows: estimate **~100–250
  B flash**, 0 persistent statics, ~2–3 B/row cart; measure fresh control vs candidate because
  it shares the same `awardWildXp`/`storeEvolve` path.
- **Shops (estimates)**: wallet byte already exists in snapshot (0 B save); grant/spend helpers +
  shop opcode + list mode: estimate **~350–650 B flash** total (wallet ~80–150 B; menu/opcode
  ~250–500 B), small static (reuse existing list/text buffers; arena/world union room) and ~4 B
  per shop row + small fixed text/pages (~100–300 B cart). Confirm no new stack peak; `test_stack`
  with shop open/buy path.
- **Arena (estimates)**: arena UI/navigation/catalog code is currently excluded from shipping
  flash by the demo guard, so promoting it is real growth: estimate **~600–1,200 B flash** for
  world entry/return, overlay, battle start/finish hooks, coin/flag reward, and minimal UI
  (trim picker screens if needed; measure thin slice before expanding). Static: 24 B arena UI
  inside existing 193 B union (aim 0 B net); 4 B/bout cart + short pages; arena-demo preset tables
  are already tiny. Calling `BattleSession` trainer persona/rate stays on real trainer path (no
  demo override).
- **Packing/cart**: `dist/fxdata.bin` currently 829,952 B; additions are tiny tables/text and
  existing allocated map/script arrays. Confirm packer ceiling in every generator leaf; do not
  assume headroom from file size.
- **Sequencing guard**: growth edges (data-only) can land first. Runtime learnset, shop and arena
  are each measured end-to-end thin slices with fresh same-source control; if combined cap fails,
  stop and file a bounded trim rather than expanding. Because the 1,146 B headroom is shared with
  the sibling designs, the producer should re-baseline after fishing/fossil and W0-4 land and may
  need to defer one mechanic (see open decision 3: arena scope).

## 6. Bounded dependent leaves (PROPOSED, bead-ready splits)

Symbolic ids are proposals; producer files/links beads. Ownership per `docs/agent-roles.md`:
Tools/native validation is cg-tooling; content/contract authoring is cg-world; runtime save/opcode/
AVR/stack leaves are Sol-led high-risk with independent review before landing; Flash may hold
bounded tables/tests/docs/native follow-ups. Shared generated/graph lanes serialize in one build
lane; each resource leaf saves fresh same-source control and candidate numbers.

| Leaf | Owner / paths | Deliverable | Depends on | Acceptance / exact standard checks |
|---|---|---|---|---|
| **GS-1** Growth contract + validator + generator | cg-tooling (`../CreatureGathererTools` core/profile); `data/growth.toml` authored with cg-world; generated via `make gen` | Add `data/growth.toml` reader/validator (evolution edges appended after beta six, learn rows) and generation into existing evolution arrays + new learn rows/`fxdata.h` constants; reject duplicates/cycles/self/beta-source override/bad level/bad species/placeholder 21/22/out-of-cap/duplicate learn rows; preserve beta six bytes/order and all existing compiled scripts. | This design adopted; seven-regions W0-1/W0-3 foundation (or folds growth into their schema). | `cargo test --locked -p cgfx-core`; Tools validator negative tests listed; existing beta/encounter/profile fixtures unchanged; `make verify-generated`. |
| **GS-2** Growth runtime (+ author content) | Runtime AVR owner (Sol-led; `src/creature/`, `src/engine/battle/BattleFlow.cpp`, `src/save/Compaction.cpp` only if proven); cg-world authors later edges/learn rows | (a) Append later evolution edges (data-only, zero runtime); (b) thin learnset add/replace on wild-win XP award and `storeEvolve` open/assignment, post-evolution kit then learn, same record write/refusal, no new save bytes/statics/UI. Measure (a) then (b) separately. | GS-1; seven-regions W0-4 sequencing/lane. | Fresh same-source control vs candidate for (a) and (b); `make test`, `make testvm`, focused device suite + `test_stack`; whole-image flash/static/stack recorded; first-beta six edges, exactXP `8*foeLevel`, refusal/retry behavior unchanged. |
| **GS-3** Growth permanent acceptance | Runtime-test owner with cg-world/cg-tooling (`tst/`, `tst/fxdatatest/`, Makefile list wiring) | Permanent host cases: later edge threshold/evolution, refusal retry, kit-vs-learn ordering, learn add/already-known/cap-4 replacement, no learn on trainer/arena; add/extend device suite wired via Makefile fxtest list. | GS-2, GS-1. | Host cases run by `make test` (and VM/profile targets as applicable); device suite in `make fxtest-headless`; `test_stack`; no worker closure. |
| **SS-1** Wallet + shop contract/validator | cg-tooling (`../CreatureGathererTools` core/profile); save-contract owner Sol for review | Promote `future[0]`→`coins` (offset 63, v3/64 B unchanged) in save encode/decode/tests/validators; add `[[shop]]` schema to A5 area contract + opcode `shop N` profile/compiler support (local-only, append after `Field`; update skip widths/profile), generated shop rows/count/`fxdata.h`; preserve all first-beta/other opcodes byte-identically. | This design adopted; fishing/fossil FF-1 opcode append ordering (or coordinate numbering); seven-regions W0-1/W0-3. | Tools `cargo test` and profile/validator negatives (bad kind/id/price/row count, global/battle-body rejection, duplicate shop row); save host tests roundtrip old v3 byte-63=0/new coins; existing compiled scripts/profile identical. |
| **SS-2** Shop runtime + UI (measured thin slice) | Runtime AVR owner (Sol-led; `src/save/`, `src/item/`, `src/engine/world/`, `src/engine/menu/` reuse as proven; generated via `make gen`) | `Shop` request + World consumer; minimal list mode (reuse ListView/text) showing name/price/balance; atomic buy-1 checks (coins, stack 99), take/add, refusal no-op; fresh-A edge, B exit; no new save fields/journal ops/statics; transition-only FX reads. | SS-1; GS/seven-regions measured baseline sequencing. | Fresh control vs candidate; host tests for affordability/full-stack/refusal/exit/save roundtrip; `make test`, `make testvm`, `make test-world-script-profile`, focused device suite + `test_stack`; flash/static/stack within caps or stop/file trim. |
| **SS-3** Shop permanent acceptance + A5 shop authoring | Runtime-test owner + cg-world (`data/areas/market-city.toml`, `maps/world_map.json` A5 chunk scripts; `tst/`, device suite) | Author A5 Market shop rows/face script `shop 0` at the existing shop-front landmark (dialogue-only previously) using W0-2 tiles; permanent host/device cases for purchase, balance cap, save/reload, refusal, no first-beta shop/coins; wire suite in existing Makefile fxtest list. | SS-2; seven-regions W5-A (or coordinated same authoring sequence); W0-2 tiles. | Host validator: prices/items/row caps, script slot ≤128 B, pages ≤6, reachable walkable face access, no first-beta changes; packed reachability; `make gen`/verify-generated/manifest/pack-parity/world-script-profile checks; device suite + stack; no worker closure. |
| **AR-1** Arena contract/validator + profile | cg-tooling (`../CreatureGathererTools` core/profile); cg-world authors A5 `[[arena]]` rows; generated via `make gen` | Add `[[arena]]` schema to A5 area contract (`trainer`, `reward`, `flag` appended bits), validator (trainer row bounds, reward 1..100, contiguous ids, unique flags, flag append order), opcode `arena N` local-only profile/compile support (append after `Field`/`Shop`), generated rows/ids/`fxdata.h`; keep `arena-demo` generation/scripts untouched. | This design adopted; SS-1 numbering coordination; seven-regions W0-1/W0-3; arena flags after bits 0..11. | `cargo test --locked -p cgfx-core`; negative tests (bad trainer/reward/id/flag/global-body), demo `arena-demo-data_test` still green, existing beta/scripts byte-identical. |
| **AR-2** Arena shipping runtime (measured thin slice, Sol-led) | Runtime AVR owner (`src/engine/arena/`, `src/engine/world/`, `src/engine/ModeState.*`, `src/GameState.*`, `src/engine/battle/BattleSession.cpp` guard only; `Makefile`/CI wiring) | Promote reusable ArenaView/Navigation patterns into shipping behind a distinct define; `Arena` request → overlay/world transition keeping overworld location; start standard trainer duel with player's actual party (refuse empty/all-KO); no gather/escape/XP; finishBattle: Win pays reward+sets flag once (clamped 255) and returns; repeat win no coins; Defeat/Draw uses existing defeat dispatch; no save in ARENA; keep `CGFX_ARENA_DEMO` mutually exclusive and its package/demo behavior free of shipping override. Measure thin first bout. | AR-1; SS-1/SS-2 wallet helpers; GS-2 sequencing; fresh control. | Fresh control vs candidate; host transition/outcome tests (win first/repeat, defeat, empty party, return location, no XP/evolution, no save bytes changed except flag/coins snapshot); `make test`, `make testvm`, focused device suite + `test_stack`, `make ram`; flash/static/stack measured, demo `arena-package` regression check; independent review. |
| **AR-3** Arena authoring + permanent acceptance | cg-world (`data/areas/market-city.toml`, `maps/world_map.json` A5 arena landmark face script) + runtime-test owner (`tst/`, device suite, Makefile/CI list) | Author A5 Market arena landmark script `arena N` and ~3 bouts reusing existing opponent rows (rewards 20/30/60, flags appended); permanent host/device cases for entry, party use, empty-party refusal, first-win reward once/rematch, defeat path, return location, save/reload at overworld, no first-beta arena; wire suite. | AR-2, AR-1; seven-regions W5-A/W5-G (or coordinated authoring); W0-2 tiles. | Host validator bounds/flag/opcode/access/script slot/pages; packed reachability; `make gen`, verify-generated, manifest, pack-parity, world-script/profile checks; device suite in `make fxtest-headless` + `test_stack`; cart size; no worker closure. |

Sequence: **GS-1 → GS-2 → GS-3** (edge-only first, then learn); **SS-1 → SS-2 → SS-3**; **AR-1 →
AR-2 → AR-3**, with SS before AR-2's reward payment. Re-baseline flash after fishing/fossil and
seven-regions W0-4 land; if combined budget fails, stop and file a bounded trim or defer a
mechanic per open decision 3.

## 7. Invariants preserving first-area/beta behavior

1. `data/beta-area.toml` bounds/coordinates/starter/box/plant/allowed species/tables/boss row 24
   species 31 level 8/`flag_beta_complete` and its six evolution edges are unchanged. Existing
   wild-win XP `8 * foeLevel`, level curve/cap 31, KO/no-reward, refusal/retry, and collection
   open/assignment `storeEvolve` semantics remain byte-for-byte for first-beta species 0..8.
2. No new save fields or `SAVE_VERSION` change: 64-byte snapshot and all wire offsets fixed;
   byte 63 semantics are explicitly promoted from reserved-zero to `coins` (old saves read 0,
   first-beta play never changes it); `keyItems[1..3]` stay zero extension; flags keep 0..4, 5..11
   per seven-regions, arena bits appended after; no flag renumber/reset; no autosave; no new
   journal ops; `StoreRecord` remains 8 B with `reserved[3]` always 0; collection 128/party 3/
   inventory stack 99 unchanged.
3. Existing items/lure IDs/consumable IDs unchanged; no new item IDs; Charge consumables not
   repurposed; first-beta has no shop, no arena and no coin grants.
4. Existing 12 global hooks keep order/content and no 13th global is added. New opcodes (`Field`
   24, `Shop`, `Arena`) are append-only, local-only, rejected in globals/battle-text bodies, and
   preserve existing opcode values/widths/compiled scripts/profiles. First-beta chunk scripts and
   maps/tiles/TSX unchanged; new face scripts only in A5 Market region after W5-A authoring.
5. Arena shipping code is gated by its own define, not `CGFX_ARENA_DEMO`; demo build/package,
   `BattleSession` real trainer persona/rate for ordinary trainer/wild battles, and all existing
   host/device suites stay green. Arena cannot write save while in ARENA state and cannot award
   XP/evolution or capture; only explicit world SAVE writes coins/flags to the snapshot.
6. WFC/art/decorative tiles do not prove walkability, shop access, arena access or rewards; host
   validation checks packed collision reachability and the authored faces; engine trusts
   host-validated tables. No float/double, no per-frame FX metadata reads.

## 8. Risks and pitfalls to pin in leaves

- **Shared headroom**: 1,146 B planning flash total for this design plus fishing/fossil and
  seven-regions runtime; arena promotion alone may consume most of it. Never assume all three
  land; measure sequentially, prefer data/scripts over code, and stop for trim rather than
  exceeding cap. Keep static ≤2,160 B and painted stack ≥219 B; run `test_stack` on shop/arena
  paths (stack is not implied by static free).
- **Save byte reuse**: promoting `future[0]` must update every host save-validator/fixture and
  compaction assumption together; independent Sol review required. Do not spill wallet into
  `keyItems[1..3]` casually; if a 2-byte currency is chosen, treat it as a save-format revision.
- **Arena demo divergence**: `BattleSession` demo persona/rate override and preset catalog must
  not leak into shipping; the demo package regression check stays. Do not add a picker/rental
  model; player party is the entrant.
- **Growth ABI**: evolution arrays declaration order is permanent ABI; append only after beta
  six; learn rows are a new generated table read only at transitions; do not repurpose
  `StoreRecord.reserved[3]` or invent per-move slots in the 5-bit mask.
- **Refusals**: shop buy, learn write, evolution write and arena coin/flag writes must be atomic
  in the accepted transitions; refused writes leave accepted state byte-identical and retryable.
- **Text/list budget**: new page copy fits 2×18 chars/page, ≤6 pages per reachable path, local
  script slot ≤128 B; shop/arena mode reads happen at transitions only; no new dialog subsystem.

## 9. Open creative decisions (max 3, PROPOSED)

1. **Currency representation and cap**: baseline is one-byte `coins` in the existing reserved
   snapshot byte 63, cap 255, v3/64 B/offsets unchanged, old saves 0. Alternatives: 16-bit
   currency using spare `keyItems` bytes (wire-semantics stretch) or `SAVE_VERSION=4` with
   migration (higher risk/flash/cart); or a lower cap (99) with cheaper prices. Affects shop
   prices, arena rewards and save tests — owner direction needed before SS-1.
2. **Move-learning model**: baseline adds optional level-based learn rows into the 5-bit type
   mask (cap 4, deterministic lowest-bit replacement, silent automatic on growth transitions, no
   prompt/UI, no per-move PP/slots). Alternatives: evolution kit-swap only (no generic learnset);
   or prompted learn/replace UI (more flash/UI) or per-move slots (save/record revision). Owner
   direction needed before GS-1/GS-2.
3. **Arena scope, stakes and entry**: baseline is shipping arena in A5 Market only, player party
   vs ~3 existing opponent rows, no gather/escape/XP, coins paid once per bout via appended flag
   bits, rematch allowed without reward, defeat reuses existing defeat dispatch, no bag policy
   change beyond existing trainer menu. Alternatives: keep arena as the opt-in demo package only
   post-beta (saves all arena flash for growth/shops); allow repeatable coin rewards (no flags,
   needs anti-farm cap); restore full party/heal at the arena door on exit/defeat instead of
   persisted damage + defeat warp; or place arena earlier/later in the area chain. Owner/producer
   direction needed before AR-1/AR-2.

## 10. Verification scope of this design

Read-only design pass. Inspected: `bd show CreatureGathererFX-jp8.12.3`,
`docs/planning/2026-12-14-seven-regions/design.md`,
`docs/planning/2026-12-14-fishing-fossil/design.md`, `data/beta-area.toml`,
`data/json/creatures.json`, `data/consumables.csv`, `data/arena-demo.toml`, `data/arena.csv`,
`src/creature/*`, `src/item/*`, `src/save/*` (`SaveFile.hpp`, `SaveController.cpp`,
`Compaction.hpp`, `StoreRecord.hpp`, `Journal.hpp`), `src/engine/arena/*`,
`src/engine/battle/BattleFlow.cpp` (awardWildXp), `BattleSession.cpp` (demo persona override),
`src/engine/ModeState.hpp`, `src/player/Player.hpp`, `src/vm/opcodes.hpp`, `src/flags/flags.hpp`,
`Makefile` (arena targets/flags), and `src/engine/world` listings/headers. No tests, builds,
compiler runs, map edits or owner-gated decisions were performed; implementation children remain
open.
