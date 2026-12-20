# Open Bay after the final captain

Finish Fossil Grotto to open the two offshore ferries and Saltwind Bridge.
These are optional expeditions. A chest rewards finding it, even if you
skip the local duel. Each row below suggests a different challenge.

| Island and wild levels | Goal | Opponents | Main chest | Previous → new lure |
| --- | --- | --- | --- | --- |
| Windward Shoals 20–22 | Land from Cliff Walk, find the west shoal and challenge Captain Finn's three water and wind creatures. | 97–100 | 65,64 | Crude water → fine water |
| Briar Isle 21–23 | Track GroveKeeper in the north woods and face Warden Bri's fully stocked team. | 101–104 | 69,44 | Crude wind → pure spirit |
| Wreck Cove 21–23 | Recover both lockers on the western spur and look for the second capsule creature in the wild. | 110–113 | 50,46 | Crude water → pure wind |
| Crown Reef 22–25 | Arrive from Orchard Hills and clear the five collectors around Crown Sage, including the sage. Look for AncientJaw. | 105–109 | 103,45 | Crude earth → pure water |
| Gull Island 20–22 | Find GustTuft and make a circuit through both tunnels, fighting the two island scouts along the way. | 87–88 | 99,60 | Crude wind → fine wind |
| Starfall Crater 23–26 | Seek OrbitRelic or FossilBloom and beat Oracle Fay's level 26 Ardu. | 114–118 | 122,59 | Crude earth → pure earth |

The western chain returns through Windward. The eastern chain returns
through Crown or either Gull hatch. Tideway (20–22, opponents 89–92)
has a crude water lure at 115,186. Quartz Cut (21–23, opponents 93–96)
has a crude earth lure at 162,194. Both lead back to the bridge, where
Bosun Lee and Pilot Kai wait. Wreck retains its Elixir at 55,58 and
Starfall its Crystal at 116,50.

## Reward scope

The six primary chests previously repeated three crude stacks twice each.
Change only the reward byte of rows 18, 21–24 and 26 in
[treasureData](../src/engine/world/TreasureData.hpp). Keep the saved order,
tile coordinates, encounter tables, ferry gates and trainer IDs. Each island
has its own encounter table and wild terrain. There is no separate hidden
habitat unlock or discovery flag on these islands.

All six lure IDs work with the four authored station groups. Tier changes
the water fishing table, while the regular box selects its three offers by
type alone. A pure lure does not guarantee a rare station recruit.
