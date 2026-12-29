# Open Bay playtest outcomes

The December 28 export `open-bay-2026-12-28T17-59-10.099Z.json` contains 22 nonblank general entries, nine area notes and a CPU note. Its 120 formal results were all marked Untested and the verified list was empty. The results below come from subsequent development work. Issue numbers abbreviate `CreatureGathererFX-fsgc.N`.

**Evidence scope.** “Closed” means the issue recorded automated checks on an earlier build. “Integrated” identifies work inspected in the current changes or focused runs. Neither establishes final package compatibility or implies a player approved the change. The last column lists checks still requiring human review.

## General feedback in export order

| Entry | Outcome and evidence | Human check |
|---|---|---|
| G01 · Walk cycle | Closed .34. Corrected directional frames with movement speed unchanged. Player and Blit checks passed. | Walk, stop and turn in all four directions. |
| G02 · Black NPC backgrounds | Integrated .35. The terrain manifest records 208 placements and 104 sprite/background pairs. Tile tests verified coverage and editor parity. | Inspect ground edges and silhouettes in each area on a monochrome screen. |
| G03 · Starter buildings | Closed .13–.16. Earlier access and door tests cover entering, leaving and explaining locks. The partner house is on the starter route. | Find each public entrance and understand any remaining lock without the guide. |
| G04 · Unstarted quests | Closed .18–.19. All 56 quests have discovery events. Navigation filters undiscovered cards and retains completions. | Check that first discoveries and later objectives make sense when explored out of order. |
| G05 · Fainting | Closed .26. The result screen retains the outgoing creature before replacement. | Judge timing, including simultaneous KOs and the last opponent. |
| G06 · Music switch | Closed .40. Right on the root menu toggles music for the session. The audio run recorded 507 checks and no underruns. | Find the control, hear mute and resume through Save, battle and area changes. |
| G07 · Short music loops | Integrated .41. Score reports extend Overworld from 28.16 to 42.24 seconds and Shellstone Bay from 31.68 to 42.24 seconds. Other tracks were outside this edit. | Listen through two loops of each on the final cart for seams and repetition. |
| G08 · Doors and stairs | Closed .14–.16. Walk-in entrances and exits, landing tiles and readable service markers replace ambiguous interactions. People, counters and transport still have explicit interactions. | Traverse both directions and check locked routes and accidental re-entry. |
| G09 · Collector response | Closed .24. Authored replies appear after world reconstruction, with scripted captain and rematch responses preserved. | Check that replies feel attached to the correct opponent. |
| G10 · Bag categories | Integrated .20. Left and right switch Items, Lures and Key Items. Parcel states follow story flags. The later world Bag run passed 153/153, including returning from detail. | Find the parcel, recognize its sealed state and confirm delivery removes it. |
| G11 · Seen habitat | Closed .27. Seen species expose Habitat and gathering hints. Unknown entries stay hidden and owned entries retain full navigation. Collection and lure book checks passed. | Use a hint to find a species previously only seen. |
| G12 · Map | Integrated .37. Left on the root menu opens the atlas with a position marker. B restores the menu. The 69 authored regions include detached areas. Lure book checks sample map entry, position preservation and return. | Check marker visibility and orientation indoors, at ferries and on islands. |
| G13 · Defeat return | Closed .11–.12. Explicit rest sets the recovery point. A fresh game has a fallback. Repeated losses, draws, reload and arena isolation were tested. | Lose after resting away from town and confirm the return is understandable. |
| G14 · Repeated tutorial | Closed .23. The first eligible wild encounter gates the lesson. Later draws use result messages. | Confirm the first explanation teaches the controls without repetition. |
| G15 · Wild name | Closed .23. The encounter opens with a species-specific panel. | Read long names at normal speed. |
| G16 · Draw result | Closed .23. A successful draw identifies the lure and stock in one dialog. Dedicated miss and full responses remain. | Distinguish drawing from recruiting and recognize full inventory. |
| G17 · Gathering choices | Closed .28. KEEP, DRAW where supported, and Back separate the actions. Reservation and retry checks cover held lures and refusal. | Try exchanging, backing out and retrying without prompting. |
| G18 · New recruit profile | Integrated .29. The joined page uses the Compendium profile after successful storage. Starter and lure book runs cover profile behavior. | Check repeat species, station, field and story gifts, then dismiss without skipping queued text. |
| G19 · Area announcement | Integrated .38. A region change displays a 48-frame name strip. Initial sampling and movement within the same region do not retrigger it. Lure book tests cover sample crossings. | Check readability after warps, ferries and defeat with other overlays visible. |
| G20 · Market purchases | Closed .30. Shellstone provides advice and directions. Supplies are sold in Market City, where the counter shows wallet, price and refusal or purchase feedback. Market, shop and Shellstone suites passed. | Follow the directions, earn coins and buy an item. |
| G21 · Anchor | Integrated .36. The manifest and tile tests isolate the anchor at (30,82) and preserves eight other uses of the original tile. | Check whether the symbol reads as an anchor at game size. |
| G22 · XP and levels | Closed .25. Wild wins report actual credited XP and level or evolution by party slot after a successful write. | Read each result with duplicate species, a capped member and a level-up. |

## Area notes in export order

| Section | Outcome and limits |
|---|---|
| 1 · Starter Town and first partner | .12, .13, .17, .20, .22, .29, .43. A shipwreck opening panel directs the player to the guide, who grants a lure and scripts two steps east. The player finishes the walk into the partner house. The regular station is on the trail. This is a short staged opening. A full cinematic and a fully escorted indoor sequence are unverified. All three starters, Tobin revisits and checkpoint reload passed the starter test. Gil seals the parcel for May. Verify the clipped tree and pickup notice visually. Early west passage after Trail is intentional. Market passage requires Market completion. |
| 2 · Meadow and first trophy door | .13–.15. Rest is available before the Trail win, including before and after Wren. Buildings and service signs distinguish the usable entrances. Ask a fresh player to identify the healer and club. |
| 3 · Trail Club trial | .39. Music routing covers the trial room around Pip and the captain. The issue records 128 room cells plus adjacent cuts and 447/447 audio checks. Listen across both former boundaries with the longer track. |
| 4 · Shellstone west crossing | .15, .28, .31, .32. The stamp office has an examiner and has no trial staircase. The path at (26,76) was reopened and tested round trip. For Pearl, take the Bell lure to the Bay box, select EchoPearl and DRAW. Fishing uses bait. Confirm a player can infer that distinction. |
| 5 · Meadow clinic and Swift Steps | .21. Five pads in order earn medicine. Avoid diamonds and repeats for the separate Swift Steps award, then visit the club examiner. Rules appear on the route. Verify discovery of the clean-run condition and examiner unaided. |
| 6 · Line Winder’s House | .32. Lookout directions connect the tracks and waiting father to the signal bell in Sunken Works, then point back home. Verify that the player follows the return route unaided. |
| 7 · Shellstone market and Collection house | .16, .30. The information counter directs players west of Bram by the lighthouse, facing north with Sponge or Pearl. The Collection entrance has a dedicated latch. Check both the jetty directions and seamless entry and exit. |
| 8 · Net Mender’s House | .32. The shore guide gives a Bell lure after the shell visit. The reply explains how EchoPearl yields a Pearl lure. Tess’s separate net reward is a Pearl lure. Check the distinction between the creature and both lures. |
| 9 · Shellstone stamp examiner | .15–.16. The star and attendant identify the stamp service. Walk-in landings and stationary prompts address the former stair hint. Check reapproach after leaving the entry tile and confirm the exterior return. |


## Integrated verification

Gate `20261229T002446Z-18879` passed all 62 selected Ardens suites with sound enabled.
The suite report and compile-all passed. Firmware uses 29,454 of 29,696 program bytes
and 1,945 bytes of static RAM. The smallest measured stack headroom was 284 bytes
during field actions. Logs are under `build/studies/fsgc-quest/`.

The fresh-starter test erased the save for each choice. From (78,76) walk three
tiles east, face south and press A. Finish the guide's dialogue and allow the
two-step escort to finish. Walk north into the house at (83,72), face north
and use A to open the picker. Choose with Down, then confirm. A held button
must leave the profile open. A new press dismisses it. Leave by walking south,
walk down three and east two to (85,76), then face north and talk to Tobin
twice. Save and reload. All three runs kept exactly one partner and the parcel.
Nellie, Pella and both Trail entry prompts now direct players to the east house.

The three-starter test passed 81 assertions. Separate fixtures cover repeat
conversations, healing, gather offers, battle replies, first badge, pier access
and clinic rewards. Regional journeys reached Fossil, with 113 captain rematch
checks, 99 Shellstone rematch checks and 10,821 save-interruption checks.
Some fixtures inject battle results. These runs cannot judge whether a new
player finds the next step without help.

## CPU note

A sound-on Ardens replay from (76,76) measured 64 frames in each mode.
The probe included the region lookup and overlay. No sample missed 52 fps.
Downward movement left 382 microseconds of margin in its slowest frame.
See `profile.log` and `timing.txt`. The probe was removed before the final gate.

| Input | Median µs | 95th percentile µs | Worst µs |
|---|---:|---:|---:|
| Stationary | 9508 | 9544 | 9604 |
| Hold right to (80,76) | 9700 | 9752 | 9784 |
| Hold down to (76,80) | 15800 | 18812 | 18848 |

## Playback and guide

Normal playback passed 507 checks and the extended decoder test passed 88.
Two successive rewinds yielded periods of 42,242 ms for Overworld and 42,245 ms
for Shellstone. There were zero underruns. Listen through two loops on hardware
to judge the transitions and repetition.

The illustrated guide and its standalone copy have identical HTML and five
relative images. The renderer checked 65,536 tile IDs and 32,256 atlas bytes
against the cart. All 377 stop positions were reachable in the navigation
index. The original 375 stop keys, 376 activity keys and 127 section keys
remain available. A disposable browser profile verified coordinate (35,97),
autosave, navigation and note export and import.

## Local review build

Use `Open-Bay-Review-v15/play.sh` and the adjoining guide. The original review
package and save backups are separate. All 19 fresh v15 checkpoints were
verified and all 32 package checksums passed. The loader accepted a headless
launch after removal of the redundant debug address range index. The flash
and data sections were byte-compared with the gate ELF. Debug line lookup
was checked with avr-addr2line.

| Artifact | SHA-256 |
|---|---|
| Review game.elf | 82ea3ad3d75ebfc5f9a3c21f629b6e74446e067ee56b9b3878b8de0bc608815d |
| Review data.bin | 739a3676c286a1c792ad48a7075502089811e0435b217cb1371dcccc30b34d27 |
| Full cart | 0ef7309998f783d7fcfc11f5df5fe28f534c22a3a4b5d0e0a3882ddabf5ae6ac |

The reviewed build includes local development map and script edits.
The scoped commits preserve unrelated work outside the index. They use
basic lure zero for two incidental gifts where the development VM supports
random gifts. Terrain composites and generated addresses depend on the map.
Keep each ELF, data image and checkpoints together.

A continuous unguided human playthrough, physical controls, speaker checks and
hardware timing remain unverified. Record new observations in the guide.

## Two-loop listening pass

I listened to 84.48 seconds of each score using the project's register-write
preview with oscillator state carried across the repeat. At 42.24 seconds
Overworld returns to the accented opening figure on beat. Shellstone Bay
returns to the higher moving line over the same pulse. I heard no added
silence, stutter or isolated click at either join. The bright attacks are
also audible within each pass. This preview approximates the synth.
Speaker balance and PWM noise still need the physical check in ccss.2.

The separate AVR soak crossed two stream wraps per track with zero
underruns. Consecutive wraps were 42,242 ms apart for Overworld and
42,245 ms for Shellstone Bay. The audio suite covers Save pause and
resume. The score change in 50efa96 leaves effect code and timing intact.

## Packaged checkpoint boots

Run `bash tst/ardens/checkpoint_boot.sh ../Open-Bay-Review-v15` from the
game repository with avr-nm and an Ardens CMake Unix Makefiles build
available. Set ARDENS_SOURCE to the Ardens checkout if needed.
All 32 manifest hashes passed. Each of the 19 saves loaded on a separate
virtual device with the packaged ELF and data. After two simulated seconds
with buttons released, all 19 were in world mode at the catalog coordinates,
including both postgame islands. This checks spawn state. Route progression
and save recovery are covered by the device suites.

## Fresh profiles in packaged v15 (.43)

An independent agent used the Ardens core and watched the display without
the guide. It chose the first route from prompts, then replayed the opening
on two more blank profiles. The packaged HEX SHA-256 was
`42112af23523ed730847b16f590d1b4333ad41eef71886372bd977b710a93df5`.
The ELF and data hashes are above. Each tap lasted 65 ms with 110 ms released.

From spawn, head southeast to the guide. Tap A through the escort, walk
north into East House and use A at the box. Press Down zero, one or two
times and confirm with A. Dismiss the profile and the next text with fresh
presses. The prompt about B opening actions appears while text still owns
the buttons. B appeared unresponsive until the text was dismissed. Use B
then Left for the map. Walk west to the sign and use A facing north at
the left machine inside Rest House. The sign and “Party rested” confirmed
the destination. The westward box hint drew attention away from the parcel.
All three profiles saw “Gil seals parcels. Take mine to May” twice.
The player thought Gil was speaking and kept looking for Tobin. Checking
world script 501 afterwards confirmed this was Tobin and the first talk
already set the parcel flag. The nearby crossing still said “Closed”.

The wild battle warned that Gather can miss and the foe still replies.
All three showed “Drew Acorn” with one in the bag.
With Squibblesnail and Squid the route reached a Skittercrab offer at the
box and the #004 profile. Skittercrab was still trading blows on the same
input sequence. It lost the wild battle and returned to the healer.
The other two lost to Scout Wren. Wait for the battle result before
walking to the box.

### State checks independent of the screen observations

- The packed script and starter journey tests check one starter lure,
  no second grant on repeat, consumption on selection, one stored partner
  and persistence of the parcel after Save. The lure station test checks
  that recruitment takes the stored count to two.
- The defeat script heals and issues one recovery message. The device
  journey checks dismissal and return to (78,76). The Shellstone journey
  uses a queued trainer win to verify the Trail flag without a Bay win,
  duplicate record or second XP award.
- The Open Bay script tests check both piers under all four flag combinations.
  At (76,82) Trail opens passage to (21,74).
  At (83,80) try the other crossing. Trail alone leaves it locked until
  Market City opens passage to (124,37).
- The clinic tests cover wrong order, five ordered pads and a clean repeat.
  Wrong order gives no medicine. A clean run sets a separate best flag
  that survives later mistakes. See `tst/script_tests/open_bay_test.hpp`
  and `tst/fxdatatest/shellstone_journey_test.hpp`.

### Trail clear and clinic attempt

The independent Squibblesnail run followed the mill hint along the south
bank. Before victory the clinic said “Beat the Trail captain first”.
After losing to Pip, the tester visited Collection, chose Skittercrab
with Down and A, and confirmed the empty party slot. The rematch went
to the player. The captain's second opponent then won. “Party recovered /
Try again” appeared in Rest House with both partners restored.

I replayed this route from blank in the same core and continued with
emulator snapshots for retries. I consulted the battle rules and checked
the ferry scripts for coordinates. No save or battle result was injected.
The stronger two-member party still lost. The following inputs worked.

1. In the grass by the box, use B then A to Gather against Bell. After
   drawing its lure, use B, Down twice and A to escape. Face the box,
   press A and confirm Bell. Use Collection to put it in slot three.
2. Follow the south bank west to the trophy door. Go north through
   the trial and up the narrow passage above Pip. Face the captain and
   press A. The party was Squibblesnail Lv5, Skittercrab Lv7 and Bell Lv3.
3. Confirm the opening attack with A each round. Once the opponent
   switched to the water creature, use Down and A for Swap, then
   Down and A to bring in Bell. Move Right twice to select the leaf
   each round. Finish with the default attack after the opposing switch.
   The win displayed “Trail cleared / Cross west to Bay”.
4. Exit south through the lobby. Walk north into the heart building
   northeast of the trophy door. Stepping on a pad displayed “Five marked
   pads / Follow them east” and “Avoid diamonds / for Swift Steps”.
   The live test stopped at the rules. The separate tests cover rewards.
5. At each Starter Town pier, walk down the dock, face right at the
   boat and press A. On the pre-win snapshot the west boat said “Win on
   the Trail”. After victory it landed in Shellstone Bay. The east boat
   said “Clear Market City” both times.

The independent tester found the captain unaided. Winning took a separate
assisted retry. The Skittercrab and Squid starts were checked through the
opening and recovery only. No human run or hardware listening pass has
been reported. Those remain open in ccss.1 and ccss.2.
