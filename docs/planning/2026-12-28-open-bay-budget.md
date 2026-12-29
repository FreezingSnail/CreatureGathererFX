# Open Bay playtest budget study

December 28, 2026 · CreatureGathererFX-8631 · Research only

**Keep the current event VM. Generate more display panels and lookup tables in CreatureGathererTools. Add one small rest command for checkpoints.** Keep battle timing, input, inventory transactions and saving in firmware. Preserve scripted walking for a guided opening.

The 22 general notes in `open-bay-2026-12-28T17-59-10.099Z.json` drove this study. The first goal is a playable trip from the guide to the Trail Club, including healing, a loss, returning to the last healer, a successful draw, a recruit and the first badge. The resulting controls should work through postgame.

## Measured limits

| Sound-enabled build | Program bytes | Static SRAM | Flash free | After 150 B reserve |
|---|---:|---:|---:|---:|
| Review control | 29,674 | 1,947 | 22 | −128 |
| Small firmware changes on existing data | 29,438 | 1,929 | 258 | 108 |
| Above with generated FX replacements | 29,084 | 1,928 | 612 | 462 |
| Feedback prototype before Bag tabs | 29,312 | 1,937 | 384 | 234 |
| Feedback prototype with Bag tabs | 29,462 | 1,938 | 234 | 84 |
| Same, omitting scripted walks | 29,290 | 1,937 | 406 | 256 |

**Only the control reproduces the playtest game.** These are separate whole-image links against the sound-on profile. The feature and generated-data trials use stand-in cart addresses, page IDs and command values. Their matching cart, editor support and scripts do not exist yet. Do not launch those ELFs. The program limit is 29,696 bytes, the project static SRAM limit is 2,160 and physical SRAM is 2,560. The 622 bytes left in the Bag trial also have to cover stack and interrupts. No new stack or frame-time measurement was made.

The 590 B difference between control and the generated-data trial is a target to prove in stages. The 84 B left after the reserve in the larger prototype cannot cover every unmeasured feature with confidence. Repacking changes addresses and compiler decisions. [GCC 7.3 link-time optimization](https://gcc.gnu.org/onlinedocs/gcc-7.3.0/gcc/Optimize-Options.html#index-flto) operates across source files, so use combined links for decisions.

## How to recover room

1. **Specialize the shipping build to commands used by the cart.** Decoding all 2,060 slots found zero uses of Picker, PickerRegular, IfStation, ClearLure, Heals and Move. Keep Move and the live PickerStarter, Station, Heal and Xp paths. Omitting the other five handlers and the obsolete picker consumer saved 100 B alone. Make the build profile reject any use of a disabled command, or generate feature switches from validated input. Preserve compiler and fixture coverage. Only dropping the complete scripted walk path saves the extra 172 B in the final comparison.
2. **Share the saved flags and simplify the terrain cache.** Read live flags from the snapshot, including quest and guild writes. Initialize on a fresh game. This saved 23 static bytes alone. Give each of the 45 cached terrain cells a byte, costing five bytes and removing ninth-column bit reconstruction. Compare both chest coordinate bytes together on AVR. These three changes with the five command omissions produced the small firmware row. Test all nine columns, edge clipping, plates and chest IDs. Keep unaligned host reads safe.
3. **Move static rendering to the FX cart.** Bake continuation marks into generated dialogue panels. Of 1,022 distinct page IDs only one needs both a final and continuing variant. This saved 96 program bytes alone. Bake the five type badges and 18 result footer backgrounds, then draw live icons and damage over them. On the broader prototype, replacing the caption table and draw path with a 256-byte strip saved 122 B. Verify the extra raster traffic.
4. **Move the 19-entry music directory to FX.** A 95-byte table read one five-byte row at a track change saved 104 B alone. Resolve addresses from the packer. Keep synth playback and the audio read counter. Test paused saves and battle/result transitions.
5. **Precompute growth as needed.** The evolution target and learned mask trials saved 96 B together. A separate XP trial saved 50 B. Tables would cost 3,200 B for 25 × 128 targets, 102,400 B for 32 possible input masks per level/species and 51,200 B for padded XP rows. Generate from the same authoring rules. Exhaustively compare values and byte order to [Evolution.hpp](../../src/creature/Evolution.hpp) and [LevelCurve.hpp](../../src/creature/LevelCurve.hpp). Pass the bank offset in the 24-bit address. The installed AVR indexed readers take an eight-bit index. Preserve KO, vacancy, HP, evolution and refused-write behavior.

The generated-data row includes steps 1–5 except the result footer, which is part of the feedback rows. Streaming 24-bit address reads added 30 B, and changing three single-byte reads added 24 B. Both exceeded flash. Expanding species status to one byte per creature saved 52 B at a cost of 64 static bytes. Leave that representation alone for now.

## VM decisions and data limits

- In matched builds, naming the foe and drawn lure with direct page selection used 29,176 B. Adding an indexed Say command used 29,220 B. Both were sized at the existing gather-eligible entry hook. The larger comparison also favored direct selection by 42 B. Use direct page IDs for dynamic feedback and regular Say for story text. The wider prototype includes non-gatherable wild encounters too.
- A station-specific Rest command added 42 B and two saved bytes in a paired trial. A broader native Heal rewrite added 46 B and would have to distinguish defeat and story heals. The small difference matters less than correctness. Record the player's walkable approach tile only at approved healers. Initialize to the start, restore on defeat, and resynchronize motion and encounter state. Keep scripted heals such as the signal bell independent.
- [The map compiler](../../../CreatureGathererTools/crates/core/src/builder.rs) and [profile validator](../../tools/check-world-script-profile.cpp) cap text at 1,024. Say and the queue already carry 16-bit indices. A first increase to **1,536** gives 514 additional text pages and keeps 38-byte records within the 16-bit blob cursor. For 2,048 or more, remove redundant offsets in favor of fixed stride or widen the offsets and cursor together. Validate padded lengths, world validation, panel generation and editor readers. Keep generated dynamic panels in their own ranges with explicit bases. Reserve no hard-coded ranges from the trials.
- Keep the six-page queue, 24-byte battle scripts and 128-byte local/global slots. One local slot already uses all 128 bytes including the terminator. Trainer victory occupies 116. Growing the dialogue bank does not change these limits. Generate a reply per trainer row, use it only when the victory script has no reply and preserve captain/rematch lines.
- **Save layout proposal** — bump version 14 to 15, grow flags from 24 to 30 bytes and append the two-byte checkpoint. The snapshot grows from 168 to 176 bytes and ends at byte 192 exclusive. Allocate IDs 184–239 to the 56 quest starts, keeping existing IDs fixed. Raise both tools and game limits together and preserve 255 as the sentinel. If further growth is needed, move the store to 256 and respect flash page writes. Update save tools, checkpoint fixtures and recovery tests together. Use fresh development saves.

## Coverage of the general feedback

| Player experience | Recommended implementation and evidence |
|---|---|
| Starter buildings, early healing and club layout | The two houses and mill have explicit Trail gates in [interiors.toml](../../data/areas/interiors.toml). Open the first rest house early or put a healer outside. Trail lobby already has an unconditional heal at (18, 9). Reproduce the access problem before changing its logic. Give the entrance, stairs and locked state distinct art. |
| Walk through doors and stairs | Pilot a walkable pressure tile with a stand warp and separate safe landing at Trail Club. [World.cpp](../../src/engine/world/World.cpp) dispatches these on manual arrival. Check held input, return direction, locked exits, same-chunk scripts and cross-chunk resynchronization. Collection storage is a special faced interaction. Keep route boundaries separated. |
| Defeat and shop | Use Rest above. The only shop script is at (131, 97). The starting wallet is empty, Tower rewards grant coins and [shop input](../../src/engine/menu/InventoryMenu.cpp) silently declines unaffordable or full-stack purchases. Identify Shellstone's fish market clearly. Show the refusal reason before adding a vendor or changing the economy. |
| Wild name, drawn lure and repeat tutorial | Generate a named encounter panel and a named lure panel with live count. Replace the three unconditional draw-hit instructions with a short result. Keep the first eligible lesson. Preserve the reveal and terminal result before dismissal. |
| Fainting, XP, levels and defeated collectors | Use the existing result timer for a short faint cue. Announce gains only after the store accepts each surviving member. The trial distinguished gain and level-up by species, without numeric totals. Trainer victories need a reply after returning to the world. Wild wins currently award XP. |
| Lure choices and new recruits | Label KEEP, DRAW and Back explicitly. Trial A once to keep, retaining the separate DRAW confirmation. Use a preview image before commitment and the existing Compendium page after success, waiting for input. The trial covers station and field joins. Starter and scripted grants still need their own checks. |
| Hidden quests and seen habitats | Set start bits at real conversations or actions. Skip hidden rows in both directions and ten-entry jumps. Show an empty book if necessary. The cart contains 56 quests and 194 cards. Show only Habitat and its recruit hint to seen creatures. Owned creatures keep all tabs. |
| Bag and key items | Filter the existing 30 cached item IDs into Items and Lures. Use actual progression flags for a key-item page. The trial includes rod, hook, brush and the undelivered parcel. Audit remaining quest objects before shipping. |
| World map and area names | The trial uses 1,024 pre-rendered screens, one per 8 × 8 tile block, costing 1 MiB of FX. Marker precision is approximate. Map detached interiors to their entrance or a local inset. Author region names at actual crossings. Music boundaries alone misidentify some rooms. |
| Walking, NPC backgrounds and anchor | Check the 12 player frames against the three-frame direction order. Opaque world tiles explain the black NPC backing. Generate terrain-specific composites and revise the anchor in the existing sheet. Preserve tile properties. Profile vertical scrolling against horizontal motion and idle with the same ELF. The reported 40% Blit figure is a playtest observation. |
| Music switch and longer tracks | The sizing trial uses a session toggle with result cues retained. Show state in the menu, verify save pause/resume and keep longer track data on FX. Recheck stream lengths and loops. |

The broader builds omit finished graphics and text, stairs and region authoring, shop refusal feedback, faint animation, full control prompts, a persistent music preference and any new compositions. The trial map, Bag contents, cue timing and controls are design options. No claim that every request fits yet.

## Verification and evidence

Start with firmware specialization and saved flags. Rebuild with sound after each change. Next generate dialogue and audio tables, then measure a working Trail rest, loss and reload. Use the existing compiler and `make gen`, check host and VM tests, run the affected Ardens suites and `test_stack`, verify audio, power cuts, quests, growth and frame timing, then run the full final gate with the repacked cart.

The [local measurements](../../build/studies/8631/measurements.csv) and [cart inventory](../../build/studies/8631/inventory.log) accompany the isolated source snapshot, per-trial patches and compiler logs. Main rows in order are control, simple, economy, preview, bag and bagmanual. The two over-budget rows use Arduino diagnostics only. Earlier quest-only cost probes used a placeholder empty card. The final rows reserve card 194 after the 194 existing cards.

The source snapshot used the working tree at 8185361 with its existing edits, Arduino CLI 1.2.0 and AVR GCC 7.3.0. Initial and restored controls from `make ram` reproduced the review HEX byte for byte. All 2,659,926 FX data bytes matched the start of the review data file. Packed scripts, text, dialogue panels and quest pages matched the generated inputs. No shipping sources, review binaries or saves were changed.
