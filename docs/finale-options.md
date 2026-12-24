# Where should the journey end?

The playable ending remains at Fossil Grotto. The decision in Bead
`jjzz` is open. [View the three dungeon conversations](captain-dialogue.html)
or see the [offshore routes and rewards](postgame-islands.md).

## The current journey

| Captain | Before the duel | What changes | On a later visit |
| --- | --- | --- | --- |
| Shellstone (first-battle row 88, rematch row 102) | Three boats are missing in fog. The captain points to the lighthouse cellar. | Ring the signal bell. Three horns answer. The lift returns to the lighthouse and the captain accepts a duel. | The crews are home. Victory points north to the orchards. |
| Dewcap (first-battle row 15, rematch row 98) | The trees have no leaves in spring. Look inside the stump. | Wake the Heartseed. Buds appear in the story and the captain accepts a duel. | The oaks have leaves again. Victory points east to High Woods. |
| Fossil Grotto (first-battle row 31, rematch row 99) | The star chart has gone dark. Follow the skull arch to the Orrery. | Align the Orrery. Six islands appear on the chart and the captain accepts a duel. | The captain announces that island boats are sailing. |

These changes are dialogue. The map art, battle rules and access conditions
stay the same. The player still has to win against level 20 ShatterCrab.
Victory sets `flag_fossil_complete`. The six island lights guide ships home,
and the captain directs the player to the river. Control returns at (117,73). The player can save manually,
backtrack or take the crossing to River Forks. Saltwind Bridge and the
Orchard Hills and Cliff Walk island ferries open. Defeat heals the party
and returns it to Starter Town (78,76).

## Three possible endings

| Option | Story payoff | Routes and resources | Save and return |
| --- | --- | --- | --- |
| Keep Fossil Grotto | The seventh victory ends the campaign. The chart points to six optional destinations. | No additional boss, assets, flags or route work. | Keep manual SAVE, the cleared captain response, return crossing and defeat recovery. |
| Add an island epilogue | Pay off the chart at Starfall Crater. Oracle Fay already leads with OrbitRelic and ends with Ardu. | Keep Grotto as the ferry unlock to avoid a circular gate. Reach Starfall via Crown Reef or Gull Island. Add a closing scene on a spare save row (rows 104–127 are still free; packed library rows 104–110 own no save bit, so this needs a new world trainer row, not a library entry). Check the existing defeated bit for repeat handling and measure the script before adding a new flag. | Leave the player at Starfall with the footbridge back. Test a reload before and after victory, a second visit and the trip back from Starter Town after defeat. |
| Add Reliquary Steps | Give a new final captain a dedicated destination and move the main ending beyond the Grotto. | Select new land, a trainer, access rules, a distinct clear condition and revised Grotto text. Budget new map content, encounters, scripts and assets. Decide which postgame gates move. | Provide a permanent exit and decide between manual SAVE with backtracking and a return warp. Test both sides of the gate, a loss and re-entry. |

The [older area proposal](planning/2026-12-14-seven-regions/design.md) needs
revision before implementation. Its rectangle at x48–71, y44–55 includes
that area's trainers and the Windward trainer by their map-native keys in
`maps/world_map.json` (the old pre-cutover numeric rows no longer apply;
world trainers are dense rows 0–96 with rematches at 97–103). `flag_reliquary_complete` now means the Orrery is aligned, which
happens **before** the Grotto captain's first battle (row 31). Reusing it for a later boss would mark that
boss complete early.

## Measurement and decision

The current cart uses 252 of 256 dialogue/text panels (4 pages remain;
`text_entries` 252 in the Open Bay validation output). Each additional panel
requires 384 bytes of FX raster plus its text entry, so any new ending
dialogue must reuse existing panels, trim elsewhere, or claim one of the
last four pages — there is no room for a multi-page new closing scene
without reclamation. The lowered shared
trainer-win dispatch (synthesized from map-native trainers, not authored)
has a 128-byte slot; at the biug.10 gate it used 100/128 bytes. Recompile
to check any change, since zero bytes can be operands as well as padding.
Measure any firmware changes with audio enabled.

The owner decision covers the ending location, the identity of any
additional captain, the presentation and the return behavior. No new area,
boss, ending trigger or automatic save has been added.
