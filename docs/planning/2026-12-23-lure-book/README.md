# Lure book prototype

The screenshots and controls below document the original mock. The [current guide](../../lure-book.html) uses the game’s packed pages. See the [current rules](../../game-design-spec/04-lures.md) and [editable field notes](../../../data/text/lure-flavor.md).

[Open the interactive mock](../../lure-book.html) or compare the
[SpireSquid creature log](../2026-12-21-compendium/README.md).
The mock opens on Pearl's source. Press B for the four-row list.
F means found at least once. H means at least one copy is in the bag.
All Water qualities share one entry.

![Pearl log, source, station and visitors](pearl-preview.png)

![Fourteen lure portraits](lures-preview.png)

The mock uses the [proposed lure routes](../../lure-routes.md).
The arrows and A/B keys work alongside the on-screen controls.
The sample save picker changes the history without touching a real save.

* [Log](log.png) — Up/down selects a lure. Left/right jumps four rows.
* [Source](source.png) — A opens this page even before discovery. The
  portrait shows the lure. The text names the creature to gather from or
  release. Up/down cycles sources. Try Honeycomb to compare the two ways to get it.
* [Stations](stations.png) — After the first pickup, A or right advances.
  Common lures list seven stations. Choose one with up/down. Single-station
  lures use the remaining space for sample field notes.
* [Visitors](visitors.png) — Preview all three KEEP choices and the
  guaranteed DRAW result where available. Previewing spends nothing.
  Only a successful KEEP or DRAW would mark the route used in the game.

The mock assumes all names and sources are visible from the start.
First discovery permanently unlocks stations and visitors. This is a
design proposal. The mock does not execute transactions.

Edit the HTML directly. After generating the cart, run
`node tools/balance/build-lure-book.mjs` from the repository root to
refresh the embedded routes, portraits and font. Add `--check` to verify
the embedded data. The Pearl PNGs are review snapshots.

See the [Orchard route and Questbook planning review](../2026-12-24-orchard-route/README.md) for the proposed third Compendium category.
