# Quest progression and recovery audit

[World review](world-review.html#quests) · [Questbook](questbook.html) · [Flag ledger](quest-flags.html) · [Reference test](quest-audit.cjs)

Run `node quest-audit.cjs` here after generating the world plan. The script reads the proposed 38 quest records, actual Questbook strings and assigned study keys. It uses a small independent reference model for interactions. It does not execute the VM or walk the map. Its retry tests assume an indivisible successful write. The cartridge must still demonstrate that behavior during interrupted saves.

## Results

Both an ordinary playthrough and a run that banks all reusable room, milestone and island evidence before talking to quest givers reach the same completion records. The model tested 84 rejected actions followed by retry, including all 12 lure payments, six chest pickups and four companion claims. It also checked 740 possible orders of the five unordered challenges, plus all six score boundaries. Earlier evidence includes only durable events. Dialogue and payment still happen in order. The same result after reloading a serialized set checks the intended flag semantics only.

| Records | Gate and recovery rule |
|---|---|
| 11 chapters | The previous chapter enables the next journal entry. A prior Signal Bell, presses, Heartseed, Seed Bank chest, Echo Pearl or Orrery remains valid. Offer the next missing conversation on the next visit. The battle ending reads the seven captain victories independently. |
| 6 score challenges | Allow another attempt after collecting the room reward. Check the winning attempt at the threshold and one above. A cancelled attempt does not count. A later poor result cannot erase a pass. Count the clinic chest step. Waking the sprouts after a mistake still qualifies for Dawn even without Green Thumb. |
| 5 collecting challenges | On club interaction, check the three medicine chests, three rare chests, two bonus clears, three habitat clears or six island conversations. Credit each event once, even if it preceded the club visit. Do not require the player to keep the items. Mark the badge paid only at the examiner. |
| 8 favors | Visiting a room before accepting the request must not waste the corresponding evidence. Talk to the named giver and recipient. Keep the final handoff pending on a full stack. A consumed lure never resets the paid flag. |
| 4 errands | Carry delivery evidence as a flag. Net and spores start at Pella and Kit Reed. Bram and Lin read their dungeon milestones and chapter prerequisites. A blocked delivery remains available. |
| 4 companions | Require the specified chapter and all local evidence before issuing the matching offering. At a wrong site, after cancellation, on a full store or during a failed write, retain the issued state. A successful claim survives release. |

## Content and integration risks

- All eight favor hints now identify their first contact. The test checks each name. Test discoverability on the map before the entry is known. A hint hidden behind a conversation cannot help find that conversation.
- Distinguish the two presses in the main Cider Cellar from three in Cider Reserve. Echo Vault contains Last Refrain. Hidden Constellation in Reliquary is the late Chime gate. Taking Last Refrain alone must not issue Chime.
- Preserve starter family evidence through evolution and storage. A strict original-individual check cannot be reconstructed with only a starter species code. The proposed family fallback lets a released starter be replaced. Older saves without starter identity need a migration or explicit fallback.
- Issue each offering when the last prerequisite is recorded. If the room was cleared first, allow a later interaction to issue it. Never require the player to clear a one-shot room twice.
- The Seed Bank chest already supplies Old Seed. Showing its sample to Bo should use the chest record rather than spend the lure or accidentally pay it twice. The Moon Garden cutting and the medicine sample should also be evidence, independent of inventory.
- The existing [chest code](../../../src/engine/world/FieldSource.cpp) marks a row only after adding one item. Two clinic doses need a defined transaction when the Tonic count is 98. Verify room for both before giving either. The same issue applies to multiple Elixirs.
- The [VM](../../../src/vm/ScriptVM.cpp) records an inventory result on GiveLure. Guard payment with the success condition. A trainer victory or room clear and its paid reward must remain distinct. Repeated club checks should handle several simultaneous eligibilities without losing a claim.
- Failure after adding a companion but before persisting the claim is outside the reference test. Exercise full collection, failed write, reset at each write boundary, reload and a repeat visit in the actual save implementation. Check the shared guide gift and picker path as well.

The remaining evidence needed for a cartridge sign-off is physical access, actual script branches, NPC visibility, save migration and interrupted writes. The counter fixtures do not solve the puzzle layouts.
