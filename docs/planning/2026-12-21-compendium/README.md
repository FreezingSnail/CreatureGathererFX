# Compendium pages

The compendium doubles as a gathering guide. SpireSquid (#42, species ID 41)
is the reference for the three 128×64 screens below. These are planning
mockups. The current game has the list and its S, O and C marks.

## 1. Gathering guide

Show the species sprite, the lure and where to use it. Group choices by
method so players can distinguish box offers from fishing or fossil finds.
Use the actual gathering tables. The guide is available before ownership.

[Native screen](spire-squid.png)

![SpireSquid gathering guide](spire-squid-preview.png)

## 2. Field notes

Unlock on first ownership. Give the full width to the author's flavor text,
without a creature sprite. The author writes each entry in
[compendium-flavor.md](../../../data/text/compendium-flavor.md).
The SpireSquid joke below is sample copy only. The eventual build should wrap
the author's text and flag overflow by species so no words are silently lost.

[Native screen](spire-squid-owned.png)

![SpireSquid field notes](spire-squid-owned-preview.png)

## 3. Species stats

Unlock alongside Field Notes. Show species types, attacks, evolution source
and level, and sample maximum HP at levels 1, 16 and 31. Derive these from
game data and the level formula. They describe the species across levels.

[Native screen](spire-squid-stats.png)

![SpireSquid species stats](spire-squid-stats-preview.png)

## Progress and storage

The permanent Owned mark unlocks both extra pages. They stay available if
the last specimen evolves. The separate Collected mark tracks the optional
living collection and has no effect on access.

Pre-render the pages at build time so the device only handles selection,
access and display. At one bit per pixel, 64 species × 3 pages × 1,024 bytes
is 192 KiB of image data before headers. Check firmware space separately.
