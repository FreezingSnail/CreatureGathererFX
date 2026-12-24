# 7. Progression: levels, evolution and stats

## Campaign pacing

Aim for a regular player's three strongest creatures to reach each captain **one or two levels ahead**. Exploring and training should help. Rushing can leave a party behind, and raising a large collection takes extra battles. Captain victories advance the campaign without granting XP or forcing anyone up to a minimum level.

## Captain teams

**Every mainland captain fields three creatures, including Trail.** This rule applies to all seven captain battles. The captain level in the pacing table is the highest level on the team. Tune the opening challenge through partner levels, move choices and the opportunity to recruit and heal before Trail.

Two local partners precede each captain’s original ace. Trail keeps the 25% reader behavior. The other six captains use their existing preferences. The [team study](../reports-archive/2026-12-23-captain-trios.md) compares the lineups against the previous single opponents.

| Captain | First | Second | Ace | Optional recruit for next region |
|---|---|---|---|---|
| Trail | Ember 4 | Bell 6 | Ardu 8 | Dandelion → Cloud |
| Shellstone | Shieldshoe 8 | SpireSquid 10 | BiggestSquid 10 | Acorn → BorerBit |
| Huskfield | Rock 10 | Hedge 12 | ScatterCrab 12 | Bell → Syrupip |
| Dewcap | Cloud 12 | Squid 14 | Dragon 14 | Dandelion → Billow |
| Market | GustTuft 12 | Tuftling 14 | Zap 16 | Sponge → Cuircuit |
| Crystal | FurnaceBeetle 16 | CoalGrub 18 | Skull 18 | Bell → Flickerfly |
| Grotto | ShardWisp 16 | FossilBloom 18 | ShatterCrab 20 | End of mainland campaign |

## Recruiting for the next captain

Each mainland region with a following captain should offer at least one local creature that helps against that next captain. For example, a Trail recruit should be useful at Shellstone. A player can also keep a favorite team. The last mainland region has no following captain in this sequence.

Check the full recruitment path. A player must be able to obtain the lure and claim the creature locally before leaving. Compare the existing party with one that trains the new recruit on the way to the next captain. Record the recruit's actual level, evolution and attacks at that fight. A matchup that helps only after extra training should be labeled accordingly.

## Wild victory XP

Every living party member earns its own award once per ordinary wild victory, even if it never entered combat. Switching in battle does not split XP. Knocked-out creatures and creatures in storage earn nothing. GATHER alone gives no XP. A later wild victory still qualifies.

1. Use the defeated wild creature's actual level **F** for the base award `2 × F × (F + 8)`.
2. For each eligible creature, use its pre-award level **L**. The gap is `L − min(F, R)`, where **R** is the mainland maximum for the current campaign stage. Determine the stage from completed captains, even inside dungeons or when revisiting older areas.
3. Apply the gap multiplier below, rounding down. This lets tougher dungeon enemies pay more without letting a dungeon bypass the campaign's training limits.
4. Limit the award to `(L + 1)³ − L³`, the XP span of one level. Add it to existing XP, preserving partial progress, and saturate at 13,824 XP (level 24).

| Next captain | Trail | Shellstone | Huskfield | Dewcap | Market | Crystal | Fossil | Postgame |
|---|---|---|---|---|---|---|---|---|
| Captain level | 8 | 10 | 12 | 14 | 16 | 18 | 20 | — |
| Reference R | 5 | 6 | 8 | 10 | 12 | 14 | 16 | 24 |

| Member's gap | 3 or less | 4 | 5 | 6 or more |
|---|---|---|---|---|
| Share of base XP | Full | Half | Quarter | Zero |

Before Fossil, beating a level 16 wild creature yields 768 XP at level 19, 384 at level 20, 192 at level 21 and zero at level 22. In that same battle a level 3 recruit earns 37 XP, enough to reach level 4 from 27 XP. A level 20 member beating a level 19 dungeon foe earns 513 XP before Fossil and 1,026 XP after it.

## Growth and evolution

- Level derives from cumulative XP. The threshold for level L is `L³`. Saved XP stays in the same two-byte field.
- Through level 8, maximum HP is `30 + 2 × L + seed × floor(L / 3)`. After 8, add half the further growth of that formula to the level 8 maximum, rounding the increase up. Living members retain missing HP when their maximum changes.
- Evolution follows explicit authored source, target and level entries. The three starter families evolve at levels 8 and 16. The roster has 50 transitions across 128 species.
- A qualifying evolution keeps the creature's XP and storage slot, installs the target species' moves and stats, and preserves missing HP. A refused write leaves the previous record intact so evolution can be retried.

## Balance evidence

In 2,000 simulated campaigns per profile, the entire captain party reached the target band at 95% of casual checkpoints, 97% of explorer checkpoints and 77% of collector checkpoints. Their respective training assumptions were 5–10, 10–20 and 20–35 extra wild wins per region. Doubled flat-rate XP reached 67%, 51% and 21% under the same conditions.

These are model results. Each encounter ends in a win, with one random member missing XP on 10% of multi-member wins. In a separate no-KO example, a level 3 recruit alongside two level 20 veterans reached level 20 in 19 mainland Fossil wins. The veterans reached level 22. Check actual training time and party rotation in playtests. Reproduce the comparisons with `node tools/balance/progression.mjs --xp-study`.
