# Gathering box comparison

[Open the local study](index.html). Start with a repeat visit and let the
player work out how to recruit a creature. The map is a small crop of Starter
Town around (78,73). It uses the current cart's tiles, prop frames, font,
player and creature sprites. This is a browser model of one interaction.
Walking is limited to the test area. It cannot change a game save.

## Findings so far

The feedback recorded in Bead 35he proposes immediate selection. The
[earlier scripted study](../2026-12-14-lure-stations/research/ls1/report.md)
does not establish how readily a fresh player notices a ready station.
There are no new human observations in this report.

* The guide gives one fine spirit lure. The first picker offers SquibbleSnail,
  SkitterCrab or squid immediately. The same box on a later visit with that
  lure offers bell, SquibbleSnail or squid after a return trip.
* The repeat picker closes on deposit. A lure is held. Six manual steps
  reveal tracks, and twelve make the box ready. At 16 frames per tile and
  52 fps, uninterrupted walking takes at least 1.85 seconds to tracks and
  3.69 seconds to readiness. Standing still never counts. The unskipped
  reveal and joining cue each take another 48 frames (0.92 seconds).
* The map changes a 16-pixel prop. Inspecting before readiness shows
  “Lure Set”. Pressing A shows the same text for withdrawal confirmation.
  A second A releases the lure and resets progress. The offer confirmation
  also drops the selection marker. These are reproducible differences
  between controls and visible information, independent of wait length.
* Successful recruitment spends one lure. Full storage preserves the visit.
  The study's Make room control substitutes for collection management.

## Trial and decision

Try the starter once. Compare repeat visits in different orders across
players to limit learning effects. For each version, record elapsed time,
the first action after deposit, steps before the first check, how readiness
was recognized, accidental withdrawals, hints needed, and the player's
description of the cost. Try full storage and the empty picker. The log
inside Observer notes records actions for the current trial and clears
on restart. Capture observations before switching versions.

| Version | What the trial isolates |
| --- | --- |
| Current | Existing prop changes, identical pending and withdrawal text, disappearing confirmation marker |
| Step feedback | Same 12-step rule with visible remaining steps, ready cue and explicit withdrawal and recruitment prompts |
| Instant choice | Same recruitment cost with immediate selection, no held visit or return journey |

My provisional choice is step feedback. It preserves a reason to explore and
fixes the ambiguous withdrawal prompt. If players with clear feedback still
pace in place or repeatedly abandon visits because of the walk, favor instant
choice. Keep the starter immediate in either case. Verify the chosen behavior
on FX with sound, save/reload, full-storage recovery and single spending
before adoption. The silent browser study does not measure device resources.
