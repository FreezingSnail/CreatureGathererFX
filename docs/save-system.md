# Saving 128 creatures on a 32 KB microcontroller

*For the design story, read the [save system devlog](save-devlog.md).*

*Living spec: [`docs/game-design-spec/10-save.md`](game-design-spec/10-save.md).*

CreatureGatherer is a creature-collecting demake for the Arduboy FX. The game
runs on an ATmega32u4 with **32 KB of program flash** and **2.5 KB of SRAM**.
It also has a 128-slot creature collection, a three-member party, world flags and a bag.

The collection fills 128 records. The party, flags, bag and compendium
share a 168-byte snapshot. Together they exceed the SRAM available alongside the game. The save
system is really a small external-memory database: the collection lives in the
FX cart's save flash, and a journal stages changes until the player explicitly
saves.

This is how it works and what it guarantees.

## Memory budgets

The game has two completely separate flash spaces, and mixing them up is the
first way to misunderstand the design.

| Memory | Size | What lives there |
|---|---:|---|
| Internal program flash | 29,696 B usable | code, lookup tables, glyphs |
| External FX save flash | 32 KB (8 × 4 KB sectors) | snapshots, collection records, journal |
| Static SRAM | 2,160 B project budget | live game state, 168-byte snapshot buffer, journal directory |

The save system costs **program flash** for its code and a small amount of
SRAM for its buffers. The actual saves are written to the external FX save
flash, not to the ATmega's program flash.

The November 17, 2026 build that first supported 128 slots measured the
following totals, before the snapshot shrank to 64 bytes.

| Metric | Value |
|---|---:|
| Program flash | **25,940 / 29,696 B** |
| Static SRAM | **1,863 / 2,160 B** |
| `test_stack` headroom | **374 B** |

## The save region

The external save flash is divided into eight 4 KB sectors:

```text
0x0000  save_main        reserved / layout name, no code references
0x1000  save_log         journal, 256 × 16-byte records
0x2000  save_store_a     128 records + 168-byte snapshot
0x3000  save_store_b     the other page
0x4000  save_reserved_0
0x5000  save_reserved_1
0x6000  save_reserved_2
0x7000  save_reserved_3
```

`save_main` is declared as a named 4 KB reservation in `fxlayout.toml` and
is emitted as a constant in the generated `src/fxdata.h`. No firmware code
reads or writes it: the save system is journal + two store pages. The sector is
reserved space and costs zero program flash.

The two pages are the heart of the crash story. A save never overwrites the
page it is currently reading. It erases the *other* page, writes a complete new
checkpoint there, and only then flips the active page. If power dies at any
point before the commit marker is written, the old page is still intact (or, on
a first save, no page is valid yet).

## Three data structures

### The 168-byte snapshot

AVR checkpoints use the little-endian layout below. Compile-time checks pin the field offsets.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 2 | player location, little-endian |
| 2 | 24 | story flag storage (unused bytes are zero) |
| 26 | 3 | party slots |
| 29 | 3 | party HP |
| 32 | 11 | lure book bits 0–13 for discoveries, 14–51 for completed routes, 52–87 unused (low bit first) |
| 43 | 24 | lure inventory |
| 67 | 8 | consumables |
| 75 | 4 | key items |
| 79 | 1 | coins |
| 80 | 16 | defeated trainer bits, indexed by opponent row |
| 96 | 8 | opened chest bits, indexed by TreasureData row |
| 104 | 64 | compendium history, two species per byte |

IDs 0–63 use the low status bits in each byte. IDs 64–127 use bits 5 and 7 for seen and owned. An empty entry is zero. Wild opponents, active trainer opponents and visible
box offers change empty entries to S. A successful store write sets O, which
survives evolution, release and later encounters. The menu derives C from occupied
slots. History and the store publish together at the same checkpoint.

The inventory block is deliberately contiguous: `lures[24] + consumables[8]`
matches `item::Inventory` exactly, so one 32-byte copy moves the whole bag.

### The store record: 8 bytes × 128 slots

Every creature instance in the collection is one 8-byte record:

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 1 | species id (`0xFF` = empty tombstone) |
| 1 | 2 | experience |
| 3 | 1 | folded 5-bit attack mask |
| 4 | 3 | reserved (zero) |
| 7 | 1 | encoded HP: 0 = default/full, otherwise HP + 1 |

The 128 records take 1,024 bytes. Version 14 reserves 88 bytes for world progress. Trainer rows 0–96 keep their original IDs. Club members occupy 97–107 and captain rematches occupy 108–114 in alphabetical club key order. Chest bits start at 128. Row 255 is the absent-trainer sentinel. Start fresh after a version change.

```text
+0    16-byte header
+16   168-byte snapshot
+184  8-byte gap
+192  128 × 8-byte store records   (ends at +1216)
```

The checkpoint spans 1,216 bytes of the 4 KB sector. The writer programs
1,208 bytes and leaves the gap and the rest of the sector erased.

### The journal record: 16 bytes × 256

The journal is the staging area for collection record changes. The active party
slots and their current HP live in RAM until the next checkpoint.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 1 | sequence |
| 1 | 1 | op: `StoreAdd`=2, `StoreRemove`=3 |
| 2 | 2 | slot |
| 4 | 10 | payload |
| 14 | 1 | check byte (written as 0; ignored by the shipping decoder) |
| 15 | 1 | pad/commit marker `0xA5` |

256 records fill one 4 KB sector. `journalDecode` gates only on the pad byte: a
torn record is one whose last byte is not `0xA5`. The hot pending-slot read does
not call `journalDecode`; it reads the 16 bytes directly and uses op byte 1 to
choose tombstone versus payload.

## Why a journal at all?

The collection cannot live in RAM. It is 1024 bytes of records, plus party and
world state, on a machine with about 1.8 KB of static SRAM already spoken for
by the framebuffer and game state. So the authoritative collection lives in the
external store page.

During play, captures add creatures, evolution rewrites a species and its attack
mask, and party swaps copy the outgoing member's HP into its collection record. Writing
those changes straight back to the active page is not possible in general,
because NOR flash can only clear bits (1 → 0); changing an experience value or
HP byte often needs a 0 → 1 write. The page is only rewritten at a checkpoint.

The journal bridges the gap:

1. A mutation is appended to the journal as a 16-byte record.
2. A 16-entry RAM directory — `pending[16]` — remembers *which slots* have
   staged changes and *which journal record* holds each one.
3. Reads consult the directory first. If a slot is pending, `storeRead` reads
   the 16-byte journal record and decodes its payload; otherwise it reads the
   8-byte record from the active page.
4. At the next explicit save, the pending changes are folded into the new page,
   the page is committed, and the journal is erased.

The journal is **collection storage**, not a durability guarantee. If the
player captures a creature and turns the console off before saving, the journal
is erased at the next boot and the capture is gone. That is intentional: the
manual save is the durability boundary.

## Reading a creature

The read path is tiny. In pseudo-code:

```cpp
bool storeRead(uint8_t slot, StoreRecord &out) {
    if (slot >= STORE_CAPACITY) return false;
    if (pendingEntry(slot, entry)) {
        readJournalRecord(entry, bytes);        // 16 bytes
        if (bytes[1] == StoreRemove) empty(out);
        else decodePayload(bytes + 4, out);
    } else if (activePage) {
        readActiveRecord(activePage, slot, bytes); // 8 bytes
        decodeRecord(bytes, out);
    } else {
        empty(out);                              // id = 255
    }
    return true;
}
```

A checkpoint miss is one 8-byte read. A pending hit is one 16-byte read. There
is no journal rescan on the hot path; the RAM directory is the index.

Adding a creature is a linear scan for the first tombstone:

```cpp
bool storeAdd(const StoreRecord &in, uint8_t &slot) {
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        StoreRecord current;
        storeRead(i, current);
        if (current.id == 255 && storeWrite(i, in)) {
            slot = i;
            return true;
        }
        if (current.id == 255) return false; // write refused (journal full/busy)
    }
    return false;
}
```

The directory tracks up to 16 distinct slots. The store refuses a write
to a 17th distinct slot until the player saves. Rewriting an indexed slot
still consumes one of the journal's 256 entries.

## Booting

`SaveController::load()` runs once at startup:

1. Read the 16-byte header of both store pages.
2. Check the magic bytes at 0–1 (`0x43 0x47`), save version at 2
   (`14`), snapshot length at 7 (`168`) and commit marker at 14–15
   (`0xA5 0x5A`). Skip any page that fails a check.
3. Read the generation word at offset 4 from each valid page and pick the newer
   one using a signed 16-bit comparison, which is wrap-safe at `0xFFFF → 0`.
4. If neither page is valid, initialize a fresh store: reset the RAM directory
   and party arrays, erase the journal, and return `false`.
5. If a page is valid, **erase the journal unconditionally**, then read the
   168-byte snapshot. Its party slots and HP arrays serve as the live store
   mapping. Player loads each occupied record and caps its HP at the current
   maximum.

That step 5 is the important policy: the checkpoint is the sole authority.
Nothing that was journaled in a previous session can mix into the booted state.
No replay, no reconciliation, no stale pending entries.

If boot returns `false`, the ordinary new-game path calls `seedEmptyParty()`.
The player starts alone and chooses a starter later at the box.

## The save sequence

The player triggers a save from the collection root menu. `SaveController::begin()`
pauses audio, captures live RAM into the 168-byte snapshot buffer, sets the game
state to `SAVING`, and starts the save sequence. Battles have already copied
HP back into Player before the menu can open.

The store owns each creature’s species, exact XP and learned moves. Growth
writes the record before updating the party. If the journal refuses a write,
both keep their previous values. Saving only updates the mapped HP and clears
vacant slots in the party arrays. It never reconstructs XP from a displayed
level or needs a free journal entry to capture the party.

One step runs per frame, and each step first checks `flash.busy()`:

| Step | Work |
|---|---|
| `PrepareSpare` | erase the spare 4 KB sector with the party already in the snapshot |
| `CopySnapshot` | write the 168-byte snapshot in one transfer |
| `CopyStore` | write 8 records per frame; 16 frames for 128 records |
| `StoreHeader` | write the first 14 header bytes with magic, version 14, header size 16, generation + 1, capacity 128, snapshot size 168 and six zero bytes |
| `Commit` | write `0xA5 0x5A`; flip the active page; clear the pending count |
| `EraseJournal` | start erasing the 4 KB journal and reset the tail |
| `EraseJournalWait` | wait for the flash chip to become idle before resuming world reads and audio |

At 52 fps the minimum is 22 frame ticks (about 0.42 s), plus the actual flash
erase/write waits. There is no status screen — the framebuffer stays blank
during the save. The flash operations are spread across frames so no single
frame carries the entire 4 KB erase or record copy; input remains ignored in the
`SAVING` state until the sequence completes.

A full save performs roughly:

- **8 KB of erase** (4 KB spare + 4 KB journal),
- **1,208 bytes of writes** (168 snapshot + 1,024 records + 14 header + 2 commit),
- no read-back verification.

The `CopyStore` step is where the snapshot and the collection meet. For every
record, if its slot is one of the three party slots, the record's HP byte is
rewritten from `partyHP[party] + 1`. That means party HP changes between saves
do not need a journal record of their own; the checkpoint folds the live HP
into the stored instance when it is written.

## Torn writes and power loss

The two-page design gives a simple, deterministic recovery table:

| Power loss during | Result at next boot |
|---|---|
| spare erase | the previous checkpoint remains active |
| snapshot or record copy | old page is still active; no commit marker |
| header write | old page is still active; commit marker absent or incomplete |
| commit write | the new page wins only when both marker bytes are complete |
| journal erase | new page is committed; boot erases the journal again |
| after save | new page is committed; journal is empty |

Because the commit marker is written last, the generation/validity check needs
only the header. There is no partial-body detection: if the commit marker made
it to flash, the body is trusted. On a first save there is no previous page; a
cut before the commit leaves both pages invalid, so boot starts fresh.

A torn journal write during play is a different story. The write-through
journal appends 16 bytes and advances its tail without reading anything back.
If power dies mid-append, the tail record lacks its `0xA5` pad. The next boot
erases the whole journal anyway, so the torn record can never strand later
records or leak into a future session. Within the same session, a torn write is
treated like any other pending record; its payload can be folded into the next
checkpoint. That is the price of having no write verification.

## The trust model

Shipping firmware trusts committed data. Tests do not.

- **Host tests own the data checks.** The snapshot validators exist in
  `src/save/SaveFile.cpp` under `#ifdef TEST`, so the host suite can assert
  inventory counts, reserved bytes and party-slot rules without linking that
  code into the device image.
- **The authoring/generation pipeline owns the content.** The collection and
  save records are produced by the game's own code and the generated FX data;
  malformed data is a build/test problem, not a runtime defense problem.
- **The store API does not enforce party/HP/record rules.**
  `storeAssign`/`storeRemove` accept their arguments; tests and authoring own
  those rules.
- **Only current checkpoints load.** An incompatible page cannot displace a
  valid current page. If neither page qualifies, the game starts fresh.
  Boot checks the header only. Corruption inside a committed body can go undetected.
- **Manual save is the durability boundary.** Unsaved captures, evolutions and
  party changes are lost on power-off, by design.

## Walkthroughs

**New game.** The collection starts empty. Choosing a starter spends the
guide's lure, appends the creature to the journal and fills the first party
slot in RAM. Saving records the bag, party and creature together.

**Capture.** `storeAdd()` finds the first tombstone slot and appends a
`StoreAdd` record with the encoded 8-byte record. The collection immediately
sees the pending overlay. Power-off before saving loses the capture.

**Evolution.** `storeEvolve()` reads the instance (pending or active), asks the
authored evolution table for a target at the record's exp-derived level,
rewrites species/mask/HP, and appends a `StoreAdd` update for that slot. The
`pending` directory points at the new journal record; reads see the evolved
form. Saving folds it into the checkpoint.

**Party swap.** The collection menu mirrors the outgoing member's live HP into
its record with a `StoreAdd` update, then sets the new slot and HP in RAM. A
swap into an empty party slot changes only RAM. The next save writes the
pending collection records and the snapshot's party fields.

**Explicit save.** The collection menu closes, `SaveController::begin()`
captures live RAM, and the state machine writes the spare page. When the commit
marker lands, the new page becomes active, the pending count is cleared, and
the journal is erased. The game returns to the world.

**Power loss during a save.** Before the commit marker, boot picks the old
page. After the commit marker, boot picks the new page. In both cases boot also
erases the journal, so there is no half-applied state.

**Power loss after play, before saving.** Boot picks the last committed page,
erases the session journal, and the collection reflects the last save. Any
captures/evolutions/party changes from the unsaved session are gone.

## Costs at a glance

| Item | Cost |
|---|---:|
| Main save buffers in SRAM | 264 B (168 snapshot, 64 scratch, 32 pending), plus party and control state |
| Save flash per checkpoint | 8 KB erase + 1,208 B writes |
| Boot journal clear | one 4 KB sector erase |
| Save latency | ≥22 frames (~0.42 s at 52 fps) plus flash waits |
| Journal capacity | 256 records between saves |
| Pending directory | 16 distinct slots |
| Store capacity | 128 creatures |

## Where the code lives

| File | Role |
|---|---|
| `src/save/SaveFile.hpp/.cpp` | 168-byte snapshot, wire encode/decode, test-only validators |
| `src/save/StoreRecord.hpp` | 8-byte record encode/decode/address |
| `src/save/Journal.hpp/.cpp` | 16-byte journal records, append/decode/erase |
| `src/save/Compaction.hpp/.cpp` | page selection, boot, reads/writes, save state machine |
| `src/save/SaveController.hpp/.cpp` | game-facing begin/advance/load, live snapshot, seed |
| `src/save/FlashBackend.hpp` | FX erase/read/write/busy wrappers |
| `CreatureGathererFX.ino` | boot load, SAVING state routing |
| `src/engine/menu/CollectionMenu.cpp` | explicit save trigger |

The living design spec is `docs/game-design-spec/10-save.md`. This article is
the narrative companion.

The design is covered by the host `SaveSuite`, the device `test_save`,
`test_save_cuts`, `test_save_flags` and `test_journal_boot` suites, and the
`test_stack` painted-stack proof. The cut matrices are the important ones:
they interrupt publication at representative write boundaries and assert that
the commit marker — not timing — decides which checkpoint survives.

