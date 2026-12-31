# Questbook firmware and save design

[Orchard plan](README.md) · [Quest register](quests.md) · [Flag review](quest-flags.html)

## Design direction

**Allow the save snapshot to grow.** Move the following store as needed. The existing boundary is a layout detail, not a design budget. Favor straightforward flags and small firmware over squeezing the snapshot. The 256-bit proposal remains a candidate pending compiler and firmware measurements. Old-save compatibility is a separate decision.

## Player interface

Add Quests alongside Creatures and Lures in the Compendium. Show total completed, three visible rows, a highlighted cursor and unknown, available and complete states. Up and down move one row, left and right jump ten. A opens a known entry and cycles objective, contextual hint and reward. Left and right also page within details. B returns to the list and then the section selector. Completed entries retain the title and reward.

Show the step number, filled segments for completed steps and an underline for the current step. Include the next action, location or contact, especially after long breaks. The two long companion entries have four steps apiece and the other two have two each. The remaining 34 entries each have one displayed objective. The 46 steps are presentation units. Several need multiple underlying events. The preview controls advance independent simulated states. They do not evaluate the proposed flag graph. No acceptance menu, manual pinning, sorting, notification system or live numerical counters are required for the first version.

## Isolated shipping trial

[Build results and reproduction](sizing.md) cover the trainer teams, encounter and price tables, XP-only wins and all seven captain checks. This trial leaves 312 program bytes. The Questbook, save and new interaction costs remain estimates.

## Measured baseline

The local FX ELF reviewed on 24 December has 29,338 bytes of text, 48 initialized data bytes and 1,863 BSS bytes. These are existing build measurements, not a Questbook build.

| Resource | Used | Project budget | Headroom |
|---|---:|---:|---:|
| Program flash | 29,386 B | 29,696 B | 310 B |
| Static SRAM | 1,911 B | 2,160 B | 249 B |
| FX image including save | 2,136,320 B | Depends on packaging | Verify after repacking |

The static budget excludes stack headroom. Measure stack separately. The earlier FX optimization pass used `-fno-shrink-wrap` and `-fno-tree-loop-ivcanon`. Compare against the same build profile. Recovering another 500–800 program bytes would give room for gameplay, but is not a prerequisite for a sizing experiment.

[CollectionMenu.cpp](../../../src/engine/menu/CollectionMenu.cpp) reads 1,024-byte FX pages straight into the display buffer. The current 851 KiB layout has 128 creatures and 14 lure designs. [ListView](../../../src/lib/ListView.hpp) costs four bytes. Reuse navigation, row highlighting and the framebuffer. The selector currently assumes two categories. Section index two is used for party status. Preserve party swaps, storage, save confirmation, discovery totals and the existing page offsets or regenerate them together with the packer.

Pre-render text and progress into FX pages. A compact table can map flags to the active step and its pages. For 46 objective pages, 46 hints, 38 rewards, three 256-byte row states per quest and roughly 4 KiB of metadata, the estimate is 162.5 KiB. Separate completion screens would add 38 KiB. These estimates exclude alignment and packing changes. The rough 200–460 B firmware estimate for navigation and page selection straddles the available 310 B. Additional gameplay, save changes and challenge detection are outside that estimate.

**FX data reduction remains worth investigating.** Measure repeated frames, common borders, duplicate portraits, and unused or duplicate dialogue before adding a decoder. The dialogue review counted 256 authored pages against a 1,024-page limit, with 384 bytes per portrait dialogue page. Those are separate from full-screen Compendium frames.

## World review allocation

The [five-part review](world-review.html#budget) uses a concrete trial allocation in [world-plan.json](world-plan.json). It supersedes the original group ranges below. Preserve all 48 existing bits. IDs 48–115 cover the ledger, 116–148 cover eleven challenges, seven regional stamps, eight master payouts and seven rematch payouts. Use 149–154 for hidden finds, then 155–161 for the rod, hook, two starter identity bits and three route-specific KEEP records. This leaves 94 bits before allocating other world changes. The brush can read the Seed Bank chest bit. Reuse the salvage chest for the Hook if no separate state is needed. Assignments are proposals, not compiler symbols.

The local ELF still reports 29,338 text, 48 data and 1,863 BSS. The FX header reports 2,103,419 data and 32,768 save bytes. The packaged fixture occupies 2,136,320 bytes with padding. Scanning the 851 compendium pages yields 846 distinct 1,024-byte blocks. Factoring out five duplicates saves at most 5,120 FX bytes before lookup costs and no proven program bytes. The 256 authored dialogue pages use a separate offset table and 38-byte records. Prefer replacing existing text for the first pass.

## Earlier illustrative flag ranges

Keep the VM convention of byte index and bit mask. A logical ID n uses byte floor(n / 8) and mask 1 shifted by n modulo 8. Check the editor, compiler, generated metadata, VM and save accessors at IDs 47, 48 and 255, including any sentinel use. Reject out-of-range IDs. Preserve all assigned IDs, including arena flags and lighthouse puzzle state.

| Proposed IDs | Purpose |
|---|---|
| 0–31 | Existing world progression and reserved gaps |
| 32–63 | Story quests |
| 64–95 | Favors and errands |
| 96–127 | Challenges |
| 128–159 | Companion quests |
| 160–191 | Puzzles and dungeons |
| 192–223 | World changes and shortcuts |
| 224–255 | Expansion |

These ranges are planning groups. Assign shared events once, even when several groups read them. Define availability from prerequisites where possible. Use a discovery flag for conversations that must be remembered. Set progress on the actual event, then set completion after any required reward succeeds. Never infer payout from current inventory. GiveLure can fail when a bag is full. Preserve the chance to retry. A consumed lure must not reopen an already paid favor.

The [ledger](quest-flags.json) models 68 proposed bits, five existing flags and six proposed chest records. Four dedicated companion claims replace species history. Club award flags and any extra discovery flags still need allocation.

| Existing flag | ID | Meaning |
|---|---:|---|
| flag_gift | 1 | Guide successfully gives the first lure |
| flag_started | 3 | Starter chosen |
| flag_reliquary_complete | 10 | Orrery aligned |
| flag_signal_bell | 20 | Bell rung, also gates Bram’s reward |
| flag_heartseed | 21 | Heartseed recovered, also gates Lin’s reward |

The [generated flags](../../../fxdata/generated/flags.hpp) list 19 names. Unnamed gaps are not confirmed free. The [map scripts](../../../maps/world_map.json) write the five milestones above. The ledger uses r0–r5 for proposed roadside chests, b0–b4 for bonus rooms and p numbers for residents. These are study keys, not cartridge addresses. The [chest table](../../../src/engine/world/TreasureData.hpp) has 28 existing rows. Append new rows without changing historical order if reusing chest bits.

## Save layout and compatibility

[SaveFile.hpp](../../../src/save/SaveFile.hpp) defines version 9 with a 152-byte snapshot starting at byte 16. The store begins at 192. Expanding six flag bytes to 32 adds 26 bytes, giving a 178-byte snapshot ending at offset 194 exclusive if all other fields remain. Move the store to a suitable aligned location and update offsets, size assertions, validation, encoders, loaders, journal and test fixtures together. The 11 reserved lure-book bytes need not be reclaimed. A single resident expanded array would use about 26 additional static bytes, subject to build verification.

A bigger save is acceptable. Do not silently reinterpret old saves. Choose versioned migration or an explicitly approved fresh-save policy before shipping. A migration should preserve flags, station state, inventory, coins, party, collection and world progress, initialize new bits deterministically and define how prior clears receive credit. Verify interrupted writes and round trips across power cycles.

## Script and gameplay limits

The VM lacks a direct creature grant. Propose one interaction that checks the matching site, issued flag and clear claim bit. Recruit the fixed species through the collection store and update ownership. Publish the claim with the successful addition so retries and reloads cannot lose or duplicate the reward. Available means issued and unclaimed. Retain the issued bit for Compendium history. Verify full storage, failed writes, repeat interactions, release after claim and old saves.

Club examiners evaluate local requirements only on interaction. For Medicine Run, if the clinic, mill and herbalist chests are appended at rows 28–30, test (opened[3] & 0x70) == 0x70 at the club. The existing chest code records successful pickups. Verify final row assignments and expose a grouped bit check or equivalent to the examiner. Show missing rooms and award Field Medic once. Keep payment retryable on bag-full. No global script, frame loop or chunk-entry scan should evaluate awards.

The six measured challenges test clinic moves, mill pushes, sprout mistakes, gate swaps, salvage pushes and ring crossings. Count during an attempt and persist only success. Test reset, retry and boundary values. If the tracking code is too expensive, propose simpler clear conditions separately. The field report also needs a reliable original-partner check. A starter-chosen flag alone cannot prove who is in the party.

The prior script review found 242 of 2,048 local slots used. Each 8×4 chunk has 128 bytes with 127 usable before the terminator. Check the busiest chunks individually. A conditional guards one instruction. See [script patterns](../../world-script-patterns.md) for guarded stops, reactions, rewards and shortcuts.

## Evaluation sequence

Measure the third menu category first, then static pages, flag lookup, changing objectives and hints. Measure save growth separately. Try one puzzle family at a time, starting with plates and ordered switches. Compare program flash, static SRAM, stack and FX image after each build. Exercise both early and late clears, out-of-order side quests, full bags, repeat visits, exclusive captures and save reloads. The HTML checks cover text bounds and navigation only. Hardware usability and compiled size remain unverified.
