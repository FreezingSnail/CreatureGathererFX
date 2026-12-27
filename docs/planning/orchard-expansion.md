# Orchard expansion implementation plan

Proposed follow-up to the [Orchard study](2026-12-24-orchard-route/README.md) and its [collectible catalog](2026-12-24-orchard-route/collectibles.csv). Baseline FX b01d587 and Tools 294bbca. This is a plan, with no changes to play or saves.

## Player experience

A club notice points to an old mast near Tide Fossil. Face the brass fitting and press A. The player finds the Tarnished Compass and can see its portrait and field note in the Questbook. Back at the club, a curator recognizes the find and hints at another missing object. Players can find objects before hearing a clue. No turn-in consumes a find, no order is required and nothing here blocks campaign progress.

Build the first version as a **museum annex at Huskfield Badge Hall** plus a portable exhibit catalog. Use an existing building entrance, a recognizable display prop, and a curator distinct from the existing collector Lux. Avoid a second menu and a separate inventory. The proposed completion reward is a permanent curator inscription and a final line of recognition. No new currency, creature or mandatory quest chain.

## Limits to measure again at each merge

| Resource | Current | Plan |
|---|---|---|
| Story bits | Highest ID 126, 65 appendable through 191 | Eight finds, up to four Guild bits. Leave at least 53 appendable before optional work. |
| Save | v13, 168-byte snapshot, 24 story bytes | No new fields. Preserve lure discoveries. Use generated names, never pin new numeric IDs by hand. |
| Program space | 29,474 of 29,696 bytes | Favor scripts and packed pages. Measure any firmware change in the shipping build. |
| Static RAM | 1,927 of 2,160 project budget | Generated live flags grow from 16 to 17 bytes for eight more IDs, 18 for twelve. Check every fixture separately. |
| Journal | 40 entries, 162 frames, 166,208 bytes | 56 entries, 194 frames, 199,104 bytes for the catalog. Increase of 32,896 FX bytes before packing. |
| Local scripts | 8×4 tiles share 128 bytes, including terminator | Count both face and stand records. Check text and reachable dialogue paths as well as byte length. |

The compiler assigns some IDs by name and reserves holes. Compare the generated flag map before and after each addition. Prefer appending after existing names. Regenerate all playtest saves if IDs change. Do not carry a save across incompatible builds. Existing trainer, chest, species and route bits have separate meanings.

## A. Prove one exhibit end to end

1. In the existing cgfx-project.json workflow inspect maps/world_map.json, maps/tiles.tsx and the editor tileset. Find a reachable fitting near Tide Fossil and a clear approach at Badge Hall. Record exact coordinates, facing, chunk occupancy and return paths before editing. Do not replace a gathering trigger. Badge Hall sign (91,145) has 106 spare script bytes in the baseline chunk. This is a capacity reference, not a free tile.
2. Add an on-face record with the existing VM. If already found, describe the fitting and stop. Otherwise set the discovery flag and show the find. No item grant, bag check, tick handler or global script. Have a local NPC hint at the mast until found, then give an observation.
3. Prototype one new one-step entry after the 40 quests in data/questbook.json. Its incomplete frame gives an area and landmark, its completed frame uses the existing 48×48 portrait and short provenance. Use a numbered exhibit title that fits the renderer. Inspect actual pages at 128×64. Keep the original quest order, page jumps and exit behavior.
4. The firmware currently computes the frame base from a hardcoded 40 in src/engine/menu/CollectionMenu.cpp. Generate a count with the journal data or enforce equality in a build test. Update tst/chunk_test.hpp and tst/collection_menu_test.hpp to distinguish 40 quests from exhibits and validate every directory row. Tools owns crates/core/src/lure_book/journal.rs. Respect the eight-byte header, seven-step limit and 8-bit frame indices. Check asset availability in a clean checkout.
5. Pass when a player can find the compass first, save, reload, inspect the portrait and get the changed NPC line. Test with full bag and storage, repeated A, no starter loss, and all original cards readable. Compare flash, RAM, packed bytes and menu navigation before expanding. If 16 extra entries make navigation unwieldy, review the pilot before adding another UI.

## B. Exhibit register

Use art IDs 159–174 from build/orchard-route/study/collectible-art/portraits/items. Copy vetted sources into tracked images/questbook during implementation. No build should depend on the study directory. The first eight keys below are proposed logical suffixes. Resolve to generated names at authoring time. Final positions require an editor pass.

| Art | Exhibit | Proposed interaction or existing completion flag |
|---|---|---|
| 159 | Tarnished Compass | compass · Tide Fossil, broken mast fitting |
| 160 | Crystal Feather | feather · crystal ledge near prism seam after Crystal captain |
| 161 | Petrified Seed | seed · grain bin outside the orchard press |
| 162 | Ancient Fang | fang · brush marks beside Ammonite Bed after Fossil captain and Brush |
| 163 | Forgotten Idol | idol · wet stone on spring shelf |
| 164 | Star Fragment | fragment · lookout telescope near Starfall |
| 165 | Collector’s Pocketwatch | watch · mantel at the Saltwind Bridge stop |
| 166 | Original Gathering Bell | bell · reef shrine after Reliquary captain |
| 167 | Lighthouse Lens | flag_signal_bell |
| 168 | Heartseed | flag_heartseed |
| 169 | Shellstone Crest | flag_shellstone_complete |
| 170 | Harvest Emblem | flag_huskfield_complete |
| 171 | Spore Medallion | flag_dewcap_complete |
| 172 | Reliquary Crown | flag_reliquary_complete |
| 173 | Crystal Insignia | flag_crystal_complete |
| 174 | Fossil Seal | flag_fossil_complete |

Use actual portrait stems and shorten on-screen labels to fit, e.g. Pocketwatch and Gathering Bell. The catalog deliberately has no Market crest. Market still counts toward campaign and Guild completion. The fragment and bell are commemorative finds. Preserve the existing Moon Garden and reef unlocks. Do not gate them again.

Split the work into milestone portraits and four early finds, then four late finds and the annex. Give each find one nearby hint and a recognizable prop built into the landscape. If a suggested landmark is absent, reuse a nearby wall or furnishing, update the hint and record the substitution. Verify all eight in either order where gates allow. Test before and after every gate. Eight existing exhibits should appear immediately when their original flags are earned.

## C. Annex and world reactions

Use four cases for coast and grove finds, expedition finds, and two sets of four milestone exhibits. Each A interaction checks its own four flags, hints at one missing exhibit and stops, or describes the finished case. Keep checks local. Place cases in distinct chunks as needed. Test the curator's combined 16-flag check in a free chunk. If it cannot fit, give each completed case its own inscription and omit a global reward until reviewed. No background scan.

First author eight short before/after conversations, one per hidden find. Then pilot three existing milestone reactions. A lighthouse keeper directs the player to the tidal pool after Signal Bell, a grower to the inner grove after Heartseed, and a ferryman to Reef Sanctuary after the final captain. Inspect current hints first and replace redundant lines. Keep battle, healer, shop and examiner actions usable. For visible changes prefer an existing gated doorway or alternate authored interior. A flag alone does not redraw a tile. Defer dynamic scenery until a measured prototype proves it fits.

## D. Optional Guild mastery

Keep Rare Finds as the chest award. A separate postgame examiner checks the eight opportunities from Cider, Sunken Works, Rootheart, Echo, Moon Garden, Salvage, Seed Bank and Reliquary. Use flag_zzz_cider_apple, flag_signal_bell, flag_heartseed, flag_zzzzz_voice_pearl, flag_zzzz_moon_cutting, flag_zzz_tools_hook, flag_zzz_tools_brush and flag_reliquary_complete. Confirm the campaign gate independently. Require a successful box KEEP using Old Seed, Moonbloom and Scale, in any order, even before meeting the examiner.

Inventory route history records both KEEP and DRAW. Today's last three routes have no DRAW rewards, but the VM has no route-history guard. Prototype three generated story flags set only after successful box storage in LureStation.cpp. Bind to validated lure/site pairs in data/lure-routes.toml. Avoid parsing route IDs in gameplay or adding a general opcode. Declare script flags through the supported compiler and verify references survive generation. Measure code size before adopting. A fourth optional bit records a one-time Guild seal. Use two adjacent desks if the gate plus hints exceed a chunk. No species, cash or consumable is required for recognition.

Test all six orders of the three KEEP actions, any visitor, later release, save/reload, duplicate KEEP, owning the species another way, cancel, DRAW, stale selection, storage full and retry. Only successful KEEP grants credit. If too costly, leave the challenge out and preserve Rare Finds. Do not substitute a chest or ownership check.

## E. After the first release

| Candidate | Next decision |
|---|---|
| Gathering guide and station feedback | Reconcile dkoz and dijq.2 with immediate reveals. Pilot one multi-source species and full-storage recovery. Remove obsolete waiting criteria in a separate review. |
| Shortcuts and interiors | Observe backtracking first. Trial one two-way connection gated by an existing milestone. Prove both directions, no early entry or trapped return. The study counts of eight shortcuts and 30 interiors are ideas, not quotas. |
| Renewables | Measure lure shortages against existing repeatable DRAW routes. Keep one-time harvests unless evidence supports a change. No walking timer or polling. |
| Story, rivals and discarded puzzles | Outside this plan. Keep the accepted winches, plates and rings. |

## Delivery and verification

Commit each playable unit with its tests and Bead. Split independent map areas between workers only with one integrator for the shared map and generated outputs. Run one AVR build at a time. Run native compiler tests for Tools changes, regenerate FX, validate the world, inspect the packed script profile, run host and VM tests and exercise the new rooms in Ardens. Run make final-gate at the integrated batch boundary, make fxtest-compile-all for shared fixtures and make suite-report. Compare to the baseline above.

Extend the one-save proof for every starter with separate counts for quests and exhibits. Check reload, interrupted writes, 128-species retention, no duplicate collection, and all old rewards. Rebuild fresh and focused checkpoints. Observe a player finding the first artifact from clues alone and returning to the annex. Track human campaign and physical hardware checks under ccss.1 and ccss.2. The existing Orchard verification ticket remains independent.

## Beads execution order

Epic CreatureGathererFX-6jfc tracks the museum. Start with .1 Compass. After the pilot, .2 milestone portraits can run alongside .3 early finds and then .4 gated finds. Merge both branches into .5 annex and reactions, then .6 verification and packages. CreatureGathererFX-3g8n tracks the optional Guild measurement separately after .6.
