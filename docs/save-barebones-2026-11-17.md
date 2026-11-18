# Bare-bones save trim — 2026-11-17

Strips runtime validation and the status screen from the save subsystem while
keeping both store pages, the journal and the v3 wire format. Tests own the
well-formedness checks.

> **Later capacity change (2026-11-17, aw77):** the collection was expanded
> from 64 to 128 slots after this report. The measurements and 64-slot wording
> below describe the state at trim time; `docs/save-system.md` documents the
> current 128-slot layout.

## Measured result

Final gate PASS, 35/35 device suites, shipping build.

| Metric | Before | After | Delta |
|---|---:|---:|---:|
| Program flash | 28,566 B | **25,942 B** | **−2,624 B** |
| Flash free of 29,696 B | 1,130 B | **3,754 B** | +2,624 B |
| Static SRAM | 1,867 B | 1,863 B | −4 B |
| `test_stack` headroom | 356 B | 374 B | +18 B |

The save subsystem dropped from 5,536 B to roughly 2.9 KB (estimated; the final
split was not re-attributed, so the whole-image delta is the authoritative
number).

## Removed

| Component | Bytes (1to1 attribution) |
|---|---:|
| `validate` — header/body checksums + 64-record scan (then capacity) | 546 |
| `checksum` rolling checksum | 82 |
| `blank` 64-byte erase verify | 44 |
| `recordValid` store-record scan | 32 |
| `assignmentValid` party/HP validation | 116 |
| `saveFileValid` + `saveSnapshotByteValid` + `savePartySlotsValid` | 142 |
| `journalCheck` + journal read-back verification + torn-tail refusal | ~110 |
| `drawSavingStatus` + `saving`/`failedText` glyph tables | 128 + 60 |
| `SaveStep::Failed` + `VerifySpare`/`Verify`/`VerifyJournalErase`/`ClearVerify`/`ClearCommit` states | ~210 |
| cleanup-flag handling + boot journal replay | ~60 |
| `bootRecoveryFailed`/`failedBoot`/retry-cancel input | ~150 |
| Other small helpers | ~500 |

The snapshot validators moved to `src/save/SaveFile.cpp` under `#ifdef TEST`,
so the host suite still runs them against authored data while the shipping
image links nothing.

## Kept, and why

- **Both store pages, generation selection and the commit marker.** A torn
  checkpoint write is still detectable by magic + commit bytes alone
  (`pageValid`, ~30 B), so an interrupted save keeps the previous checkpoint.
- **The journal** (4 KB, 256 × 16-byte records). The 64-slot collection at the time cannot
  live in RAM (64 × 8-byte store records plus party state), so captures,
  evolutions and party changes are journaled to the save flash as they happen:
  the journal is the collection's storage, not a durability guarantee. It is
  write-through (one 16-byte write, no read-back); `journalDecode` gates on the
  pad byte only, and the pending-slot read path decodes the payload directly.
- **The journal is erased at every boot.** The checkpoint is the sole
  authority: nothing unsaved survives a power cycle, so a boot can never mix
  pre-save mutations into the committed state. This also removes the cleanup
  flag, the boot replay path, and the torn-tail refusal (boot erases the whole
  sector, so a torn record cannot strand later records or survive into another
  session).
- **`maxHP`** (88 B). The v3 record still means `hpEncoded == 0` as "full HP",
  and evolution rescales HP through it. Keeping it avoids a wire-format break.
- **Wire format stays v3.** Header checksum/liveCount/cleanup fields are
  written as zero. Old saves on a device continue to load.

## Behavior changes (intentional)

- No runtime snapshot/record validation or checksumming. A committed page with
  valid magic + commit bytes boots and its bytes decode verbatim; the version
  byte is ignored. Corrupt magic falls back to the other page or a fresh start.
- The journal is cleared at every boot: unsaved captures, evolutions and party
  changes are lost on power-off. That is expected — the player did not save.
- Torn journal writes are accepted (the 15-of-16-byte case); the pending record
  payload folds into the next checkpoint instead of being rejected.
- The save sequence can no longer fail: no failure screen, no A-retry/B-cancel.
  The screen shows nothing during the multi-frame save.
- `storeAssign`/`storeRemove` do not enforce party/HP/record rules; tests and
  authoring own them.

## Verification

- `make test`: **227,465 passed / 0 failed**.
- `make testvm`: 286 passed / 0 failed.
- `make fxtest-compile-all`: all suites compile.
- Device spikes: `test_save` 346/0, `test_save_cuts` 4786/0,
  `test_save_flags` 27/0, `test_journal_boot` 288/0, `test_world_bag` 113/0.
- `make final-gate` (ARDENS set): **PASS**; 35/35 device suites;
  `test_stack` 7/0, painted headroom 374 B; RAM report
  `build/final-gate/ram.log`: flash 25,942 / 29,696, static 1,863 / 2,160.
- `node --test tools/tests/battle48-screen_test.mjs`: 7/7 (updated to assert
  the status tables are gone and `drawStatus` is a no-op).

The device read-budget proofs in `tst/fxdatatest/menurun_test.hpp` moved with
the code: a box-to-party swap now performs 1 FX read (was 3) and a full-HP
swap 2 (was 4).

Note: the final gate regenerated `tst/fxdatatest/generated/version_data.hpp`
with the locally installed `cgfx-tools 0.3.0+g55501d10` stamp; it was reverted
to the pinned `0.3.0+gfe328be2` identity.

The previous audits (`docs/progmem-audit-2026-11-16.md`,
`docs/save-flash-audit-2026-11-16.md`) describe the pre-trim design and remain
as historical snapshots. The current implementation is explained end-to-end in
`docs/save-system.md`.
