# 10. Party, collection and save system

## Player and party

- Active party: 3 creature slots (`Player.party[3]`) plus live HP per slot (`creatureHPs[3]`); the same HP array is the battle contract.
- Heal party restores occupied slots to derived max and clears transient status; empty slots are skipped.
- An ordinary new game starts with an empty party and collection. The guide gives the player a lure to exchange for a starter at the box. Loading a checkpoint skips this setup.

## Collection and instance records

The collection is **128 eight-byte stable records** (`StoreRecord`): species id, cumulative exp (u16), folded attack mask, 3 reserved bytes (zero), and an HP byte. Zero means full HP. A nonzero byte stores current HP plus one, so 1 represents a knocked-out instance. Instances are the growth authority: level, max HP, evolution and the folded attack kit all derive from the record.

## Persistence architecture

| Layer | Design |
|---|---|
| Snapshot | The 64-byte v3 `SaveFile` holds location, 6 flag bytes, 2 lure station bytes, party slots and HP, plant stages/pairs/ticker, 24 lure counts, 8 consumable counts, 4 key-item bytes and 1 coin balance byte. Collection records still begin at offset 112. |
| Journal | 16-byte append records (StoreAdd / StoreRemove); 256 records per 4 KB sector; 16-entry RAM pending index (16 distinct slots maximum). Appends are write-through with no read-back. The final pad byte (`0xA5`) is the only gate in the full-record decoder; the pending-slot read path reads the record directly and decodes its payload. |
| Compaction | Alternating A/B checkpoint sectors. A page is accepted on header magic (`0x43 0x47`) and commit bytes (`0xA5 0x5A`) alone; the version byte and body are ignored. Boot chooses the newer generation with a signed 16-bit wrap-safe comparison. No checksums, blank verification, record scan or body validation. |
| Sectors | 8 sectors × 4,096 B: `save_main` 0 (reserved layout name; no firmware reader/writer), journal 4096, store A 8192, store B 12288, four reserved sectors |
| Cadence | Explicit saves come from the SAVE action in the collection root menu. Collection record changes append to the journal immediately. Party slots, party HP, and other snapshot state stay live in RAM until the save. |
| Failure handling | The save sequence has no status screen and no failure/retry/cancel path. Power loss before the commit marker leaves the previous checkpoint active (or starts fresh on a first save); boot then erases the journal. A page with valid magic and commit bytes is trusted without verification. |

> **Loss window policy.** The manual save is the only durability boundary. Power-off before a save discards pending collection records and RAM-only snapshot changes (location, flags, party slots and HP, plants, bag). Boot erases the journal and restores the last committed checkpoint.
