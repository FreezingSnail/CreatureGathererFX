# 10. Party, collection and save system

Version 9 (`SAVE_VERSION` 9 in `src/save/SaveFile.hpp`) requires a fresh game. Older saves are not migrated. Trainer defeat bits are dense rows 0–96 for the 97 initial battles plus rows 97–103 for the seven captain rematches (crystal 97, dewcap 98, grotto 99, huskfield 100, market 101, shellstone 102, trail 103); chest bits start at 128 (`CHEST_BIT_BASE`), and row 255 is the absent-trainer sentinel. The reserved bytes have no gameplay effect yet.

## Player and party

- Active party: 3 creature slots (`Player.party[3]`) plus live HP per slot (`creatureHPs[3]`); the same HP array is the battle contract.
- Heal party restores occupied slots to derived max and clears transient status; empty slots are skipped.
- An ordinary new game starts with an empty party and collection. The guide gives the player a lure to exchange for a starter at the box. Loading a checkpoint skips this setup.

## Collection and instance records

The collection is **128 eight-byte stable records** (`StoreRecord`): species id, cumulative exp (u16), folded attack mask, 3 reserved bytes (zero), and an HP byte. Zero means full HP. A nonzero byte stores current HP plus one, so 1 represents a knocked-out instance. Instances are the growth authority: level, max HP, evolution and the folded attack kit all derive from the record.

## Compendium

A species first receives S when it appears as an active opponent or a gathering
box choice. Recruiting it or evolving into it replaces S with O permanently
for that save. The target is 128 species owned. A separate C appears while at
least one matching record exists, including party members. Releasing or evolving the last
copy clears C for the earlier form. Keeping every C is an optional goal.

## Persistence architecture

| Layer | Design |
|---|---|
| Snapshot | The 152-byte v9 `SaveFile` (`SAVE_VERSION` 9) holds location, 6 flag bytes, 2 lure station bytes, party slots and HP, 11 lure book bytes (14 discoveries and 38 route marks), 24 lure counts, 8 consumable counts, 4 key-item bytes and 1 coin balance byte, followed by 24 bytes for trainer and chest flags (trainer rows 0–96 initial, 97–103 rematches, chest bits from 128, row 255 absent) and 64 bytes of species history. Collection records begin at offset 192. |
| Journal | 16-byte append records (StoreAdd / StoreRemove); 256 records per 4 KB sector; 16-entry RAM pending index (16 distinct slots maximum). Appends are write-through with no read-back. The final pad byte (`0xA5`) is the only gate in the full-record decoder; the pending-slot read path reads the record directly and decodes its payload. |
| Compaction | Alternating A/B checkpoint sectors. Boot checks the header magic (`0x43 0x47`), version, snapshot size and commit bytes (`0xA5 0x5A`). Boot chooses the newer generation with a signed 16-bit wrap-safe comparison. No checksums, blank verification, record scan or body validation. |
| Sectors | 8 sectors × 4,096 B: `save_main` 0 (reserved layout name; no firmware reader/writer), journal 4096, store A 8192, store B 12288, four reserved sectors |
| Cadence | Explicit saves come from the SAVE action in the collection root menu. Collection record changes append to the journal immediately. Party slots, party HP, and other snapshot state stay live in RAM until the save. |
| Failure handling | The save sequence has no status screen and no failure/retry/cancel path. Power loss before the commit marker leaves the previous checkpoint active (or starts fresh on a first save); boot then erases the journal. The firmware trusts the body of a checkpoint with a valid header. |

> **Loss window policy.** The manual save is the only durability boundary. Power-off before a save discards pending collection records and RAM-only snapshot changes (location, flags, party slots and HP, bag, compendium). Boot erases the journal and restores the last committed checkpoint.
