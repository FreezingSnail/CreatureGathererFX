# Where should the journey end?

The playable ending remains at Fossil Grotto. The decision in Bead
`jjzz` is open. [View the three dungeon conversations](captain-dialogue.html)
or see the [offshore routes and rewards](postgame-islands.md).

## The current journey

| Captain | Before the duel | What changes | On a later visit |
| --- | --- | --- | --- |
| Shellstone, row 25 | Three boats are missing in fog. The captain points to the lighthouse cellar. | Ring the signal bell. Three horns answer. The lift returns to the lighthouse and the captain accepts a duel. | The crews are home. Victory points north to the orchards. |
| Dewcap, row 27 | The trees have no leaves in spring. Look inside the stump. | Wake the Heartseed. Buds appear in the story and the captain accepts a duel. | The oaks have leaves again. Victory points east to High Woods. |
| Fossil Grotto, row 30 | The star chart has gone dark. Follow the skull arch to the Orrery. | Align the Orrery. Six islands appear on the chart and the captain accepts a duel. | The captain announces that island boats are sailing. |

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
| Add an island epilogue | Pay off the chart at Starfall Crater. Oracle Fay already leads with OrbitRelic and ends with Ardu. | Keep Grotto as the ferry unlock to avoid a circular gate. Reach Starfall via Crown Reef or Gull Island. Add a closing scene for row 118. Check the existing defeated bit for repeat handling and measure the script before adding a new flag. | Leave the player at Starfall with the footbridge back. Test a reload before and after victory, a second visit and the trip back from Starter Town after defeat. |
| Add Reliquary Steps | Give a new final captain a dedicated destination and move the main ending beyond the Grotto. | Select new land, a trainer, access rules, a distinct clear condition and revised Grotto text. Budget new map content, encounters, scripts and assets. Decide which postgame gates move. | Provide a permanent exit and decide between manual SAVE with backtracking and a return warp. Test both sides of the gate, a loss and re-entry. |

The [older area proposal](planning/2026-12-14-seven-regions/design.md) needs
revision before implementation. Its rectangle at x48–71, y44–55 includes
Wreck Cove trainers 110–113 and Windward trainer 97. Row 31 is already at
(34,30). `flag_reliquary_complete` now means the Orrery is aligned, which
happens **before** trainer 30. Reusing it for a later boss would mark that
boss complete early.

## Measurement and decision

The current cart uses 79 of 256 dialogue panels. Each additional panel
requires 384 bytes of FX raster plus its text entry. The shared
`trainer_win` script has a 128-byte slot. Its last nonzero byte is at
offset 90. Recompile to check any change, since zero bytes can be operands
as well as padding. Measure any firmware changes with audio enabled.

The owner decision covers the ending location, the identity of any
additional captain, the presentation and the return behavior. No new area,
boss, ending trigger or automatic save has been added.
