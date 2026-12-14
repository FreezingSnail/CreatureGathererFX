# Compact battle presentation freeze (jp8.11.20)

Revision frozen: HEAD `e206713` (2026-12-14). Read-only documentation freeze; no shipping source,
test, asset or generated change. Scope is the current compact duel profile only.

## 1. Dated evidence and premise corrections

- Bead design baseline `a19fcfc` (2026-10-12) is dated observation only: 25,218 B program flash /
  1,760 B static SRAM / 484 B painted stack, 35 FX suites. Every resource-changing leaf measures a
  fresh same-source control.
- **Stale premise in the bead text:** shipping does not use a 7-byte result or a 42-tick feedback
  box. Current shipping `ActionResult` is **8 bytes** (`static_assert` in `ActionResult.hpp`);
  the visible result footer is drawn by `BattleScene::drawDuelFeedback` over the duel's **68-tick
  Result dwell** (`DUEL_RESULT_TICKS = 68`, `BattleSession.cpp`). `BattleFeedback.hpp` retains a
  10-byte, 42-tick-hold / 10-tick-fresh-A-dwell single-phase footer, but no active shipping or
  test caller invokes `begin/update/draw/done`; only its 10-byte ABI assert in
  `tst/battle_slim_test.hpp` and `BattleUi` union size (27 B) remain. The legacy 42/10 timing and
  42-tick `BattlePresenter::ANNOUNCE_TICKS` must not be described as current shipping pacing.
- Ownership bead listed `tst/battle_slim_feedback_test.hpp`; that file is archived under
  `archive/battle-legacy/tst/`. Live compact fixtures are `tst/battle_slim_test.hpp`,
  `tst/battle_view_test.hpp`, `tst/duel_*_test.hpp`, and `tst/fxdatatest/duel_*`.

## 2. Enabled shipping profile and render path

`Makefile` shipping flags (`AVR_SHIPPING_CPP_FLAGS`):

```
-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X
-DCGFX_SHIPPING_NO_USB -fno-inline-small-functions
-DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_DUEL_BATTLE
```

`AUDIO=0` default adds no audio defines. `CGFX_ARENA_DEMO` is not in shipping. `BattlePresenter`
is compiled out by `CGFX_BATTLE_COMPACT_RESULT` (host/legacy tests only). `CGFX_BATTLE_AUTO_REPLACE`
defaults to 0 in `BattleMenu.hpp`.

Shipping `CreatureGathererFX.ino` `render()` for `GameState_t::BATTLE`:

1. `BattleScene::draw(battleSession().state(), mode.ui.menu.duelCursor())`
2. If `state.feedback == 0 && menu.initialized()`, `BattleMenu::draw()` (pick page itself is owned
   by the scene; action/items/party pages by the menu).
3. If battle dialog pages are queued, `dialogMenu.drawPopMenu()` overlays the footer (raster only).

`BattleFlow::update` owns Choice, Concealed, Result and Terminal/Final return plus battle-text
freeze. No shipping render call reads per-frame FX metadata; metadata is resolved at transitions
(choice/result/menu/party entry, lure cache at result entry with 2 transition reads on a hit).

## 3. Asset inventory (current shipping render)

| Asset | Format / use |
| --- | --- |
| `battleSprites48` (`src/fxdata.h`) | 48x48, 128 masked frames, stride 576 B, `PLUSMASK`. Frame `id*2 + (player ? 1 : 0)`. Species 0..63 valid (`SPECIES_COUNT = 64`). `level == 0` (empty/KO active) draws no sprite; `id >= 64` draws none. |
| `duelIcons` (`src/fxdata.h`) | 8x8, 14 frames, `PLUSMASK`; frames 0..6 white ink, 7..13 black ink (`DUEL_ICON_DARK = 7`). Markers: up white 5 / dark 12; down white 6 / dark 13. |
| Text/glyph rasters | `duelBonusWin/Lose`, `duelWeakWin/Lose`, `duelRpsWin/Lose`, `duelTrade`, `duelDefaultWin`, `duelSwap`, `duelWait`, `duelDraw`, `duelVs`, `duelRound`, `gather`, plus terminal captions `battleWin/Defeat/Escaped/Gathered/Fled`, `battleCannotAct/HurtItself/Enters/CannotEscape/Pass` (dormant `BattleFeedback` only). |

Not drawn by compact shipping: 32x32 `NewecreatureSprites_32x32.png`, wave/beam effect sheets,
field background, `BattlePresenter` attack rows/stages/HP drain. They remain in source/other
profiles and must not be used to justify current-profile geometry.

## 4. HUD and scene draw coordinates (`BattleScene.cpp`)

Scene origin is 128x64 1bpp white-on-black. `battle_layout`: `spriteSize=48`, `playerX=80`,
`menuY=48`, `menuHeight=16`, `centerX=48`, `centerWidth=32`.

**Creatures**
- Opponent active: clear `(0,0,48,48)` black; draw `battleSprites48` frame `id*2` at `(0,0)`.
- Player active: clear `(80,0,48,48)` black; draw frame `id*2+1` at `(80,0)`.
- No background, ground strokes, blast/wave/beam, reaction offset or HP interpolation in this path.

**HP panels** (`drawHp`, `showValues=true` both sides)
- Common `hpWidth = floor(hp*28/max)` (hp clamped to max); `max==0` or `hp==0` -> 0; living with
  width 0 -> 1 px.
- Foe (`y=0`): clear `(48,0,32,20)` black; no FOE label; numerals at `(50,1)`
  `hp "/" max` via `PpGlyph::number` and slash glyph `0b001001010100100`; track outer white
  `(49,10,30,3)`, inner black `(50,11,28,1)`, white fill `(50,11,width,1)`.
- Player (`y=20`): clear `(48,20,32,20)` black; "YOU" glyphs at `(50,20),(54,20),(58,20)`;
  numerals at `(50,27)`; track outer `(49,35,30,3)`, inner `(50,36,28,1)`, fill
  `(50,36,width,1)`. Both numeric values and bars are immediate resident state.

**Type badges** (`drawBadges`, skipped when `active[side].level == 0`)
- Player (`Side::Player == 0`): `x = 113 - i*12`; Opponent: `x = 1 + i*12`; at most 2 types.
- White outer `(x-1,36,12,12)`, black inner `(x,37,10,10)`, icon `(x+1,38,8,8)` `duelIcons+4`
  frame `type` (`PLUSMASK`).

**Party pips** (`drawPips`, after badges)
- `x = 72 + original*3`, count clamped to `PARTY_SIZE`; living member alive = 2x3 white rect at
  `(x,y)`; active underline 2x1 at `(x,y+4)`.
- Foe `y=13`; player `y=21` (documented accommodation to keep three-digit numerals and pips
  disjoint).

**Choice view** (`state.feedback == 0 && duelCursor >= 0`, `drawDuelChoice`)
- Cells from `duel::buildCells(state, 0)`: count 1..6 (attack cells ascending folded type, then
  SWAP if living bench, then WAIT if no usable attack; empty kit -> one cell).
- `cell = 120/count`; cell `x = 4 + index*cell`.
- Selected cell white `(x,48,cell-2,14)`. Attack cell icon `(x+(cell-2-8)/2,50,8,8)` with dark
  frame `7+type` when selected else normal frame. Marker at `(x+cell-10,50)` if present.
- SWAP / WAIT label 20 px at `(x+(cell-2-20)/2,53)`, dark frame when selected.
- Centre strip: if `duel::gatherCue(state)` (`gatherable != 0 && trainer == 0`), draw GATHER
  30 px label at `(48,41)` and return (no round/type; no gauge fill, no B/A glyph prompts).
  Otherwise "R" 5 px at `(48,41)`, round number at `(53,41)`, `contentX = numberEnd > 60 ? 60 : numberEnd`; selected SWAP label 20 px at `(contentX,41)` or
  selected type icon at `(contentX,40,8,8)`.
- `gatherTrackWidth`/guided predicates remain host-contracted, but P12 retired all battle gauge
  and A/B glyph draws; production has no guided battle entry.

**Result footer** (`state.feedback != 0`, `drawDuelFeedback`; `state.feedback` is a
`duel::Feedback` value)
- Clear `(0,48,128,16)` black (menu is not drawn while feedback nonzero).
- Reveal icons: if `reveal[0] != NO_TYPE` draw frame at `(6,50,8,8)`; if `reveal[1]` draw at
  `(30,50,8,8)`; if either present draw "vs" 10 px at `(18,51)`.
- Caption or named lure at y=48:
  - If `feedback == Gathered && duel::drawLureCache().itemId != 255`: draw lure name part 0 at
    `(42,48)` width `w0`, part 1 at `(42+w0,48)` width `w1` if nonzero, then stack count via
    `PpGlyph::number(42+w0+w1,48,count)` when `countX < 118`.
  - Else caption table `(address,width)` drawn `drawText(42,48,caption,width,0)`. Widths:
    BonusWin 50, BonusLose 55, WeakWin 45, WeakLose 50, RpsWin 40, RpsLose 45, Trade 30,
    DefaultWin 60, Swap 25, Wait 25, Draw 25, Gather 35, Gathered 45, Fled 25, Win 20,
    Lose 35, Escape 40; None 0/none.
- Damage figures `drawDamage(x,56,amount)`: dash white `(x,58,3,1)` then number at `(x+4,56)`.
  Left `x=42` shows `state.damage[1]` (damage dealt to foe), suppressed while `gathering`
  (`feedback == Gather || lure.itemId != 255`). Right `x=66` shows `state.damage[0]` (damage to
  player). No "-0" is printed for a gather round.

**Menu pages** (`BattleMenu::draw`; pick page delegates to scene)
- Action page (B): rows in order GATHER if allowed (ordinary wild gatherable only), ITEMS always,
  ESCAPE if allowed. Three rows: black strip `(0,40,80,24)`, one row height 8, first y=40;
  otherwise full-width `(0,48,128,rows*8)`. Selected row white cell `(0,y,width,8)`; label
  `drawText(4,y,...)` with widths gather 35, items 30, escape 35.
- Items page: `drawInventoryMenu(modeState.battle.itemPicker, *item::battleInventory())` (Heal-only
  cache in battle arm, 41 B; comments note re-homed A15/A05).
- Party/bench picker page: black band `(0,48,128,16)`; up to 2 rows at y=48/56 with living bench
  names cached at `beginParty`; selected white `(0,y,128,8)`, text x=4; B cancels to SWAP cell.
- Page size ABI: `BattleMenu` 27 B, `BattleFeedback` 10 B, `BattleUi` union 27 B,
  `BattleMode` is enforced as `sizeof(BattleSession)+27+41` and <=191 B (`ModeState.hpp`;
  its comment cites a dated 148 B / 80 B session measurement, but the size equation and
  191 B cap are authoritative); `ModeState` 193 B (world member dominates); `ActionResult`
  compact 8 B (pinned by `mode_state_test.hpp`).

## 5. Timing, phases and fresh-edge behavior

**Duel session phases** (`BattleSession`):
- `Choice`: `resetCursor(Choice)` commits opponent pick once and sets choice-entry flag; fresh
  `state.feedback = 0`. `BattleFlow` consumes the entry flag on that frame (`duelSyncUi` builds
  `BattleMenu::beginDuel`) and consumes no button edge; a submitted intent on that frame is not
  replayed into another phase.
- `Concealed`: exactly **29** updates (`DUEL_CONCEAL_TICKS = 29`; 557.7 ms at 52 fps). No button
  input advances or skips it (held/fresh A ignored); HP is unchanged until reveal. Escape is the
  exception: accepted Escape resolves immediately into `Result` with no concealed interval.
- `Result`: on acceptance of an attack/switch/item/gather, the round resolves atomically at the
  end of Concealed (or immediately for escape), producing `state.reveal[2]`, `state.damage[2]`,
  `state.feedback`, `ActionResult` flags/outcome, and result-entry flag. `duelSyncUi` consumes the
  result-entry flag on that frame, prepares the P12 lure cache (2 transition reads on a hit) and
  returns with no edge consumed. Result dwell lasts exactly **68** updates
  (`DUEL_RESULT_TICKS = 68`; 1307.7 ms at 52 fps). Steady result frames perform zero metadata
  reads. Button edges are ignored; no A/B skip/advance exists.
- Result boundary: on the 68th update, if terminal (`outcome != None || state.over`) player HP is
  synced and phase becomes `Terminal`; otherwise `round++` and `resetCursor(Choice)` clears
  feedback and marks a fresh choice entry (consumed on that same boundary update, menu built next
  draw). Non-terminal result goes straight to fresh Choice, not legacy Ready.
- Terminal fresh-edge/exit behavior: terminal footer is shown during the 68-tick Result dwell; on
  the following `BattleFlow::update`, `session.exitReady()` is true and `finishBattle` runs before
  menu/timer/input handling, transitions to WORLD, queues world result facts once (win/lose/draw
  rules) and returns. No fresh A edge is required or allowed to cut the dwell; held edges cannot
  force exit. Immediate escape still spends its full 68-tick Result dwell.
- Battle-owned dialog text (`battle_open` at entry when eligible; `draw_hit`/`draw_miss` after a
  result dwell settles before next Choice/terminal; `draw_full` on full-stack refusal):
  freezes timers and menu input; exactly one **fresh** A edge pops one page; a held A does
  nothing; the frame that pops the last page is consumed and cannot select an action or finish
  the battle. Terminal return only occurs with no pages pending.
- Legacy dormant `BattleFeedback`: single-phase cached two-row footer clearing `(0,40,128,24)`
  black, rows drawn x=2 at y=48/56, `FEEDBACK_HOLD_TICKS=42`, fresh A may finish after
  `FEEDBACK_MIN_DWELL_TICKS=10`; captions cached at `begin`. Not called by current shipping
  `BattleFlow`/`CreatureGathererFX.ino`; do not treat as current duel pacing or add new behavior
  there casually without a measured leaf.

## 6. Invariants optional polish must preserve

1. Keep compact shipping profile flags and render ownership: `BattleScene::draw` +
   `BattleMenu::draw` + battle dialog overlay; no enabling `BattlePresenter` stages, 32px
   geometry, wave/beam dispatch, extra framebuffer, heap or floating point in shipping.
2. Preserve outcomes/timing/messages exactly: Choice/Concealed 29/Result 68 tick counts, atomic
   round resolution, immediate escape, terminal exit after dwell and text ack, no fresh-edge
   skip during Concealed/Result, edge consumption at entry/reveal/boundary/page pop, exact
   caption strings/widths, reveal/damage figure rules (including gather suppressing "-0" and named
   lure count), menu rows/labels/selection, and battle text dispatch points.
3. Preserve real states: level-0 empty/KO active draws no sprite/badge; species 0 valid; species
   >=64 invalid; empty kit shows WAIT; living bench adds SWAP; zero HP empty track vs living
   minimum 1 px; max HP 255 / three-digit numerics; party exhaustion/terminal outcome, self-hit,
   refused/status-skipped, switch/KO, full-stack gather refusal, gather hit/miss, accelerated
   fresh-A dialog pages, interrupted save/world return.
4. No per-frame FX metadata reads; keep steady result frames metadata-free and cache at
   transitions only. No expanded result/facts/name cache (no returning to 28/29-byte result or
   fact arrays/large name caches) without a separately measured budget; existing compact
   `ActionResult` 8 B, `BattleFeedback` 10 B, `BattleMenu` 27 B, `BattleUi` 27 B,
   `BattleMode` <=191 B (exact session+27+41 equation) and `ModeState` 193 B contracts
   must remain.
5. Resource cap for all optional battle-feel leaves: cumulative net program flash <=**256 B
   target / <=400 B hard cap** measured as whole-image delta against one fresh common HEAD
   shipping control; `1ou` counts toward this shared total; choose the smallest proven slice and
   defer/record no-adoption for the rest. Fresh measurements must also satisfy shipping hard
   <=29,696 B flash (planning target <=29,184 B), static SRAM <=2,160 B, painted stack >=219 B
   including ~69 B ISR allowance (~150 B effective reserve). Do not promote historical +346 B
   drain or old 25,218 B baseline as current fit. Art-only redraws target 0 B firmware/SRAM and
   identical packed layout/ABI. No mandatory manual visual acceptance unless requested.

## 7. Acceptance pins per dependent bead

All dependents must (a) name the current render path(s) and observable behavior they touch,
(b) keep the shared cap/measurement/fresh-control rules and invariants above, and (c) either
verify one frozen current-profile treatment within allowance or record explicit rejection /
no-adoption without changing default shipping. Fresh verification commands from designs:
`make test BUILD_DIR=build/box-adoption-gate`; focused device
`make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_battlepresentation.ino
BUILD_DIR=build/box-adoption-gate`; `make ram BUILD_DIR=build/box-adoption-gate`; plus
resource-changing code needs fresh paired control/candidate whole-image sizes, painted-stack
path coverage (not just standalone `test_stack`), touched device suite, and settled final gate.
`make test-beta-area` includes `tools/tests/battle48-screen_test.mjs` geometry pins; re-run if
presentation/text/generated art changes and update verified pack parity if packed bytes change.

- **1vk — optional HP drain on compact shipping feedback.** Current path: `BattleScene::drawHp`
  immediate resident HP fill for foe y=11 / player y=36 during all phases; result footer is
  `drawDuelFeedback` over 68-tick Result. Pin: if adopted, drain must be a bounded endpoint/
  timing treatment compatible with 8-byte compact `ActionResult` (no 4-fact tick playback, no
  29-byte result, no returning to `BattlePresenter` stages or 42-tick hold). It must preserve
  immediate final HP/outcomes, 29/68 phase counts, terminal/escape dwell and all fresh-edge
  behavior, with zero-damage/self-hit/KO/switch/gather/accelerated-feedback cases tested. If the
  smallest slice cannot fit the cumulative 256/400 B cap with ~150 B stack reserve, record
  rejection/no-adoption and retain immediate HP. Ownership note: `BattleFeedback.cpp` is dormant
  in shipping; any change there alone changes no shipping pixels.
- **nif — optional reactions for current 48px scene.** Current path: `BattleScene::draw` draws
  two 48x48 masked sprites at opponent `(0,0)` and player `(80,0)` with immediate HP/badges/pips
  and separate pick-row/menu/result footer; there is no target reaction, lean, faint blink,
  projectile or ground motion today. Pin: one target-only treatment at current 48px bounds and
  single compact feedback/footer semantics, preserving footer, actor ownership, 29/68 timing,
  switch/escape/terminal behavior and input ownership. Test zero damage, self-hit, KO, switch,
  accelerated feedback; no 32px diagonal layout/black-on-white panel. Fit cumulative cap or
  record no-adoption.
- **jp8.3.18 — optional animation groups for current shipping profile.** Current path:
  compact duel resolves move type relations in `BattleSession`/`DuelKernel` and renders only
  the static type icon/reveal icon + caption/damage footer; `BattlePresenter` attack
  treatments (`Projectile`/`PhysicalWave`) are compiled out by `CGFX_BATTLE_COMPACT_RESULT` and
  not reachable in shipping. Pin: first choose/record whether animation is a compact-profile
  feature or detailed-demo-only change; if compact, freeze deterministic move-category mapping
  and rendering bounds inside 128x64 without overwriting HUD/footer unexpectedly, keep white-on-
  black empty-background compact storage, compact results, voluntary switching and input
  ownership, no per-frame metadata, 29/68 timing intact, test zero damage/self-hit/KO/switch/
  accelerated feedback, fit cumulative cap or record no-adoption. Detailed profile-only changes
  cannot be claimed as shipping acceptance.
- **86e — redraw optional battle effect assets against current profile usage.** Current path
  uses only `battleSprites48` (48x48, 128 masked frames), `duelIcons` (8x8, 14 frames) and
  text/glyph rasters; wave/beam 32x32 sheets and `battleMenu` image are not drawn by compact
  duel scene (action labels are dynamic glyph text; `images/battleMenu_128x24.png` is legacy/
  detailed). Pin: inventory actually used assets, freeze frame geometry/mask/order/stride,
  and make an **asset-only** change with zero firmware/static growth, `make gen` from canonical
  PNG/TOML, identical generated offsets/declaration order and `make test-pack-parity` when
  packed bytes change. Preserve IDs/frame mapping (species 0..63, pair orientation, PLUSMASK,
  8x8 icon frames and alpha/transparent edges). Redrawing unused effect sheets alone has no
  current shipping pixels; if adopted treatment needs new dispatch/render code, it belongs to
  the shared cumulative cap and pinned mapping, or record explicit no-adoption.
- **jp8.3.18.1 — self-target animation bug (child of jp8.3.18).** Current compact shipping has
  no wave/beam dispatch and no self-target animation path; original bug targets detailed
  `BattlePresenter` only. Pin: do not add a shipping animation framework to fix an unused path;
  if detailed-profile-only, keep it out of shipping acceptance; if compact treatment is chosen,
  name current render path/self-target cue within shared cap or record explicit rejection.
  Preserve normal targeted mappings and current timing/messages.

## 8. Stale docs / premises observed (not edited)

- `docs/battle-presentation-research.md` (2026-10-06) describes 32x32 sprites at `(0,0)`/`(96,0)`,
  30x2 HP fills, `BattlePresenter` 42/21/31/52 stages and proposed stagger/drain; superseded by
  48px compact duel profile.
- `docs/battle-art-only-spike.md` (2026-10-06) describes 32x32 wave/beam/effect frames,
  `BattlePresenter::draw` white feedback panel at `(0,40,128,24)`, and four baked fight-menu
  states; not current compact shipping path.
- `docs/battle48-spike.md` / `docs/battle48-spike.html` describe an earlier 48px options/moves
  spike (FOE/YOU center labels, four move choices, PP detail, feedback overlay of bottom sprite
  rows, 27,678 B flash/1,787 B static); current duel uses pick row/action page/items/party and
  typed footer. Treat as historical.
- `docs/slim-battle-spike-design.md` describes the earlier slim contract (26-tick hold/4-tick
  fresh A, old menu page set, 163 B session, `battle_slim_feedback_test.hpp` paths); historical
  planning artifact, not current implementation. Current code has 68-tick duel Result and 42/
  10 dormant `BattleFeedback` constants; session/feedback/menu sizes changed with duel work.
- `tst/fxdatatest/duel_resource_test.hpp` `renderFrame()` calls
  `modeState.battle.ui.feedback.draw()` while `duelFeedbackActive()` and comments “exactly like
  CreatureGathererFX.ino”, but shipping `ino` does not call it and the `feedback` arm is never
  begun; the call returns early on zero cached lines in normal fixtures. Note stale test comment
  only (test unchanged). Also `ModeState.hpp` comment cites `BattleMode` 148 B (`80-byte
  session + 27-byte UI + 41-byte cache`), while the live assert enforces
  `sizeof(BattleSession)+27+41 <=191`; treat the comment's session/148 numbers as dated and
  the static asserts/tests as authoritative.
- Bead text `jp8.11.20`/`1vk` “7-byte results / 10-byte feedback / 42-tick hold” and
  “28-byte results” are stale versus current 8-byte compact `ActionResult` and 68-tick visible
  duel footer (29-byte legacy result only outside compact profile).

## 9. Verification for this freeze

Documentation-only change: no shipping/test/asset edits. Host evidence available from current
source/tests (`make test BUILD_DIR=build/box-adoption-gate`), including
`tst/duel_session_integration_test.hpp` (29/68 ticks, held-edge no-skip, steady result no
metadata reads, result/choice entry consumption, immediate escape result) and
`tst/duel_view_contract_test.hpp`/`tst/duel_menu_test.hpp`, plus device suites
`test_duel_resources`/`test_duel_session`/`test_battle_duel`/`test_duel_ui*`/`test_stack` and
node `battle48-screen_test.mjs` under `make test-beta-area`. Any optional leaf must rerun its
exact focused checks and resource evidence before acceptance.
