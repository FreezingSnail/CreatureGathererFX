# Seven town discoveries

> Update for CreatureGathererFX-8pl3. The guided walks in this proposal were cut. The script engine moves the player with the camera and has no independent pan. All exploration is manual. See [current town visits](../../authoring.md#town-visits).

Proposed design for CreatureGathererFX-5xc4. The player should spot something odd, press A to get a better look, and have a reason to tell someone about it. The seven visits are independent. No new errands or badges are required.

## First playable scene

Start on a side spur of Open Bay's waterfront. Show a loose bell rope trailing off the top of the screen. Put a lookout beside the player, with three clear tiles north. Facing the lookout and pressing A gives “See that rope? | Follow it up.” Dismiss the line to walk north. Let the final view sit until the player moves. The rope leads to a lighthouse rail with a pair of tiny wet footprints beneath it. Inspect the prints before the Signal Bell for “Boot prints. | They stop here.” After the bell, the line becomes “A second set | leads home.” Frame the first pair under the rail and leave the direction of the second set to the text.

The sailor nearby gives the payoff after the bell. “Found my boy. | Lost my boots.” Test whether players notice the prints without another prompt. If they miss them, adjust the framing before adding text.

## Seven scenes

Use the nearest existing house or street as a starting point for scouting. These are proposed compositions. Check sight lines, tile availability and collision before choosing coordinates.

| Town and anchor | A interaction and final view | Optional follow-up |
|---|---|---|
| Open Bay, Line Winder’s House | Follow the rope to the lighthouse rail as above. | Revisit after the Signal Bell. A note in a moored boat introduces Pip. |
| Shellstone Bay, Net Mender’s House | A shell collector leads you through a break in the rocks. A crescent of shells outlines a pocket beach. | Two fishers argue about bait. The child settles it with “Bell for EchoPearl. I tried both.” Leave the beach open for walking back. |
| Huskfield, Press House | A farmer points up a trampled row. The scarecrow’s missing hat is sitting on a tiny mound beside the last stalk. | Inspect the mound for chew marks. The beekeeper hints at using Sap to lure Syrupip and choosing DRAW for Honeycomb. |
| Dewcap, Spore Nursery | Follow exposed roots until the trunk fills the screen. A small research tent is tucked between the roots. | A field note reads “Day six. The roots grew around my tent.” A second entry after the local win asks who moved the tent back. |
| Market, Collections Office | Take the stairs to a short rooftop walk. Rows of awnings below form the same pattern as the collector’s display. | Inspect a newspaper stand. Before the local win it predicts a home victory. Afterward it prints the correction upside down according to the vendor. |
| Crystal, Lens Workshop | A miner leads you along a seam. The final view shows two matching crystal tips across a gap. | One miner hears wishes. Another hears echoes. Inspect the far tip to find the same three scratches as on the near one. |
| Fossil, Cast House | Start at what looks like a fence. Walk along the ribs until the skull enters view. End with one missing tooth clearly framed. | Let the archaeologist react to the existing Ancient Fang discovery. A field journal records fresh tracks leaving the dig. Preserve the Brush and captain requirements. |

Keep the last frame legible in 8×4 tiles. A hat, crystal pair or tooth gap needs a recognizable silhouette. Prototype with the production tiles first. If a rooftop or large skeleton needs art, scope that art separately and retain the scene in the plan.

## People worth remembering

Keep the four roles distinct. Required guides retain their existing progression duties. Hint NPCs teach a specific action or point out the walk. Item NPCs use the existing seven one-time house gifts, with a retry when full. Lore NPCs carry the stories below. Assign lines to existing locals where possible. No random reward carries a progression item.

**Pip, a traveling mapmaker**, draws each town from memory. Use the same sprite and the same crooked map detail. Each encounter works as a first meeting. Pip's lines are draft copy for the text layout pass.

| Stop | Pip's line |
|---|---|
| Open Bay boat note | “Borrowed the boat to map the coast. Forgot the oars. — Pip” |
| Shellstone beach | “I drew the shore at low tide. Now my bench is in the sea.” |
| Huskfield field edge | “That scarecrow gave me better directions than the farmer.” |
| Dewcap tent | “I marked this tree twice. Once for each side.” |
| Market roof | “From up here I can see where I went wrong.” |
| Crystal seam | “I asked for directions. Got my own voice back.” |
| Fossil ribs | “I drew a fence. You found a dragon.” |

Use the note at home and one active Pip location selected by existing campaign milestones. Verify progression order and visibility support before placing actors. If conditional placement is impractical, use signed sketches at the intermediate stops and meet Pip in person at the dig. After the Fossil win, the Open Bay note reads “Made it home. Drew the oars first.” No encounter counter.

**Two stories crossing town lines**

- The Line Winder calls her brother in Crystal the worst knot tier on the coast. At the Lens Workshop he admits his sister still mails him ropes with the knots already tied. After the Crystal win, her spool holds a perfectly tied knot and a note saying “Did this one myself.”
- The Shellstone child brags about the world's biggest SquibbleSnail. A Market collector displays an empty box with the same claim. The Fossil archaeologist finally admits lending them both the same measuring tape. “Starts at ten.” Keep the museum's existing snail joke intact.

## Build order and checks

1. **Open Bay prototype.** Inspect the native world map and script capacity. Record the approach, A press, final frame and walk back in Ardens. Test before and after the Signal Bell. Confirm the manual path and repeat visits work even when approaching from another side.
2. **Shellstone and Huskfield.** Test the two practical lure hints against [the lure routes](../../lure-routes.md). Start the snail story and establish Pip's visual identity. Verify gifts still retry when full and cannot be collected twice after saving.
3. **Dewcap and Market.** Test discovery from the opposite direction, rooftop return, and changing text. Check that skipping prior towns' optional scenes leaves the dialogue intelligible.
4. **Crystal and Fossil.** Pay off both stories and Pip's return. Test the dig with and without the Brush, before and after the Fang, then revisit Open Bay. Run the existing Fossil journey and all seven house routes.
5. **Release check.** Regenerate the atlas, validate the native world, run packed script tests and the final gate. Review screenshots at 128×64. Record actual text, flag, flash and RAM changes.

Use the current [authoring workflow](../../authoring.md) and [script patterns](../../world-script-patterns.md). A face interaction followed by a short guided walk moves the camera with the player. Keep the approach unambiguous and the walk free of encounters, warps, mandatory triggers and obstacles. Never force the player to walk back through a trigger.

The last validated build used 29,674 of 29,696 firmware bytes, 977 of 1,024 text entries and 176 of 192 flags. Target zero firmware growth and zero new flags. Aim for at most 35 additional packed text entries across the seven scenes, including Pip and callbacks. Measure after each pair of towns, including the local 128-byte script limit per 8×4 chunk. Replace existing flavor text or shorten exchanges first if space runs tight. Preserve required guidance and every existing reward.
