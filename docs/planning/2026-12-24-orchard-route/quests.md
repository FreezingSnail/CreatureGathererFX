# Quest and reward register

[Orchard plan](README.md) · [Interactive flag review](quest-flags.html) · [Data](quest-flags.json)

Club branches check badge and stamp eligibility on request. The challenge rows describe evidence, separate from the awarded flag.

Award Old Seed only from the Seed Bank chest. Bo checks the chest record even if the lure was spent. A club examiner awards the stamp. When a companion quest’s chapter and all local evidence are complete, set the issued flag on that interaction. The landmark can recheck the prerequisites if the player cleared a room early. An existing claim always prevents a second grant.

The 38 quests have 46 objective and hint pairs. Each heading opens its Questbook preview. The saved events can be more granular than the player-facing objectives. Read arrows in order, with earlier room clears credited retroactively. A plus sign requires every event in any order. Only numbered story flags already have assigned flag IDs. See [state design](firmware.md) for chest and species keys.

| Quest | Reward | Objectives |
|---|---|---|
| [First companion](#starter) | Level 3 companion | 1 |
| [The long way west](#wind) | Bay route stamp | 1 |
| [Bring them home](#boats) | Signal Bell | 1 |
| [Room for the harvest](#orchard) | Amber Apple | 1 |
| [A dry crossing](#ford) | River route stamp | 1 |
| [Wake the grove](#roots) | Heartseed | 1 |
| [A bridge to market](#thread) | Market route stamp | 1 |
| [Old roots](#bud) | Old Seed at chest, stamp at club | 1 |
| [Across the cliff](#voice) | Echo Pearl | 1 |
| [Set the sky turning](#stars) | Orrery | 1 |
| [The field report](#return) | Orchard expedition badge | 1 |
| [First aid drill](#clinic) | Swift Steps | 1 |
| [Five good pushes](#wheel) | Millwright | 1 |
| [Careful picking](#herbs) | Green Thumb | 1 |
| [Thread the vines](#vine) | Root Runner | 1 |
| [A steady hand](#cargo) | Dockmaster | 1 |
| [Short orbit](#moon) | Moon Walker | 1 |
| [Medicine run](#pantry) | Field Medic | 1 |
| [Lure collector](#rare) | Rare Finds | 1 |
| [An ear for echoes](#echoes) | Cellar Key | 1 |
| [Habitat survey](#haven) | Habitat Keeper | 1 |
| [Six island voices](#isles) | Island Correspondent | 1 |
| [A sticky seal](#orchardpost) | Sap lure | 1 |
| [The night shift](#infirmary) | Mushroom lure | 1 |
| [A light for the shoals](#lantern) | Battery lure | 1 |
| [The missing pattern](#etching) | Quartz lure | 1 |
| [One gull too many](#gulls) | Tooth lure | 1 |
| [A jar of moonlight](#moonwater) | Moonbloom lure | 1 |
| [Winter stores](#preserves) | Honeycomb lure | 1 |
| [The final chime](#dusk) | Scale lure | 1 |
| [A torn net](#net) | Pearl lure | 1 |
| [A paper envelope](#spores) | Honeycomb lure | 1 |
| [Harbor watch](#bell) | Tooth lure | 1 |
| [A new shoot](#seed) | Quartz lure | 1 |
| [The last drop](#ciderglass) | SugarGlass | 2 |
| [The wandering buoy](#harborlight) | BuoyBud | 2 |
| [A bloom before dawn](#nightbloom) | LilyStar | 4 |
| [The eighth note](#bellsong) | Carillon | 4 |

<a id="starter"></a>

## [First companion](questbook.html#starter)

Story · Level 3 companion · [Inspect flags](quest-flags.html#starter)

| Step | Objective | Hint |
|---|---|---|
| 1 | Take the guide’s lure to the gathering box. Choose a partner. | In Starter Town, ask the guide for your first lure. |

`flag_gift` #1 (Guide gives first lure) → `flag_started` #3 (Choose starter)

Both events already write flags.

<a id="wind"></a>

## [The long way west](questbook.html#wind)

Story · Bay route stamp · [Inspect flags](quest-flags.html#wind)

| Step | Objective | Hint |
|---|---|---|
| 1 | Bring Nellie’s report to the fish market. | Look for Nellie by the pond. Pella is at the fish market. |

`wind_p2` (Scout Nellie) → `wind_p5` (Pella)

Follow chapter order. Credit a cleared room on arrival.

<a id="boats"></a>

## [Bring them home](questbook.html#boats)

Story · Signal Bell · [Inspect flags](quest-flags.html#boats)

| Step | Objective | Hint |
|---|---|---|
| 1 | Start the lighthouse pumps and ring the Signal Bell. | Bram is waiting at Shellstone Bay. Look for Sunken Works. |

`boats_p4` (Keeper Bram) → `flag_signal_bell` #20 (Ring Signal Bell)

Follow chapter order. Credit a cleared room on arrival.

<a id="orchard"></a>

## [Room for the harvest](questbook.html#orchard)

Story · Amber Apple · [Inspect flags](quest-flags.html#orchard)

| Step | Objective | Hint |
|---|---|---|
| 1 | Get both presses running in the cider cellar. | Gil needs both presses. Check both rooms in Cider Cellar. |

`orchard_p6` (Presser Gil) → `presses` (Restore both presses)

Follow chapter order. Credit a cleared room on arrival.

<a id="ford"></a>

## [A dry crossing](questbook.html#ford)

Story · River route stamp · [Inspect flags](quest-flags.html#ford)

| Step | Objective | Hint |
|---|---|---|
| 1 | Ask Odo about the ford. Tell Miri when it is safe. | Odo knows the safe bank. Find Miri in Dewcap Grove. |

`ford_p9` (Ferryman Odo) → `ford_p11` (Miri)

Follow chapter order. Credit a cleared room on arrival.

<a id="roots"></a>

## [Wake the grove](questbook.html#roots)

Story · Heartseed · [Inspect flags](quest-flags.html#roots)

| Step | Objective | Hint |
|---|---|---|
| 1 | Follow the sprouts in Rootheart to find the Heartseed. | Ask Lin about the hollow stump in Dewcap Grove. |

`roots_p10` (Mycologist Lin) → `flag_heartseed` #21 (Recover Heartseed)

Follow chapter order. Credit a cleared room on arrival.

<a id="thread"></a>

## [A bridge to market](questbook.html#thread)

Story · Market route stamp · [Inspect flags](quest-flags.html#thread)

| Step | Objective | Hint |
|---|---|---|
| 1 | Bring the bridge measurements to Tess in Market City. | Val needs sailcloth. Take the measurements to Tess. |

`thread_p12` (Rope maker Val) → `thread_p14` (Tess the tailor)

Follow chapter order. Credit a cleared room on arrival.

<a id="bud"></a>

## [Old roots](questbook.html#bud)

Story · Old Seed at chest, stamp at club · [Inspect flags](quest-flags.html#bud)

| Step | Objective | Hint |
|---|---|---|
| 1 | Show Bo in Crystal Cavern a sample from the Seed Bank. | Ask Sen about the seeds before going to the Seed Bank. |

`bud_p15` (Gardener Sen) → `r3` (Seed bank · Moss Hollow) → `bud_p16` (Lapidary Bo)

Follow chapter order. Credit a cleared room on arrival.

<a id="voice"></a>

## [Across the cliff](questbook.html#voice)

Story · Echo Pearl · [Inspect flags](quest-flags.html#voice)

| Step | Objective | Hint |
|---|---|---|
| 1 | Follow the echoes past the cliff wall to find the pearl. | Ask Ada where she heard an answer through the rock. |

`voice_p17` (Climber Ada) → `echo_pearl` (Recover Echo Pearl)

Follow chapter order. Credit a cleared room on arrival.

<a id="stars"></a>

## [Set the sky turning](questbook.html#stars)

Story · Orrery · [Inspect flags](quest-flags.html#stars)

| Step | Objective | Hint |
|---|---|---|
| 1 | Return three seals to the central vault under the skull arch. | Pax spotted a skull arch north of the lake. Start there. |

`stars_p18` (Fossil guide Pax) → `flag_reliquary_complete` #10 (Align Orrery)

Follow chapter order. Credit a cleared room on arrival.

<a id="return"></a>

## [The field report](questbook.html#return)

Story · Orchard expedition badge · [Inspect flags](quest-flags.html#return)

| Step | Objective | Hint |
|---|---|---|
| 1 | Show Fay the chart on Saltwind Bridge, then visit Gran Dot. | Bring any member of your starter family to Gran Dot. |

`return_p19` (Bridge tender Fay) → `return_p0` (Gran Dot with a member of the starter family)

Read the starter family at Gran Dot. Count evolved or regathered members in the party.

<a id="clinic"></a>

## [First aid drill](questbook.html#clinic)

Challenges · Swift Steps · [Inspect flags](quest-flags.html#clinic)

| Step | Objective | Hint |
|---|---|---|
| 1 | Reach the clinic chest in at most 10 moves. | Only steps that move you count. Save one for the chest. |

`clinic_best` (Pass in Field clinic · Meadow)

Measure moves ≤ 10 per attempt. Save success only. Opening the chest alone is insufficient.

<a id="wheel"></a>

## [Five good pushes](questbook.html#wheel)

Challenges · Millwright · [Inspect flags](quest-flags.html#wheel)

| Step | Objective | Hint |
|---|---|---|
| 1 | Load the mill press in 5 pushes or less. | At the mill, walk around the crate. Only pushes count. |

`wheel_best` (Pass in Mill shed · River Forks)

Measure pushes ≤ 5 per attempt. Save success only. Opening the chest alone is insufficient.

<a id="herbs"></a>

## [Careful picking](questbook.html#herbs)

Challenges · Green Thumb · [Inspect flags](quest-flags.html#herbs)

| Step | Objective | Hint |
|---|---|---|
| 1 | Wake the sprouts in order without a mistake. | At the herbalist, check the whole path before stepping. |

`herbs_best` (Pass in Herbalist’s hut · High Woods)

Measure errors ≤ 0 per attempt. Save success only. Opening the chest alone is insufficient.

<a id="vine"></a>

## [Thread the vines](questbook.html#vine)

Challenges · Root Runner · [Inspect flags](quest-flags.html#vine)

| Step | Objective | Hint |
|---|---|---|
| 1 | Open the Seed Bank in 3 gate swaps or less. | At the Seed Bank, plan which gates can stay open. |

`vine_best` (Pass in Seed bank · Moss Hollow)

Measure swaps ≤ 3 per attempt. Save success only. Opening the chest alone is insufficient.

<a id="cargo"></a>

## [A steady hand](questbook.html#cargo)

Challenges · Dockmaster · [Inspect flags](quest-flags.html#cargo)

| Step | Objective | Hint |
|---|---|---|
| 1 | Cover both diamonds in Salvage Hold in 6 pushes or less. | In Salvage Hold, line up the last push on each diamond. |

`cargo_best` (Pass in Salvage hold · Wreck Cove)

Measure pushes ≤ 6 per attempt. Save success only. Opening the chest alone is insufficient.

<a id="moon"></a>

## [Short orbit](questbook.html#moon)

Challenges · Moon Walker · [Inspect flags](quest-flags.html#moon)

| Step | Objective | Hint |
|---|---|---|
| 1 | Cross at most 8 rings in Moon Garden. | In Moon Garden, count the return trip too. |

`moon_best` (Pass in Moon garden · Starfall Crater)

Measure warps ≤ 8 per attempt. Save success only. Opening the chest alone is insufficient.

<a id="pantry"></a>

## [Medicine run](questbook.html#pantry)

Challenges · Field Medic · [Inspect flags](quest-flags.html#pantry)

| Step | Objective | Hint |
|---|---|---|
| 1 | Find all 3 roadside medicine chests. | Check the clinic, the mill and the herbalist in any order. |

`r0` (Field clinic · Meadow) + `r1` (Mill shed · River Forks) + `r2` (Herbalist’s hut · High Woods)

All required, any order. Derive completion from the set.

<a id="rare"></a>

## [Lure collector](questbook.html#rare)

Challenges · Rare Finds · [Inspect flags](quest-flags.html#rare)

| Step | Objective | Hint |
|---|---|---|
| 1 | Find Old Seed, Scale and Moonbloom in the remote puzzle rooms. | Check the Seed Bank, Salvage Hold and Moon Garden. |

`r3` (Seed bank · Moss Hollow) + `r4` (Salvage hold · Wreck Cove) + `r5` (Moon garden · Starfall Crater)

All required, any order. Derive completion from the set. Assumes each room chest awards its specified lure.

<a id="echoes"></a>

## [An ear for echoes](questbook.html#echoes)

Challenges · Cellar Key · [Inspect flags](quest-flags.html#echoes)

| Step | Objective | Hint |
|---|---|---|
| 1 | Clear Cider Reserve and Last Refrain. | Check Cider Cellar and Echo Vault for bonus rooms. |

`b3` (Cider Cellar · Bonus) + `b4` (Echo Vault · Bonus)

All required, any order. Derive completion from the set.

<a id="haven"></a>

## [Habitat survey](questbook.html#haven)

Challenges · Habitat Keeper · [Inspect flags](quest-flags.html#haven)

| Step | Objective | Hint |
|---|---|---|
| 1 | Beat hidden trials in Sunken Works, Rootheart and the Reliquary. | Look beyond the main rooms in all three dungeons. |

`b0` (Sunken Works · Bonus) + `b1` (Rootheart · Bonus) + `b2` (Reliquary · Bonus)

All required, any order. Derive completion from the set.

<a id="isles"></a>

## [Six island voices](questbook.html#isles)

Challenges · Island Correspondent · [Inspect flags](quest-flags.html#isles)

| Step | Objective | Hint |
|---|---|---|
| 1 | Talk to a local on each of 6 islands. | Use the ferries and tunnels. Visit a new island each time. |

`p20` (Birdwatcher Ivo) + `p21` (Diver Una) + `p22` (Hedge keeper Eli) + `p23` (Carver Pia) + `p24` (Rigger Moss) + `p25` (Star reader Soli)

Six distinct island conversations, any order. Each visit counts once.

<a id="orchardpost"></a>

## [A sticky seal](questbook.html#orchardpost)

Favors · Sap lure · [Inspect flags](quest-flags.html#orchardpost)

| Step | Objective | Hint |
|---|---|---|
| 1 | Ask Gil for sap to seal a packet. Take it to May. | Start with Tobin in Starter Town. Gil has the sap. |

`orchardpost_asked` (Tobin) → `orchardpost_met` (Presser Gil) → `orchardpost_paid` (Give Sap lure successfully at Weaver May)

Allow earlier room clears. Keep the final visit pending if the bag is full.

<a id="infirmary"></a>

## [The night shift](questbook.html#infirmary)

Favors · Mushroom lure · [Inspect flags](quest-flags.html#infirmary)

| Step | Objective | Hint |
|---|---|---|
| 1 | Take a sample from the herbalist chest to Miri. | Ask Rue in Meadow. Check the hut in High Woods. |

`infirmary_asked` (Medic Rue) → `r2` (Herbalist’s hut · High Woods) → `infirmary_paid` (Give Mushroom lure successfully at Miri)

Allow earlier room clears. Keep the final visit pending if the bag is full.

<a id="lantern"></a>

## [A light for the shoals](questbook.html#lantern)

Favors · Battery lure · [Inspect flags](quest-flags.html#lantern)

| Step | Objective | Hint |
|---|---|---|
| 1 | Move the salvage crates. Ask Moss for a spare cell. | Find Una on Windward Shoals. Try Salvage Hold. |

`lantern_asked` (Diver Una) → `r4` (Salvage hold · Wreck Cove) → `lantern_paid` (Give Battery lure successfully at Rigger Moss)

Allow earlier room clears. Keep the final visit pending if the bag is full.

<a id="etching"></a>

## [The missing pattern](questbook.html#etching)

Favors · Quartz lure · [Inspect flags](quest-flags.html#etching)

| Step | Objective | Hint |
|---|---|---|
| 1 | Bring Eli’s sketch from Briar Isle to Bo in Crystal Cavern. | Start with Pia on Crown Reef. Find Eli on Briar Isle. |

`etching_asked` (Carver Pia) → `etching_met` (Hedge keeper Eli) → `etching_paid` (Give Quartz lure successfully at Lapidary Bo)

Allow earlier room clears. Keep the final visit pending if the bag is full.

<a id="gulls"></a>

## [One gull too many](questbook.html#gulls)

Favors · Tooth lure · [Inspect flags](quest-flags.html#gulls)

| Step | Objective | Hint |
|---|---|---|
| 1 | Ask Pella about the limping gull, then check with Odo. | Ask Ivo on Gull Island. Pella knows the fish stall. |

`gulls_asked` (Birdwatcher Ivo) → `gulls_met` (Pella) → `gulls_paid` (Give Tooth lure successfully at Ferryman Odo)

Allow earlier room clears. Keep the final visit pending if the bag is full.

<a id="moonwater"></a>

## [A jar of moonlight](questbook.html#moonwater)

Favors · Moonbloom lure · [Inspect flags](quest-flags.html#moonwater)

| Step | Objective | Hint |
|---|---|---|
| 1 | Bring Kit Reed a cutting from the Moon Garden chest. | Ask Soli at Starfall Crater. Use the Moon Garden rings. |

`moonwater_asked` (Star reader Soli) → `r5` (Moon garden · Starfall Crater) → `moonwater_paid` (Give Moonbloom lure successfully at Kit Reed)

Allow earlier room clears. Keep the final visit pending if the bag is full.

<a id="preserves"></a>

## [Winter stores](questbook.html#preserves)

Favors · Honeycomb lure · [Inspect flags](quest-flags.html#preserves)

| Step | Objective | Hint |
|---|---|---|
| 1 | Open the cellar reserve. Tell Gus the stock is ready. | Ask May in Huskfield. Cider Reserve has three presses. |

`preserves_asked` (Weaver May) → `b3` (Cider Cellar · Bonus) → `preserves_paid` (Give Honeycomb lure successfully at Porter Gus)

Allow earlier room clears. Keep the final visit pending if the bag is full.

<a id="dusk"></a>

## [The final chime](questbook.html#dusk)

Favors · Scale lure · [Inspect flags](quest-flags.html#dusk)

| Step | Objective | Hint |
|---|---|---|
| 1 | Solve Last Refrain and tell Ada what you heard. | Ask Pax in Fossil Grotto. Listen in Echo Vault. |

`dusk_asked` (Fossil guide Pax) → `b4` (Echo Vault · Bonus) → `dusk_paid` (Give Scale lure successfully at Climber Ada)

Allow earlier room clears. Keep the final visit pending if the bag is full.

<a id="net"></a>

## [A torn net](questbook.html#net)

Errands · Pearl lure · [Inspect flags](quest-flags.html#net)

| Step | Objective | Hint |
|---|---|---|
| 1 | Take the torn net to Tess in Market City. | Pella needs a patch. Tess uses sailcloth in Market City. |

`net_sent` (Collect delivery from Pella) → `net_paid` (Give Pearl lure successfully at Tess the tailor)

Only the successful handoff finishes this errand.

<a id="spores"></a>

## [A paper envelope](questbook.html#spores)

Errands · Honeycomb lure · [Inspect flags](quest-flags.html#spores)

| Step | Objective | Hint |
|---|---|---|
| 1 | Deliver the spores to Miri in Dewcap Grove. | Keep Kit’s envelope dry on the way to Dewcap Grove. |

`spores_sent` (Collect delivery from Kit Reed) → `spores_paid` (Give Honeycomb lure successfully at Miri)

Only the successful handoff finishes this errand.

<a id="bell"></a>

## [Harbor watch](questbook.html#bell)

Errands · Tooth lure · [Inspect flags](quest-flags.html#bell)

| Step | Objective | Hint |
|---|---|---|
| 1 | Ring the Signal Bell in Sunken Works and return to Bram. | Bram counts boats at Shellstone Bay. Check the pumps first. |

`flag_signal_bell` #20 (Dungeon milestone) → `bell_paid` (Give Tooth lure successfully at Keeper Bram)

Only the successful handoff finishes this errand.

<a id="seed"></a>

## [A new shoot](questbook.html#seed)

Errands · Quartz lure · [Inspect flags](quest-flags.html#seed)

| Step | Objective | Hint |
|---|---|---|
| 1 | Tell Lin about the Heartseed found in Rootheart. | Look for the hollow stump. Lin is back in Dewcap Grove. |

`flag_heartseed` #21 (Dungeon milestone) → `seed_paid` (Give Quartz lure successfully at Mycologist Lin)

Only the successful handoff finishes this errand.

<a id="ciderglass"></a>

## [The last drop](questbook.html#ciderglass)

Companions · SugarGlass · [Inspect flags](quest-flags.html#ciderglass)

| Step | Objective | Hint |
|---|---|---|
| 1 | Restore both presses in Cider Cellar. | Gil saw tiny tracks in the sugar on the mill floor. |
| 2 | Offer Caramel at the ancient orchard hollow. | Press A with room in storage. SugarGlass joins automatically. |

`presses` (Restore cider presses) → `ciderglass_lure` (Receive Caramel lure) → `ciderglass_claimed` (Recruit SugarGlass at the ancient orchard hollow)

Offer Caramel once with A. Keep the lure on failure. Set the claim only after recruitment succeeds.

<a id="harborlight"></a>

## [The wandering buoy](questbook.html#harborlight)

Companions · BuoyBud · [Inspect flags](quest-flags.html#harborlight)

| Step | Objective | Hint |
|---|---|---|
| 1 | Restore the light at Shellstone Bay. | Ask Bram about the drifting light at Shellstone Bay. |
| 2 | Offer Beacon at the lighthouse overlook. | Press A with room in storage. BuoyBud joins automatically. |

`flag_signal_bell` #20 (Restore lighthouse) → `harborlight_lure` (Receive Beacon lure) → `harborlight_claimed` (Recruit BuoyBud at the lighthouse overlook)

Assumes ringing the bell restores the light. Offer Beacon once with A. Keep the lure on failure. Set the claim only after recruitment succeeds.

<a id="nightbloom"></a>

## [A bloom before dawn](questbook.html#nightbloom)

Companions · LilyStar · [Inspect flags](quest-flags.html#nightbloom)

| Step | Objective | Hint |
|---|---|---|
| 1 | Help the herbalist wake the sprouts in order. | Visit the herbalist in High Woods. Wake the sprouts. |
| 2 | Recover the Heartseed in Rootheart. | The sprouts are awake. Ask Lin about the hollow stump. |
| 3 | After seven wins, find the Moon Garden cutting. | With the Heartseed, try the rings in Moon Garden. |
| 4 | Offer Dawn at the Moon Garden shrine. | Press A with room in storage. LilyStar joins automatically. |

`sprouts` (Wake sprouts in order) → `flag_heartseed` #21 (Recover Heartseed) → `r5` (Moon Garden cutting) → `nightbloom_lure` (Receive Dawn lure) → `nightbloom_claimed` (Recruit LilyStar at the Moon Garden shrine)

Offer Dawn once with A. Keep the lure on failure. Set the claim only after recruitment succeeds.

<a id="bellsong"></a>

## [The eighth note](questbook.html#bellsong)

Companions · Carillon · [Inspect flags](quest-flags.html#bellsong)

| Step | Objective | Hint |
|---|---|---|
| 1 | Ask Ada about the sound in the cliff. | Ada heard a reply through the cliff wall. |
| 2 | Trace the notes in Echo Vault. | Follow the echoes from the cliff to Echo Vault. |
| 3 | Solve Hidden Constellation in the Reliquary. | Take the notes from Echo Vault to the Reliquary. |
| 4 | Offer Chime at the Reliquary bell pedestal. | Press A with room in storage. Carillon joins automatically. |

`voice_p17` (Ask Ada about the cliff) → `echo_pearl` (Recover Echo Pearl) → `b2` (Hidden Constellation in Reliquary) → `bellsong_lure` (Receive Chime lure) → `bellsong_claimed` (Recruit Carillon at the Reliquary bell pedestal)

Last Refrain belongs to Echo Vault (b4). The Chime requires Hidden Constellation in the Reliquary (b2). Offer Chime once with A. Keep the lure on failure. Set the claim only after recruitment succeeds.
