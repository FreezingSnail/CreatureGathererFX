# Open Bay campaign playtest

Give a first-time player a fresh save and the controls. Keep this sheet and
the route guide with the observer. Let the player choose a route. Record
where they ask for a hint, what they tried and the exact hint given.

Record the date, commit, firmware and cart hashes, hardware or Ardens version,
sound setting and starter. Keep the player's existing saves separate.
Start the clock when control begins in town. Exclude breaks and record
each split at the first captain victory. Include detours and retries.
Count time spent deliberately gaining levels separately within each split.

| Region | Split minutes | Party levels at captain | Losses | Grinding minutes | What slowed the player down? |
| --- | --- | --- | --- | --- | --- |
| Starter Town | | | | | |
| Shellstone Bay | | | | | |
| Huskfield Village | | | | | |
| Dewcap Grove | | | | | |
| Market City | | | | | |
| Crystal Cavern | | | | | |
| Fossil Grotto | | | | | |
| Postgame until first island return | | | | | |

## Training and party changes

Record the levels of all occupied slots before the first attempt at each
captain. Note the number of wild wins, deliberate training wins, knockouts
and storage swaps on that leg. The [progression target](game-design-spec/07-progression.md)
is a party one or two levels above the captain. Keep the target hidden
from the player. If they train a late recruit, record its starting level
and how many wins it needs to catch up. Note when a player stays in an
area after XP stops or reaches the level cap before Fossil.

## Collection houses

Look for a small house with a sign on its right. Stand one tile south of
the center door, face north and press A. Check that B returns to the street,
then check Party from the field menu. A swap should preserve both members’
current HP. The table gives zero-based door coordinates on the world map.

| Region | X | Y |
| --- | ---: | ---: |
| Starter Town | 71 | 73 |
| Shellstone | 36 | 72 |
| Huskfield | 26 | 25 |
| Dewcap | 69 | 26 |
| Market | 127 | 26 |
| Crystal | 154 | 41 |
| Fossil Grotto | 131 | 70 |

## Collection and captain checks

- At the first box, observe whether the player distinguishes recruiting with KEEP from exchanging with DRAW. Record the first use of the Lure Book.
- Note whether each recruitment sign helps the player find and train a useful partner. Record each captain’s opening creature, any switches and the final opponent.
- At a fishing or fossil preview, observe one decline and one acceptance. Compare the bag before and after. Declining costs nothing. A successful fish costs one Sponge.
- On a disposable save, cancel a release, try a party member, then release a duplicate. Save and reload. Check that the other copy remains and the ownership check survives.
- After Grotto, return to the guide. Ask what the six lights mean and what remains to collect.

## What to observe

- Note when the player finds the guide, chooses a starter, gets a wild
  encounter and collects a creature from a gathering box. Can they explain
  what the box is waiting for?
- Ask what the guide lost and how the player can help. After a duplicate
  joins, can the player find the compendium, explain the eye and check marks, and tell
  which count toward 128? Check that evolving the only specimen keeps
  both entries unlocked. Repeat the check after reloading a save.
- Record missed exits, collisions, accidental travel, unreadable dialogue
  and unexpected music changes. At the bell, Heartseed and Orrery, note
  which clue led to the objective and how the player found the way out.
- Observe a manual SAVE. Record the location, party HP, inventory and active
  station before saving. Wait for completion, restart with that same save
  and compare each value. Record whether the music resumes.
- After the final captain, ask what changed. Record the ending text the
  player remembers, their first destination and whether they found the
  bridge and an island ferry. Check the landing and return at each pier
  separately if the player skipped one.

For each reproducible defect, file a Bead with the build, map position,
prior flags or save, input sequence, expected and actual result, and repeat
count. Link the issues and the completed sheet to `ccss.1`.

## Automated route check

Run `make fxtest-headless FXTEST_INOS=tst/fxdatatest/test_fossil_journey.ino`
with Ardens configured. The scripted journey supplies trainer outcomes
and controls encounter rolls. After saving, reloading and defeat recovery
it walks through both island chains and checks the ferry landings.
Keep human timing, difficulty and readability observations separate.

## Follow-up · Fishing and fossils (CreatureGathererFX-8ygq)

Revisit both activities together. The shell at Fossil Skull Arch currently
allows repeated free fossil recruits. Fishing checks for a Sponge but spends
one only on KEEP, so declining allows unlimited rerolls.

The goal is for both activities to require a lure. Leave the exact cost and
timing open until the next design pass. Compare the effect on duplicates
and the last missing species against the [collection study](collection-effort.md).
Test a decline, a full box and a reserved lure in both regions. Selector
entries 17 and 18 put the player beside the Shellstone sites.
