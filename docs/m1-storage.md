# M1 collection checkpoint design

> **Historical / superseded (2026-11-17).** This is the M1 design contract for
> the pre-trim v3 checkpoint. Shipping firmware no longer performs the
> validation, Fletcher-16 checksums, journal replay, cleanup flag, blank
> verification or boot failure handling described below: the 2026-11-17
> bare-bones trim removed them (`docs/save-barebones-2026-11-17.md`). Current
> behavior is documented in `docs/save-system.md`; current shipping measures
> **25,940 / 29,696 B program flash and 1,863 / 2,160 B static SRAM**, and it
> performs no snapshot, record or checksum validation at runtime. The format
> tables and dated audit sections below are retained as the historical record of
> the M1 design. The live collection capacity is **128 slots** (aw77,
> 2026-11-17); dated cut matrices and test evidence below retain the 64-slot
> values observed when they ran.

This contract superseded the detached store/SaveFile designs in `lzc`,
`jp8.2.8`, and `jp8.2.9`, and described the v3 checkpoint format then
implemented by `src/save/Compaction.cpp`, `SaveFile.{hpp,cpp}`,
`StoreRecord.hpp` and `Journal.cpp`. The earlier uncommitted over-budget
prototype (`docs/m1-storage-candidate.md`, ~29k–30k B flash) is historical
evidence only and was not this implementation. The remaining M1 children
(jp8.2.4 → jp8.2.7) completed feature and endurance proofs on that foundation;
they did not redesign the format.

**Current implementation note:** shipping keeps the 8-byte record and 96-byte
snapshot wire formats and the 16-byte journal record, but it validates no
snapshot or record data at runtime. `storeAssign`/`storeRemove` do not enforce
party/HP/record rules, the journal is erased at every boot instead of replayed,
and header bytes 8–13 are written as zero (live count, cleanup flag and
checksums are gone). Host tests and the authoring pipeline own content rules.

## Product scope

The initial collection holds **64 creature instances, including the three party
members**. Duplicate species with different experience and moves are supported.
Capacity is finite; a full collection refuses an add without overwriting anything.
Saving is explicit. No box UI or battle acquisition integration is required for
the first slice.

Slots 0 through 63 are stable across saves. Removing a creature writes a tombstone;
the allocator can reuse an unreferenced tombstone. Never remove or reuse a slot
still assigned to the party. There is no tombstone squeeze or party remapping.

## One coherent checkpoint

The M1 design used the existing `save_store_a` (0x2000) and `save_store_b`
(0x3000) sectors as alternating complete checkpoints. Each contains the small
state snapshot and the collection. `save_log` remained at 0x1000. `save_main`
and all four reserved sectors were unused by v3. Existing declarations and
offsets remained unchanged. Shipping still uses this sector map; `save_main` is
only a reserved layout name with no code reader or writer.

All integers are explicitly serialized little-endian. Never persist runtime
`Creature`, enum, or compiler-dependent struct representations.

| Checkpoint offset | Bytes | Meaning |
| --- | ---: | --- |
| 0 | 2 | Magic bytes 0x43, 0x47 |
| 2 | 1 | Version 3 |
| 3 | 1 | Header size 16 |
| 4 | 2 | Generation, modulo 65536 |
| 6 | 1 | Capacity 128 |
| 7 | 1 | Snapshot size 96 |
| 8 | 1 | Live creature count, 0 through 128 |
| 9 | 1 | Cleanup pending: 1 initially, cleared to 0 after journal erase |
| 10 | 2 | Fletcher-16 over all 608 body bytes |
| 12 | 2 | Fletcher-16 over header bytes 0 through 11, normalizing byte 9 to 1 |
| 14 | 2 | Commit bytes 0xA5, 0x5A, written last |
| 16 | 96 | SaveFile v3 snapshot |
| 112 | 1024 | Exactly 128 eight-byte StoreRecords |

The occupied extent is [0, 1136). The sole record address helper is
`checkpointBase + 112 + slot * 8`, with `slot < STORE_CAPACITY` enforced before reads/writes.
Unoccupied records have id 0xFF; other bytes are canonical zero. At the M1
checkpoint, StoreRecord was id(1), exp(2), moves(4), hpEncoded(1). Shipping
later adopted the folded 5-bit mask layout: id(1), exp(2), attack mask(1),
reserved(3), hpEncoded(1), with the same byte-7 HP meaning. Experience
determines level. Byte 7 is backward-compatible per-instance HP: zero means
legacy/default full HP; values
1 through 255 encode actual HP as `value - 1`, including KO as 1. Authored data
must keep every supported maximum at or below 254 so the encoding is lossless.
Tombstones always encode byte 7 as zero.

The fixed 96-byte snapshot is:

| Snapshot offset | Bytes | Meaning |
| --- | ---: | --- |
| 0 | 2 | Player location |
| 2 | 8 | Flags; current flags followed by zero extension bytes |
| 10 | 3 | Party slot IDs; 0xFF means empty |
| 13 | 3 | Party HP |
| 16 | 8 | Plant stage bytes |
| 24 | 2 | Plant pair bytes |
| 26 | 1 | Plant ticker |
| 27 | 24 | Lure counts |
| 51 | 8 | Consumable counts |
| 59 | 4 | Key-item bitset; unused bits zero |
| 63 | 33 | Future state, zero initialized |

The M1 design validated snapshot bounds and counts. An occupied party slot had
to refer to a live creature, and party references had to be distinct. There was
no separate SaveFile checksum or append envelope: checkpoint integrity covered
the snapshot. Header cleanup values other than 0 or 1 were invalid. The stored
live count had to equal the number of non-tombstone records, and StoreAdd had to
reject id 0xFF.

Shipping after the trim does none of this at boot: the snapshot is not
validated, live count/cleanup are not read, and the version byte is ignored.
Any page that passes magic + commit is decoded using v3 offsets; there is no
migration parser.

## Journal and live reads

**Historical M1 journal contract.** The current shipping journal keeps the same
16-byte record layout but drops the publication checks, replay and validation
described here; see `docs/save-system.md`.

The M1 design kept the existing 16-byte journal record format and op numeric
values. `StoreAdd` also replaced the value of an occupied slot for
experience/move/HP updates. Its first eight payload bytes were the StoreRecord,
including byte-7 HP. On checkpoint publication, current party HP from the
existing 96-byte snapshot was mirrored into each matching party StoreRecord;
boxed records retained their own byte-7 value. During journal replay, nonzero
StoreRecord HP on a party slot superseded an older snapshot value, while legacy
zero left snapshot/PartyAssign HP authoritative. A later PartyAssign took
precedence over an earlier record update. `StoreRemove` addressed a slot.
`PartyAssign` used record.slot as the creature slot, payload[0] as party index,
and payload[1] as the new occupant's HP. 0xFFFF was the unassign sentinel and
required HP zero. The M1 runtime and boot replay required party index < 3, a
live slot < 128 (or the exact unassign sentinel), distinct references, and HP no
greater than that creature's derived maximum. The assignment API accepted
explicit HP; callers preserved that creature's current HP when moving it, or
supplied full HP for a fresh instance. The design never retained the previous
occupant's HP implicitly. Unused payload bytes were zero. In the M1 design the
former pad at byte 15 became commit marker 0xA5: write bytes 0 through 14, read
back their exact values, then write and verify marker 0xA5 last. Decode required
that marker in addition to the checksum. XOR checksum alone does not prove publication; its expected value can
equal erased 0xFF. The stride and existing op values did not move. Unknown
operations were skipped; malformed known operations never addressed memory.

Shipping keeps the 16-byte layout but not those checks: `journalAppend` writes
all 16 bytes in one operation with no read-back, `journalDecode` gates only on
the pad byte (`0xA5`), the pending-slot read path does not consult the pad, and
boot never replays. `storeAssign`/`storeRemove` do not enforce party/HP/record
rules; tests and authoring own them.

Use a 16-entry pending index of uint8 slot + uint8 journal index: 32 bytes, not
the former estimated 48-byte uint16-pair index (which would actually be 64 bytes).
Store slots are bounded at STORE_CAPACITY (128), journal indices at 256 records. Its tail uses
uint16 to represent full capacity 256. Repeated mutations of a slot replace its
index entry. Party assignments use the three RAM party IDs. Refuse a seventeenth
distinct pending slot before appending its mutation. Index/full-log refusal
prompts an explicit save; there is no autosave. In the M1 design a boot log that
would have overflowed the pending index failed closed; shipping never replays,
so that path is gone. The M1 design updated live state only after an append
validated; shipping appends and then applies the record without checking it, and
gates appends while a save is in progress.

A slot read uses the pending record or checkpoint record. Reads occur on menu and
other state transitions. The first slice needed single-slot access only; later
window caching must fit the measured budget. The M1 design scanned the journal
once at boot after cleanup, rebuilt the index, and replayed party assignments.
Shipping erases the journal at every boot and never replays it; a torn record is
erased with the rest of the sector.

## Commit and recovery (historical M1 sequence)

The shipping sequence is the six-step machine in `docs/save-system.md`: erase
spare, copy snapshot, copy store, write a 14-byte header, write commit bytes,
erase journal. It performs no read-back, verification, cleanup write or replay.

1. Freeze mutations and capture the 96-byte live snapshot. Use one 64-byte copy
   scratch; do not allocate a whole checkpoint or multiple snapshots in SRAM.
2. Erase the inactive checkpoint sector and verify it is blank before writing.
   The active checkpoint and journal remain intact.
3. Stream the snapshot and all 64 fixed slots, applying pending operations and
   counting live records. Bound work per advance; do not replay the entire journal
   once for every chunk. Accumulate the body checksum.
4. Write the header with generation + 1 and cleanup pending = 1. Write commit
   bytes last. Validate header, body, party references, and bounds on read-back.
5. A fully valid newer checkpoint is authoritative for both snapshot and creatures.
   Erase the journal, wait, and verify all 4096 bytes are blank.
6. Clear header byte 9 from 1 to 0 with a one-byte NOR write; read back before
   allowing gameplay or appends. The normalized header checksum remains valid.
7. Keep the previous checkpoint. Erase it only as the inactive destination of the
   next save, reducing cleanup phases and preserving a fallback.

The M1 design validated both checkpoints and selected the newer generation using
signed 16-bit subtraction. Committed generations were adjacent, including
0xFFFF to 0. If the pending bit was 1, the selected checkpoint already included
the journal: it ignored the journal, repeated erase/verification, and cleared
the bit before gameplay. If the pending bit was 0, it replayed the valid
post-checkpoint journal prefix.

Shipping now accepts a page on magic + commit bytes alone, picks the newer
generation with the same signed 16-bit comparison, then erases the journal
unconditionally and decodes the snapshot. There is no pending bit, journal
replay or verification step.

| Interrupted phase | Recovery |
| --- | --- |
| Inactive erase or body/header write before validation | Prior valid checkpoint plus intact journal |
| New checkpoint valid, journal intact or partially erased | New checkpoint; ignore log and retry cleanup |
| Journal blank, pending-bit clear interrupted | Either pending and retry, or clean and proceed; no appends occurred yet |
| Clean checkpoint, later append torn | Replay valid prefix; refuse overwrite of dirty tail |
| Next save erases previous checkpoint | Current checkpoint plus its journal remain intact |

In the M1 design, an entirely blank checkpoint area, or a recognized
incompatible pre-v3 save, started fresh. If the first-ever save was interrupted
and neither header had its complete commit marker, no snapshot committed: it
verified journal cleanup, then seeded a fresh game. A v3 header with complete
commit markers but invalid integrity, and no valid alternative, failed closed.
Missing/invalid headers never imported arbitrary bytes as creatures. Fresh-game
initialization seeded the three starting creatures into slots 0 through 2 before
the first checkpoint. Test cuts covered that first checkpoint and journal
body/read-back/marker publication.

Shipping has no fail-closed state. If neither page has magic + commit, it starts
fresh; otherwise it trusts the selected page and decodes the body without
inspection. The version byte is ignored, so there is no legacy reset or
migration branch. Body corruption that leaves magic + commit intact boots as v3
data. Power-cut recovery still assumes committed checkpoint bytes remain intact
while only the currently issued erase/program operation is torn.

## Measured first slice and wave order

First archive the abandoned storage diff and recover its committed baseline using
file/hunk-specific edits. Preserve the inventory changes, ArenaView edits, .codex,
and unrelated reports. Measure that combined baseline sequentially.

The first slice adds one duplicate instance through the store API, saves, simulates
power-cycle, reads it back, and reconstructs its level/party. Include ordinary,
the then-last slot (63), empty-slot, full-collection, and torn-checkpoint cases before expanding.
Run `make test`, `make testvm`, `make verify-generated`, the save/stack device spike,
and a fresh shipping build/RAM report. Compare whole-image deltas against the same
baseline. Hard limits: flash 29,696 B, static SRAM 2,160 B, painted stack at least
219 B. Planning target: flash at most 29,184 B to leave 512 B for later M1 layers.
Missing the planning target triggers a trim/scope review before expansion.

The committed v3 slice (jp8.2.11) already satisfies the first-slice proof. mgc.8 is the
current foundation batch gate: it runs now, after box.10–.14 + 2ua and the clean-generation
verification (every mgc.8 dependency is already closed), and it publishes the first-beta
budget — it is not gated by jp8.2.4–.7. The remaining M1 children complete feature and
endurance proofs on that foundation: finish checkpoint robustness (jp8.2.4), then
pending/window reads (jp8.2.5), then complete Player/SaveFile v3 integration (jp8.2.6), then
the exhaustive interruption/endurance suite (jp8.2.7). jp8.2.4 and jp8.2.7 then feed
jp8.11.16, the one-area beta release gate — that later feature/integration/release
checkpoint is where the post-integration endurance acceptance closes. These share save files
and run in later serial waves; independent inventory work (jp8.5.13) can remain separate. No
working-table prototype is adopted, and no resource figure from the retired draft is current.

## Acceptance audit (2026-10-14, jp8.11.1)

Read-only mapping of the current M1 criteria to committed source, permanent tests, and recorded runs.
`[R]` = recorded run in a report log; `[I]` = inspected source/test (not re-executed during the audit);
`[H]` = historical ledger entry in `output.md`. The audit ran no tests (shared AVR lane was active).

Committed revision at audit: `3ec1436`; root re-dispatched review at `9d2f6b7` (the 2ua ScriptVm
deletion commit). `git diff 3ec1436 9d2f6b7 -- src/save` is empty, so every save line/source ref below
is identical at both revisions; recorded report logs predate the current savings commits and are
dated evidence, not current re-runs. Source refs: `src/save/Compaction.cpp`,
`src/save/SaveFile.{hpp,cpp}`, `src/save/StoreRecord.hpp`, `src/save/Journal.{hpp,cpp}`,
`src/save/SaveController.cpp`. Host test refs use the post-box.13 line numbers.

| # | Criterion | Source | Test evidence | Status |
| --- | --- | --- | --- | --- |
| C1 | 128 stable slots, duplicate species, full refusal without overwrite | `storeAdd` Compaction.cpp:184, `storeRead`:168, StoreRecord.hpp | host `CheckpointCollectionTest`/`CollectionCapacityTest` save_test.hpp:26/55; device `test_saveCheckpointCollection`/`test_saveCollectionCapacity` save_test.hpp:183/228. `[R]` test_save 284/0 (reports/12/check.log:985) | COVERED |
| C2 | Party refs distinct+live; party-referenced removal refused; unassign sentinel HP0; HP ≤ derived max | `storeRemove`:194, `assignmentValid`:93, `replay`:100 | host :36-50 (refs/HP 36,38,43,45,46,49; `storeRemove` refusal :50); device :205-223 | COVERED |
| C3 | Exact instance XP persisted; no rounding to threshold when level unchanged | `SaveController::captureLiveSaveState` SaveController.cpp:44-47 | host save_test.hpp:39; device save_test.hpp:209 | PARTIAL — exp 125 is itself a threshold (`LEVEL_EXP[5]`); no non-threshold case |
| C4 | Party snapshot HP explicit per instance; previous occupant not implicitly retained; empty slot → 255/0. **Boxed-instance HP (`StoreRecord` byte7) is a separate, unimplemented feature** | party snapshot: Compaction.cpp:13-14,93-104, `SaveController::load`:138-149; boxed HP: StoreRecord.hpp:19-23 (`storeRecordEncode` currently writes byte7 = 0) | party snapshot: host save_test.hpp:38,43,46,49; device save_test.hpp:207,215-222 | PARTIAL — party snapshot HP covered; boxed HP is pending jp8.11.22 |
| C5 | Coherent commit-last checkpoint; newer-generation authority; no cross-generation mix | `saveStepAdvance`:214-266, `storeBoot`:137-167 | host `CheckpointCutTest`:69 — asserts only `loaded.playerLocation` (:77) and one `record.exp` (:78), **not** the full snapshot or all 128 records; device `test_saveCheckpointCuts`:252. `[R]` test_save 284/0 | PARTIAL — mechanism present; per-cut full-state comparison unproven (residual jp8.2.4) |
| C6 | 16 B journal record, marker 0xA5 written last after readback; decode needs marker+checksum; torn tail preserved | Journal.cpp:63-134; Compaction `append`:119 | host `JournalDecodeTest`/`JournalPublicationTest`:88/112; device `test_saveJournalLayout`/`test_saveJournalPublication`:153/292. `[R]` test_journal_boot 290/0 (reports/13/device-stack.log) | COVERED |
| C7 | Pending index 16 entries, replace-on-repeat, 17th distinct refused pre-append, boot overflow fails closed | Compaction.cpp:11,82,110,179,194 | host :112-128 (bounded write 119, 17th refusal 120-121, replace 122, overflow 123-128); device :305-325 | COVERED (behavior); bounded-read proof missing (jp8.2.5) |
| C8 | Power-cut recovery matrix across erase/body/header/commit/cleanup + torn tail | `saveStepAdvance`:214-266, `storeBoot`:143-166 | host prior-checkpoint matrix `{0,4096,4608,4718,4719,4720,4730,8816,8817}`:71; device prior-checkpoint matrix `{4718,4720,8816,8817}`:255 plus a **separate** first-save 4608 cut (:81 host / :276 device) | PARTIAL — see G1/G2/G7 |
| C9 | Blank / interrupted-first-save reset; recognized v1/v2 committed header resets fresh; invalid committed v3 fails closed; no arbitrary import | `storeBoot`:143-152, `storeFresh`:132 | first-save reset and invalid-committed-v3 fail-closed: host :81-85, device :276-289 | PARTIAL — the recognized v1/v2 reset branch (`storeBoot`:147-150) is **inspected only**; no test seeds a v1/v2 committed sector (G7) |
| C10 | Explicit save restores party/plants/flags; no autosave | `SaveController`:95-155 | host `ShippingSaveRestoreTest`:132 (`SaveController::begin/advance/load` round trip incl. plants) + `SaveFlagExtentTest`:152; device `test_saveCheckpointCollection`:183-226 round-trips via the Compaction API. (`test_saveStatusRender`:330 is status-render only, not persistence.) | PARTIAL — **no device `SaveController` shipping integration round trip**; inventory out of scope → jp8.5.13 |
| C11 | flash ≤29696, static ≤2160, painted ≥219, planning ≤29184 | — | `[R]` reports/12 final-gate: flash 24870 / static 1760 (2026-10-13); box.14 candidate 24844/1760; 2ua candidate 24844/1744; painted 484 (reports/13), 502 (2ua scripts) | COVERED (dated) |

Where "covered" means the committed mechanism is exercised by a permanent test that has a recorded
passing run on the current format; it does not mean every interruption state is re-run after every
later, non-save commit.

### Gaps (bounded, mapped to existing residual children — no duplicates)

- **G1 (jp8.2.4)** Generation adjacency is implemented (`static_cast<int16_t>(gb-ga)>0`,
  Compaction.cpp:142) but the `0xFFFF → 0` wrap is never forced by a test.
- **G2 (jp8.2.4)** Device prior-checkpoint cut coverage is narrower than host: host prior matrix
  `{0,4096,4608,4718,4719,4720,4730,8816,8817}` (host :71) vs device prior matrix
  `{4718,4720,8816,8817}` (device :255). The device 4608 (device :276) is a **first-save** cut and is
  **not** prior-checkpoint 4608 coverage. Missing device prior offsets: `0,4096,4608,4719,4730`.
  Prefer observable phase proofs (inactive erase, snapshot/body write, header, commit bytes, candidate
  read-back, journal erase, cleanup-bit) over mirrored raw byte offsets.
- **G3 (jp8.2.5)** No proof that one `storeRead` on a pending hit reads exactly one journal record and
  a checkpoint miss reads exactly one 8-byte record (backend read-count assertion), nor the
  transition-only read rule for that path.
- **G4 (jp8.2.6)** No non-threshold exact-XP round trip (e.g. exp 126 at level 5) and no explicit
  proof that a level change rewrites the record to the new threshold while an unchanged level leaves
  the stored bytes exact; also missing the duplicate-instance-with-fractional-XP and empty-party
  `255`/zero-HP mapping cases for `captureLiveSaveState`. Additionally, there is **no device
  `SaveController` shipping integration round trip**: device persistence is exercised only through the
  Compaction store API (`test_saveCheckpointCollection`:183-226), and `test_saveStatusRender`:330 is
  status-render only.
- **G5 (jp8.2.7, gated on jp8.11.22)** Full-journal (256-record) explicit save and "dirty tail then
  explicit save at capacity" are unproven; repeated save/rollover endurance is absent. The HP
  cut-matrix amendment (encoded nonzero boxed `recordHP` vs an older snapshot, legacy zero-byte
  partyHP, outgoing-HP mirror then PartyAssign, growth/evolution StoreRecord update, cuts during
  checkpoint HP publication) is **not implemented** — `storeRecordEncode` hardcodes byte7 = 0
  (StoreRecord.hpp:22). Boxed-instance HP is owned by the OPEN jp8.11.22; this leaf must not implement
  it, and its HP cases depend on that amendment landing. Party *snapshot* HP (`SaveFile.partyHP`) is
  implemented and tested (C4).
- **G6 (out of scope)** Inventory snapshot capture is not implemented
  (`SaveController::captureLiveSaveState` zeroes `lures`/`consumables`/`keyItems`); owned by jp8.5.13,
  not this epic.
- **G7 (jp8.2.4/.7)** No test seeds a recognized pre-v3 committed checkpoint (magic `0x43 0x47`,
  version 1/2, commit bytes) and asserts the fresh-reset path (`storeBoot`:147-150 → `storeFresh`).
  The only header-corruption test sets version = 4 on a valid v3 header and asserts fail-closed
  (host :84-85), which exercises a different branch.

### Prototype retirement

`docs/m1-storage-candidate.md` (working-sector explicit-save / disposable-overlay prototype) is
retained only as a **superseded, unadopted design direction**; current main has no working-table code
(the save path is the alternating coherent checkpoint in `Compaction.cpp`). This audit does **not**
claim every outcome the experiment targeted is proved: the durable-collection / party / HP / exact-XP
outcome comparison is jp8.2.14's own deliverable (see `proposed-bead-updates.json`). No resource
figure from the draft is current.

## Interruption and endurance acceptance (2026-11-16, pre-trim, jp8.2.7)

The post-integration matrix cuts the byte-write budget once per observable publication phase. Host
`CheckpointCutTest` and device `test_saveCheckpointCuts` cut on the same seams and reboot into a
complete comparison of the 96-byte snapshot and all 128 records through the wire encoder, not just
generation/count:

| Budget | Observable state at the cut |
| --- | --- |
| 0 | Nothing written; prior checkpoint plus its journal remain authoritative |
| 4096 | Inactive sector erased; no snapshot yet |
| 4144 | Snapshot half written (48 of the first 64-byte chunk) |
| 4192 | Snapshot complete; no record block yet |
| 4608 | Mid record streaming; no header |
| 4704 | All 64 records (then capacity) written; no header |
| 4710 | Header half written (6 of 14 bytes) |
| 4718 | Header complete; commit bytes absent |
| 4719 | First commit byte only |
| 4720 | Commit complete; new checkpoint authoritative |
| 4730 | Candidate read-back passed; partial journal erase blocks cleanup |
| 8816 | Journal blank; cleanup bit still pending |
| 8817 | Cleanup bit cleared and verified |

The device seam is the real FX write-limit wrapper; the host seam is the equivalent fake. Both
retain the pending barrier: a cut before the commit falls back to the previous checkpoint plus the
valid journal prefix.

Full journal: host `FullJournalSaveTest` and device `test_saveFullJournal` fill a real 256-record
journal with 16 distinct pending slots and one PartyAssign (the largest legal pending set; a 17th
distinct slot is refused before append), refuse the next append, and then complete an explicit save
with no capture append. Captured party HP is folded into the matching spare-sector record byte, and
every snapshot and record byte is compared after reboot. A refused dirty tail is cleared by the next
explicit save without publishing the torn record.

Endurance: host `GenerationWrapTest` and device `test_saveEndurance` publish a valid checkpoint at
generation 0xFFFF through a copy fixture, prove the 0xFFFF -> 0 save is selected by signed 16-bit
adjacency, continue alternating sectors, and clear a refused dirty tail with an explicit save.

HP authority (jp8.11.22): `BoxedInstanceHPTest`, `BoxedHPPublicationCutsTest`,
`SaveControllerCaptureHPCutsTest`, `EvolutionPublicationCutTest` (host) and
`test_saveBoxedInstanceHP`, `test_saveBoxedHPPublicationCuts`, `test_saveControllerCaptureHPCuts`,
`test_saveEvolutionPublicationCut` (device) prove encoded nonzero record HP over an older snapshot,
legacy zero-byte records leaving snapshot/PartyAssign HP authoritative, a later PartyAssign over
record HP, outgoing-HP mirror then reassignment, growth/evolution record updates, and cuts on both
sides of the commit. Growth/evolution never heals a KO instance.

Player integration: `PlayerBagPersistenceTest`, `PlayerStoreIntegrationTest` and
`InventoryPartyCheckpointTest` (host), plus `test_savePlayerStore` and `test_saveInventoryParty`
(device), reload the bag, key bits, party identity and party HP from the same snapshot. A cut before
the commit recovers the previous bag and party together; a committed cut recovers both new values
together.
