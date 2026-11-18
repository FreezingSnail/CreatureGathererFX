# Program-flash (PROGMEM) audit — 2026-11-16

> **Superseded for the save bucket** by the 2026-11-17 bare-bones trim
> (`docs/save-barebones-2026-11-17.md`): shipping is now 25,940 B flash /
> 1,863 B static. The current save implementation is explained in
> `docs/save-system.md`. The method and the non-save numbers below remain the
> reference attribution.

Scope: internal ATmega32u4 application flash used by the shipping FX firmware at
`HEAD 7da34be` (`Render guide dialog as white text on black`). This is the
28,566-byte `Program:` budget enforced by `make build`, not static SRAM and not
the external FX cart image.

## Current budget

| Metric | Value | Limit | Free |
|---|---:|---:|---:|
| Program flash | **28,566 B** | 29,696 B | **1,130 B** (3.8%) |
| Static SRAM | 1,867 B | 2,160 B project | 293 B |
| `test_stack` low-water | — | 219 B floor | 356 B |
| External FX image | 784,896 B | separate cart flash | — |

Source of the shipping figures: `build/reports/rhs7/final-gate-ykrp/ram.log`.
The external image is `dist/fxdata.bin`; it is not part of the 29,696-byte
internal program-flash budget.

Recent whole-image deltas are measured, not attributed:

| Change | Flash | Delta |
|---|---:|---:|
| First-beta final gate | 27,520 B | — |
| `75sj` visible guide NPC + scripted dialog | 28,538 B | **+1,018 B** |
| `ykrp` white-on-black dialog text | 28,566 B | **+28 B** |

The guide-NPC bead is the clearest recent example of how expensive a seemingly
small content addition can be when it pulls in NPC rendering, a message opcode,
dialog queue/popup, text storage, and authored data.

## Method and confidence

The shipping image is LTO-linked, so ordinary object-file sizes are not useful.
This audit uses an **attribution build** with `-flto-partition=1to1`, which keeps
one LTO partition per translation unit while preserving the shipping flags. It
measured **28,568 B flash / 1,880 B static**, only **+2 B / +13 B** from the
shipping image.

Bytes were attributed with `avr-objdump -d -l`, which retains source-file line
records for inlined code. The 28,568 B attribution build resolves as:

| Part | Bytes |
|---|---:|
| Disassembled code with source attribution | 28,114 |
| `.progmem.data` tables (not in the instruction stream) | 418 |
| `.data` initializer image | 36 |
| **Total** | **28,568** |

Limits of the method:

- These are **linked byte attributions**, not removal deltas. Removing a feature
  can also remove shared helpers, or cause LTO to re-inline the remaining code;
  a real pre/post build is the only acceptance number.
- `run()` (6,516 B) and `main()` (6,434 B) in the shipping ELF are dispatch and
  initialization shells containing inlined code. Their bytes are already
  attributed to the source files below; do not add them to a feature total.
- The `.ino` split is label-based and is the least exact part of the rollup
  (roughly a few hundred bytes of uncertainty between core/battle/world/menus).
  The source-file table is the exact part.

## Feature rollup

Percentages use the 28,568 B attribution total.

| Feature | Bytes | % | Main components |
|---|---:|---:|---|
| **Battle / duel** | **8,932** | **31.3%** | `BattleSession` 2,168; `BattleScene` 1,772; `BattleSetup` 990; `DuelKernel` 766; `BattleMenu` 580; `DuelView` 364; `PpGlyph` 174; battle state machine in `.ino` 1,814; other battle files 304 |
| **Save / journal / storage** | **5,612** | **19.6%** | `Compaction` 2,434; `SaveController` 838; `Journal` 488; save state machine in `.ino` 1,444; `FlashBackend` 170; `StoreRecord` 142; `SaveFile` 96 |
| **World / exploration** | **5,140** | **18.0%** | map drawing in `draw.h` 766; `World` 612; `LureZone` 586; `Encounter` 514; `LureZoneView` 432; `TilePropertyWindow` 418; world state machine in `.ino` 1,608; other world files 204 |
| **Menus + shared UI rendering** | **3,572** | **12.5%** | `InventoryMenu` 866; `Blit` 756; `CollectionMenu` 746; menu code in `.ino` 470; `DialogMenu` 392; `ListView` 168; `Text` 130; `DialogQueue` 44 |
| **Core game loop / mode state** | **1,442** | **5.0%** | `.ino` `run`/`main`/`render`/input/mode dispatch 1,322; `ModeState` 108; `GameState` 12 |
| **Arduino platform** | **1,360** | **4.8%** | libgcc 372; `wiring.c` 300; `ArduboyFX.cpp` 292; `Arduboy2Core.cpp` 224; `Arduboy2.cpp` 108; headers 64 |
| **Creatures / progression** | **842** | **2.9%** | `Creature` 238; `ReadData` 192; `random` 124; `LevelCurve` 96; `Type` 94; status/stat helpers 54; `Player` 14; `.ino` 30 |
| **Items** | **590** | **2.1%** | `Inventory` 324; `ItemNames` 128; `ItemIds` 70; `ConsumableDef` 46; `KeyItems` 22 |
| **PROGMEM tables + init data** | **454** | **1.6%** | `.progmem.data` 418; `.data` 36 |
| **FX cart I/O** | **282** | **1.0%** | `FxRead` 196; `.ino` 86 |
| **Unattributed / vectors / alignment** | **194** | **0.7%** | vector table and no-line bytes |
| **Plants** | **148** | **0.5%** | `PlantStage` 90; `PlantGamestate` 32; `PlantPair` 16; `.ino` 10 |
| **Total** | **28,568** | **100%** | |

The three gameplay-heavy areas are **battle + save + world = 19,684 B (68.9%)**.
Menus and shared rendering add another 3,572 B (12.5%). Tables are not the
problem: all firmware `PROGMEM` tables and initializers together are 454 B.

The save bucket is broken down in `docs/save-flash-audit-2026-11-16.md`. After
removing 136 B of generic menu/flag helpers from the bucket and adding the 60 B
save status table, the save-specific total is **5,536 B (19.4%)**.

## Largest source files

Exact bytes from the 1to1 attribution build.

| Bytes | % | File | What it is |
|---:|---:|---|---|
| 6,784 | 23.7% | `CreatureGathererFX.ino` | loop, state dispatch, input, inlined menu/world/battle glue |
| 2,434 | 8.5% | `src/save/Compaction.cpp` | journal replay/compaction, store boot/validate |
| 2,168 | 7.6% | `src/engine/battle/BattleSession.cpp` | duel turn resolution and session state |
| 1,772 | 6.2% | `src/engine/battle/BattleScene.cpp` | battle screen, HP/pips/caption/choice drawing |
| 990 | 3.5% | `src/engine/battle/BattleSetup.cpp` | battle/duel setup, switching |
| 866 | 3.0% | `src/engine/menu/InventoryMenu.cpp` | inventory and heal page |
| 838 | 2.9% | `src/save/SaveController.cpp` | save state machine, status screen |
| 766 | 2.7% | `src/engine/battle/DuelKernel.hpp` | type fold, damage/relation math |
| 766 | 2.7% | `src/engine/draw.h` | map raster/player drawing |
| 756 | 2.6% | `src/lib/Blit.cpp` | bitmap blitting/fill |
| 746 | 2.6% | `src/engine/menu/CollectionMenu.cpp` | collection/party pages |
| 612 | 2.1% | `src/engine/world/World.cpp` | chunk movement/collision |
| 586 | 2.1% | `src/engine/world/LureZone.cpp` | lure placement/authoring |
| 580 | 2.0% | `src/engine/battle/BattleMenu.cpp` | battle picker/action menu |
| 514 | 1.8% | `src/engine/world/Encounter.cpp` | encounter table load/selection |
| 488 | 1.7% | `src/save/Journal.cpp` | journal append/replay |
| 432 | 1.5% | `src/engine/world/LureZoneView.cpp` | lure overlay/picker/intro |
| 418 | 1.5% | `src/engine/world/TilePropertyWindow.hpp` | tile property cache/lookup |
| 392 | 1.4% | `src/engine/menu/DialogMenu.cpp` | dialog queue/popup |
| 372 | 1.3% | libgcc `lib1funcs.S` | integer divide/multiply helpers |
| 364 | 1.3% | `src/engine/battle/DuelView.hpp` | duel cell view builder |
| 324 | 1.1% | `src/item/Inventory.cpp` | item add/take/query |
| 300 | 1.1% | Arduino `wiring.c` | core timers/interrupts |
| 292 | 1.0% | `ArduboyFX.cpp` | cart command/data reads |
| 238 | 0.8% | `src/creature/Creature.cpp` | creature load/level/exp |

## Largest routines

1to1 attribution sizes. Shipping LTO clones differ; for example
`duelResolveRound` is 1,692 B in the shipping ELF versus 1,304 B here.

| Bytes | Routine | Feature |
|---:|---|---|
| 1,304 | `battle::BattleSession::duelResolveRound` | battle |
| 820 | `saveStepAdvance` | save |
| 614 | `drawMapFast` | world |
| 604 | `storeBoot` | save |
| 522 | `save::validate` | save |
| 512 | `Blit::draw` | UI |
| 510 | `BattleFlow::update` | battle |
| 474 | `PpGlyph::draw` | battle |
| 402 | `Encounter::load` | world |
| 358 | `battle::applySwitch` | battle |
| 356 | `drawDuelChoice` | battle |
| 302 | `FxRead::bytes` | FX I/O |
| 298 | `save::replay` | save |
| 284 | `captureLiveSaveState` | save |
| 272 | `collectionMenuWorldInput` | world |
| 266 | `awardOrdinaryWildExp` | battle |
| 258 | `CollectionMenu::drawList` | menus |
| 244 | `Blit::fillRect` | UI |
| 230 | `duelCommitOpponent` | battle |
| 222 | `duelCaption` | battle |
| 220 | `runWarpVM` | world |
| 218 | `battle::initializePlayer` | battle |
| 216 | `drawInventoryMenu` | menus |
| 214 | `scaleDamage` | battle |
| 212 | `interact` | world |

## PROGMEM tables

The firmware's internal `PROGMEM` data is small relative to code:

| Bytes | Contents |
|---:|---|
| 203 | `LEVEL_EXP` tables and item width characters |
| 60 | save status text (`saving` / `failed`) |
| 60 | menu labels (`MENU`, `BAG`, `COLLECTION`, `SAVE`, `PARTY`, …) |
| 32 | creature name lengths |
| 32 | PP glyphs and battle HP labels |
| 13 | Arduboy LCD boot program |
| 18 | lure/core small tables |
| **418** | **total `.progmem.data`** |
| 36 | `.data` initializer image copied to SRAM at boot |
| **454** | **total table/init cost** |

The firmware draws text through the external FX font (`fontTrimmed`); the old
`Font4x6.cpp` `font_images` table is not linked into the shipping image. There
is no hidden 1 KB internal font table to reclaim.

## Compiled out / zero-cost in this image

- **Audio**: `CGFX_AUDIO=0`; no `audio`, `atm_`, `music`, or `osc` symbols in
  the shipping ELF. Audio cost in this image is zero.
- **Arena demo**: not compiled; no `arena` symbols.
- **USB serial stack**: the custom no-USB `main` leaves no USB/CDC/WString code
  in the image.
- **Full world VM**: the compact warp VM is selected; only the compact path is
  linked.

## Where to trim if flash becomes tight

1. **Save/journal (5,612 B, 19.6%)** — the largest single non-battle
   subsystem and the biggest source file after the loop. `Compaction.cpp` alone
   is 2,434 B; `saveStepAdvance` is 820 B. This is the first place to look for
   a meaningful reduction without touching battle content.
2. **Battle/duel (8,932 B, 31.3%)** — the largest feature. `BattleSession` +
   `BattleScene` + `BattleSetup` + `DuelKernel` + `BattleMenu` account for
   6,276 B before the battle state machine in the `.ino`. Trimming presentation
   or setup paths here has the largest absolute upside.
3. **World (5,140 B, 18.0%)** — map drawing, lure/encounter, and
   tile-property lookup are the main pieces. `drawMapFast` + `World` +
   `LureZone` + `Encounter` are 2,326 B.
4. **Menus/UI (3,572 B, 12.5%)** — `InventoryMenu` + `Blit` +
   `CollectionMenu` are 2,368 B. Table/label trimming alone cannot recover
   meaningful flash.

Do not plan a trim from `PROGMEM` tables: the entire table/init cost is 454 B,
and most of that is progression/menu text that would have to move elsewhere.

## Reproduction

The attribution build and its map are retained under `build/progmem-audit/`
(`1to1/CreatureGathererFX.ino.elf`, `link-1to1.map`, `1to1-build-clean.log`).
The derived tables are `attribution-1to1.txt` and `rollup.txt`.

```sh
make build BUILD_DIR=build/progmem-audit/1to1 \
  ARDUINO_BUILD_PATH=build/progmem-audit/arduino-build-1to1 \
  AVR_FLASH_BUDGET=29696 AVR_STATIC_RAM_BUDGET=2160 \
  AVR_SHIPPING_BUILD_PROPERTIES='--build-property "compiler.cpp.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -DCGFX_SHIPPING_NO_USB -fno-inline-small-functions -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_COMPACT_WARP_VM -DCGFX_DUEL_BATTLE" --build-property "compiler.c.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X" --build-property "compiler.c.elf.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -flto-partition=1to1 -Wl,-Map=build/progmem-audit/link-1to1.map"'

avr-objdump -d -l -C build/progmem-audit/1to1/CreatureGathererFX.ino.elf \
  > build/progmem-audit/1to1/disasm.lst
python3 build/progmem-audit/attribute.py build/progmem-audit/1to1/disasm.lst
python3 build/progmem-audit/rollup.py
```

The `-Wl,-Map` argument must be absolute when passed through the Arduino CLI;
the audit build used the absolute path under this repository's
`build/progmem-audit/`.

The attribution scripts are analysis-only and live in the disposable
`build/progmem-audit/` tree; they are not part of the firmware build.
