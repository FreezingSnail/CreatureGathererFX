# Save / journal flash audit — 2026-11-16

> **Historical snapshot** of the pre-trim design. The 2026-11-17 bare-bones
> trim (`docs/save-barebones-2026-11-17.md`) removed the validation, checksum,
> status-screen and failure-recovery code listed below: whole-image flash fell
> from 28,566 B to 25,942 B (−2,624 B). The current implementation is explained
> in `docs/save-system.md`. The 64-slot capacity and 512/624-byte figures below
> are historical; the collection is now 128 slots (aw77, 2026-11-17).

Scope: the save, journal, compaction and flash-backend code in the shipping FX
firmware at `HEAD 7da34be`. This is the internal ATmega32u4 program-flash cost
(`Program: 28,566 B`), not the external FX save-flash layout and not SRAM.

Related audit: `docs/progmem-audit-2026-11-16.md` (whole-image feature split).

## Headline

The save subsystem is the second-largest feature in the image.

| Measure | Bytes | Share of 28,568 B image |
|---|---:|---:|
| Save-specific code (excluding generic menu/flag helpers) | **5,476** | 19.2% |
| Save status glyph tables in `.progmem.data` | **60** | 0.2% |
| **Save-specific total** | **5,536** | **19.4%** |
| Main-audit save bucket (includes 136 B generic `push`/`getFlag`/`setFlag`) | 5,612 | 19.6% |

The main audit’s save bucket is 5,612 B because its `.ino` attribution included
136 B of generic `DialogMenu::push`, `GameState::getFlag` and `GameState::setFlag`
code that happens to sit next to save code. Those helpers are not part of saving
and would remain if the save feature were removed.

## Cost by file

1to1 attribution build, shipping flags. File totals are additive.

| File | Bytes | Share of save | Role |
|---|---:|---:|---|
| `src/save/Compaction.cpp` | **2,434** | **44.0%** | store boot/validate, journal replay/append, store record access |
| `.ino` save state machine | **1,308** | **23.6%** | cross-frame save sequence, snapshot encode/validate, store inserts |
| `src/save/SaveController.cpp` | **838** | **15.1%** | snapshot capture, load, status screen, new-game seeding |
| `src/save/Journal.cpp` | **488** | **8.8%** | journal record encode/decode/check/append/replay/erase |
| `src/save/FlashBackend.hpp` | **170** | **3.1%** | FX save-flash erase/read/write/busy wrappers |
| `src/save/StoreRecord.hpp` | **142** | **2.6%** | 8-byte store record encode/decode/address |
| `src/save/SaveFile.cpp` | **96** | **1.7%** | 96-byte snapshot encode and byte validation |
| Save status text in `.progmem.data` | **60** | **1.1%** | `saving` / `failed` glyphs |
| **Total** | **5,536** | **100%** | |

## Component inventory

Sizes below are linked label/symbol sizes from the 1to1 attribution build. LTO
inlines helpers into callers, so individual rows are **not independently
removable** and can share helper bytes. The section tables are overlapping views
(by subsystem and by function), not a partition. The file totals above are the
additive numbers.

### 1. Commit sequence — `.ino` save state machine (1,308 B)

This is the code that runs once per save, across multiple frames.

| Bytes | Component | What it does |
|---:|---|---|
| 820 | `saveStepAdvance` | 13-state machine: erase spare, verify blank, copy 96-byte snapshot, copy 64 store records, write header, commit, validate, erase journal, verify journal erase, clear commit, done/failed |
| 192 | `SaveController::advance` | per-frame wrapper; starts a WORLD-returning save, handles Done/Failed, A retry, B cancel, audio resume |
| 66 | `saveFileEncode` | packs `SaveFile` into the 96-byte wire image |
| 46 | `saveFileValid` | validates party slots and all snapshot bytes before erasing the spare sector |
| 54 | `storeAdd` | finds a free store record (then 64 slots) and appends it |
| 38 | `storeRecordEncode` | packs the 8-byte store record |
| 22 | `storePartySlot` | reads the cached party slot |
| 22 | `storeInstanceHP` | decodes HP from a record (or derives max HP) |
| 40 | `commitGathered` | writes a captured creature into the store |
| 8 | `putWord` | writes the header generation/checksum word |
| **1,308** | **total** | |

The 13 states are `PrepareSpare`, `VerifySpare`, `CopySnapshot`, `CopyStore`,
`StoreHeader`, `Commit`, `Verify`, `EraseJournal`, `VerifyJournalErase`,
`ClearCommit`, `ClearVerify`, `Done`, `Failed`. One state advances per frame
while `flash.busy()` is false.

### 2. Boot, validate and load — `Compaction.cpp` + `SaveController.cpp`

| Bytes | Component | What it does |
|---:|---|---|
| 604 | `storeBoot` | reads both store sectors, chooses the newest valid one, decodes the 96-byte snapshot, replays the journal into pending state |
| 516 | `validate` | checks the 16-byte header, 96-byte snapshot, 64 store records, party slots, both checksums and live-record count |
| 176 | `SaveController::load` | applies the loaded snapshot to player location, flags, party, plants, inventory and battle inventory |
| 96 | `storeFresh` | initializes a blank store: clears journal and verifies the store sector is erased |
| 88 | `maxHP` | derives max HP from level/species for HP validation |
| 82 | `checksum` | two-byte rolling checksum over header/snapshot/store |
| 76 | `seedParty` | writes the initial three party records on a new game |
| 46 | `pendingEntry` | finds a pending journal entry for a slot |
| 44 | `blank` | verifies a 64-byte block is erased |
| 32 | `recordValid` | validates one 8-byte store record |
| 116 | `assignmentValid` | validates a party assignment against slot/HP/max-HP rules |
| **1,876** | **listed** | overlaps with `storeBoot`/`validate`; not additive |

`storeBoot` + `validate` alone are **1,120 B**, the single largest save
sub-block: this is the price of crash-safe dual-sector selection and integrity
checking.

### 3. Journal and compaction — `Journal.cpp` + `Compaction.cpp`

| Bytes | Component | What it does |
|---:|---|---|
| 440 | `Compaction::append` (symbol size) | builds a log record, appends it to the journal, updates the journal tail, immediately replays it into pending state |
| 298 | `Compaction::replay` | applies one journal record to pending records/party, validates store adds and assignments |
| 204 | `journalAppend` | blank-checks the tail, writes 15 bytes, reads back, writes the 16th commit byte, reads back, waits for flash |
| 88 | `journalReplay` | scans all 256 records, decodes until the first invalid record, applies each record |
| 68 | `journalDecode` | checks the commit byte and check byte, unpacks seq/op/slot/payload |
| 52 | `journalEncode` | packs seq/op/slot/payload, computes check, writes 0xA5 pad |
| 28 | `journalCheck` | complement-XOR check byte |
| 18 | `journalErase` | erases the 4 KB journal sector and resets the tail |
| 14 | `journalBlank` | checks a 16-byte record is erased |
| 4 | `journalLength` | returns the cached tail |
| 12 | `journalCount`/`journalInit`/remainder | initial scan/tail setup |
| **1,226** | **total** | 488 B in `Journal.cpp` + 738 B of `append`/`replay` in `Compaction.cpp` |

The journal is one 4 KB sector (256 records × 16 B). It exists so store changes
and party assignments between checkpoints do not require a full 4 KB erase +
rewrite each time. This block is expensive because it buys write reduction and
torn-write recovery.

### 4. Store record access and compaction helpers — `Compaction.cpp`

| Bytes | Component | What it does |
|---:|---|---|
| 252 | `storeRead` | reads a pending journal record or an active-sector record |
| 74 | `storeWrite` | appends a `StoreAdd` record |
| 58 | `storeAssign` | validates and appends a party assignment |
| 54 | `saveBegin` | chooses the spare sector, resets checksums/count/step |
| 20 | `saveInProgress` | reports whether a sequence is active |
| 16 | `empty` | clears a record to tombstone id 255 |
| 6 | `storePartySlot` | cached party slot |
| 6 | `storePartyHP` | cached party HP |
| 6 | `storeSetPartyHP` | cached party HP write |
| 4 | `journalLength` | journal tail |
| **~496** | **listed** | store-record helpers are in §8; boot/journal rows are in §2/§3 |

`storeEvolve`, `storeRemove`, `storePartyHP` and related helpers are small and
mostly inlined; they do not have standalone linked symbols in the shipping ELF.

### 5. Snapshot capture and load — `SaveController.cpp` (838 B)

| Bytes | Component | What it does |
|---:|---|---|
| 284 | `captureLiveSaveState` | snapshots location, flags, party slots/HP, plant stages/pairs/ticker, inventory and key items; syncs battle HP first |
| 176 | `load` | restores the snapshot into live game state |
| 128 | `drawSavingStatus` | fills the screen and draws six 5×5 glyphs from internal flash |
| 76 | `seedParty` | initial party records on a new game |
| 46 | `SaveController::begin` | pauses audio, captures snapshot, starts sequence, switches to SAVING |
| ~128 | inlined/other | `drawStatus`, `bootRecoveryFailed`, `saveInProgress`, generic helpers |

The `SaveController::begin` linked symbol is 448 B including
`captureLiveSaveState`; the table splits those bytes so they are visible
separately. The save snapshot itself is 96 B in RAM (`SaveFile saveState`),
separate from the 96-byte wire image.

### 6. Flash backend — `FlashBackend.hpp` (170 B)

| Bytes | Component | What it does |
|---:|---|---|
| 126 | `writeBytes` | page-boundary split, write enable, seek, write bytes, wait for busy |
| 22 | `readBytes` | `FX::readSaveBytes` wrapper |
| 12 | `eraseSector` | `FX::eraseSaveBlock` |
| 10 | `busy` | status-read wrapper |
| **170** | **total** | |

### 7. Snapshot and record validation — `SaveFile.cpp` (96 B)

| Bytes | Component | What it does |
|---:|---|---|
| 54 | `savePartySlotsValid` | rejects slots ≥64, duplicates and invalid sentinels |
| 42 | `saveSnapshotByteValid` | range-checks inventory and reserved snapshot bytes |

### 8. Store record helpers — `StoreRecord.hpp` (142 B)

| Bytes | Component | What it does |
|---:|---|---|
| 70 | `storeRecordDecode` | id, exp, attackMask, reserved, hpEncoded |
| 36 | `storeRecordEncode` | inverse of decode |
| 30 | `storeRecordAddr` | active base + 112 + slot × 8 |
| 6 | other | static/inline remainder |

## What is actually persisted

### `SaveFile` snapshot — 96 bytes

| Bytes | Field |
|---:|---|
| 2 | player location (little-endian) |
| 8 | game flags (`FLAG_BIT_ARRAY`) |
| 3 | party slots |
| 3 | party HP |
| 8 | plant stages |
| 2 | plant pairs |
| 1 | plant ticker |
| 24 | lures |
| 8 | consumables |
| 4 | key items |
| 33 | future/reserved |
| **96** | **total** |

### Store record — 8 bytes × 64 slots (then capacity)

| Bytes | Field |
|---:|---|
| 1 | species id (`0xFF` = tombstone) |
| 2 | experience |
| 1 | folded 5-bit attack mask |
| 3 | reserved (always 0) |
| 1 | encoded HP: 0 = default/full, otherwise HP + 1 |
| **8** | **total** |

The store sector holds 64 records (512 B) at the time plus the 96-byte snapshot and a
16-byte header. The second store sector is the spare.

### Journal record — 16 bytes × 256 records

| Bytes | Field |
|---:|---|
| 1 | sequence |
| 1 | op (`StoreAdd`=2, `StoreRemove`=3, `PartyAssign`=4) |
| 2 | slot |
| 10 | payload |
| 1 | check byte (complement XOR of bytes 0–13) |
| 1 | commit/pad byte (`0xA5`) |
| **16** | **total** |

### External save-flash layout

From `fxlayout.toml` / `src/fxdata.h`:

| Offset | Size | Region |
|---:|---:|---|
| `0x000000` | 4 KB | `save_main` |
| `0x001000` | 4 KB | `save_log` (journal, 256 × 16 B) |
| `0x002000` | 4 KB | `save_store_a` (active/spare) |
| `0x003000` | 4 KB | `save_store_b` |
| `0x004000`–`0x007000` | 16 KB | reserved save sectors |
| **32 KB** | | total `dist/fxdata-save.bin` |

This external layout is separate from the 29,696 B internal program flash.

### Runtime cost of one checkpoint

The program-flash cost buys a sequence that is deliberately cautious with the
external save flash. One full checkpoint is approximately:

| Operation | Approximate external-flash work |
|---|---:|
| Erase spare store sector | 4 KB erase |
| Verify spare is blank | 4 KB read |
| Write snapshot | 96 B write |
| Write 64 store records | 512 B write |
| Write header + commit | 16 B write |
| Validate new checkpoint | ~624 B read |
| Erase journal | 4 KB erase |
| Verify journal erase | 4 KB read |
| Clear commit | 1 B write + 1 B read |

That is roughly **8 KB of erase + 8.6 KB of reads + 625 B of writes per save**,
spread across frames. This is why `saveStepAdvance` is a state machine and why
the status screen exists; it is also why the journal exists for between-save
changes.

## Why the save code is expensive

The bytes are not spent on the 96-byte snapshot. They are spent on making the
save **crash-safe**:

- **Two store sectors + newest-generation selection** (`storeBoot` 604 B,
  `validate` 516 B attributed / 546 B symbol) let an interrupted save leave the
  previous checkpoint intact.
- **Header/body checksums and a 64-record validity scan (then capacity)** (inside `validate`)
  detect torn or partially erased sectors.
- **A 4 KB journal** (`journalAppend` 204 B, `append` 440 B, `replay` 298 B,
  `journalReplay` 88 B, encode/decode/check helpers ~150 B) avoids a full
  checkpoint for every store mutation.
- **A 13-state cross-frame commit sequence** (`saveStepAdvance` 820 B) keeps
  each flash operation short enough to coexist with rendering and input.
- **A status screen** (`drawSavingStatus` 128 B + 60 B glyph tables) gives
  feedback during the multi-frame erase/write sequence.

## Trim levers

These are static attributions, not measured removal deltas. A real feature
removal needs an isolated pre/post build.

| Candidate | Approx. flash | Risk / effect |
|---|---:|---|
| Remove the save status screen and use a blank/simple indicator | **188 B** (128 + 60) | Low risk, but a 4 KB erase is visible; feedback matters |
| Remove new-game `seedParty` and inline its three writes | **76 B** | Low risk, new-game path only |
| Simplify failure retry/cancel in `SaveController::advance` | up to **192 B** | Medium risk; failure recovery is a real hardware state |
| Remove snapshot byte validation (`saveFileValid` + `saveSnapshotByteValid` + `savePartySlotsValid`) | ~**142 B** | Medium–high risk; malformed/torn snapshots become playable state |
| Drop the journal and write store changes directly | ~**1.2 KB** potential | High risk/behavior change: more full checkpoint writes and wear, or lost incremental changes |
| Drop dual-sector A/B and use one checkpoint | ~**1 KB** potential (boot/validate/commit simplification) | High risk: interrupted save can lose the only checkpoint |
| Simplify header/record validation | several hundred B | High risk: corruption detection is the point of the current design |
| Remove store evolution (`storeEvolve`) | inlined, not separately sized | Gameplay change; evolution currently persists on collection open/assignment |

The cheapest *safe* save trim is the status screen + new-game seeding, about
**264 B**. Recovering 1 KB or more means changing the persistence contract
(journal, dual-sector checkpoints, or validation), not micro-trimming functions.

### Not included in the 5,536 B

- `storeEvolve` is inlined into collection/menu code, so its bytes are counted
  in the menus bucket rather than here. It is a cross-feature save cost.
- The `SaveFile saveState` buffer, `scratch[64]`, pending/party arrays and
  journal tail are static SRAM, not program flash. About 219 B of static SRAM
  belongs to the save subsystem.
- Generic `memcpy`/`memset`/menu/flag helpers that happen to be inlined next to
  save code are not counted as save-specific.
- Device-test images (`test_save`, `test_save_cuts`, `test_save_flags`,
  `test_journal_boot`) have their own flash budgets and are not part of the
  5,536 B shipping figure.
- External save-flash wear and wall-clock time are runtime costs, not progmem.

## Method and reproduction

This audit reuses the `-flto-partition=1to1` attribution build from
`docs/progmem-audit-2026-11-16.md` (`28,568 B` flash, `+2 B` from shipping).
Save bytes were extracted from the same `avr-objdump -d -l` disassembly and
cross-checked against `avr-nm --print-size --size-sort`.

Retained evidence:

- `build/progmem-audit/1to1/CreatureGathererFX.ino.elf`
- `build/progmem-audit/link-1to1.map`
- `build/progmem-audit/attribution-1to1.txt`
- `build/progmem-audit/rollup.txt`
- `build/progmem-audit/save_detail.py`

Function rows overlap because LTO inlines helpers; the source-file totals are
the additive numbers. The external save layout and runtime erase/write behavior
are not included in the internal program-flash total.
