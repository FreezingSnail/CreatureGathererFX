# Creature Gatherer music auditions

Each link opens an editable, looping ATMlib2FX v1 score. The [FX catalog](../../data/music/README.md) includes all nine local scores.
Six regions and combat select these scores. Reliquary Steps has no live route.

| Scene | Score | Loop |
| --- | --- | ---: |
| Starter Town, Meadow and Trail | [Overworld](overworld/song.json) | 42.24 s (was 28.16 s) |
| Combat | [Feint & Pounce](feint_and_pounce/song.json) | 34.56 s |
| A2 Shellstone Bay | [Paired Tracks](shellstone_bay/song.json) | 42.24 s (was 31.68 s) |
| A3 Huskfield Village | [Granary Waltz](huskfield_village/song.json) | 38.88 s |
| A4 Dewcap Grove | [Under the Spotted Cap](dewcap_grove/song.json) | 35.84 s |
| A5 Market City | [Two for a Sprout](market_city/song.json) | 38.40 s |
| A6 Crystal Cavern | [Split Light](crystal_cavern/song.json) | 36.00 s |
| A7 Fossil Grotto | [The Shell Remembers](fossil_grotto/song.json) | 43.52 s |
| A8 Reliquary Steps (proposed) | [Orbit of Stone](reliquary_steps/song.json) | 38.40 s |

Dewcap Grove includes the revised opening from `awxd`. The pipe carries the
first eight bars and the second half keeps the original arrangement. Fossil
Grotto reprises the bay melody in minor. Reliquary Steps borrows the opening
call from Feint & Pounce.

## Listen in the ATMlib player

From the game repository root, run the [preview script](../../tools/preview-combat.mjs)
with Node, Python 3.12, Make and a C compiler available.

```sh
PYTHON=python3.12 node tools/preview-combat.mjs
```

Open `build/combat-preview/player.html` and choose **Areas** or **Combat**.
The ninth entry, *Clash of Gatherers*, is retained as the previous combat reference.
The script compares its compiled bytes with [the game's source stream](../../data/music/source/combat.bin).
**Piezo (approx.)** simulates the speaker response.

The script uses ATMlib2FX at `~/code/arduboy/ATMlib2FX` by default. Set
`ATMLIB2FX_ROOT` to use another copy. The web player was removed upstream.
For a fresh build, set `ATMLIB_VIEWER_ROOT` to a copy of ATMlib2FX revision
`c3d5e7c` containing `LICENSE`, `tools/music_authoring/viewer/` and
`tools/music_authoring/library_player/`. The default viewer location is
`build/combat-preview/ATMlib2FX-c3d5e7c`.

The Overworld reprise reuses its existing A phrase after the original A-B
arrangement. Paired Tracks adds the existing B passage after its A-B-A form.
Both changes reuse only notes already in those user-authored scores.

The HTML, compiled streams and reports live under `build/combat-preview/`.
Only the JSON scores are needed to export the new music with ATMlib2FX.
