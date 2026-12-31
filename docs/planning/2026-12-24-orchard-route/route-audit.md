# Orchard traversal audit

[World review](world-review.html) · [Guard teams](collectors.html) · [Reproduce the checks](route-audit.cjs)

Run `node route-audit.cjs` from this directory with the local walkable Orchard study present. The script reads the authored world map, the walkable tiles in tiles.tsx, the proposed collector and chest data, and the study's actual room and movement handlers. It changes no game data.

## Findings

The model found a way home from every position reached from the starter spawn at each regional checkpoint. All seven captains are approachable in the expected order. Each stage opens access to at least one free rest before the next captain. The study's 29 residents and all 97 opponents have a reachable adjacent square in both endgame graphs. The 12 proposed treasure chest rows are reachable at the same dungeon depth as their guards.

| Captain wins | Reachable positions in authored map | Newly reachable room approaches |
|---:|---:|---|
| 0 | 194 | Field Clinic (47,71) |
| 1 | 1,301 | Sunken Works (21,116), Cider Cellar (30,55) |
| 2 | 1,561 | Mill Shed (59,25) |
| 3 | 2,803 | Rootheart (82,112), Herbalist’s Hut (109,27) |
| 4 | 3,068 | Seed Bank (151,34) |
| 5 | 3,468 | Echo Vault (151,58) |
| 6 | 4,549 | Reliquary (122,123) |
| 7 | 5,837 | Salvage Hold (54,42), Moon Garden (118,43) |

**Timing matters.** The permanent fishing hook and Moon Garden cutting are postgame rewards by geography. Avoid requiring either for a captain or a mainland route. The Brush becomes available before Crystal. Keep Seed Bank accessible from Moss Hollow without requiring the Brush.

## Proposed guard checks

Apply victory checks to forward movement only. Coordinates are tile X,Y. Tests closed each group of stairs, then opened them in order. The next guard was always reachable before opening its gate. The same order held with late ferries, bonus habitats and the lighthouse shortcut open.

| Dungeon | First guard and forward tile | Second guard and forward tile | Final guard and milestone tile |
|---|---|---|---|
| Sunken Works | Intake Kit (21,115) **and** (28,115) | Pumpkeeper Sol (31,124) | Keeper Mae (23,216) |
| Rootheart | Scout Ivy (82,111) | Warden Ash (68,184) | Keeper Elm (71,215) |
| Reliquary | Warden Paz (122,124) | Guard Rae (140,124) | Keeper Noa (111,165) |

**Three integration hazards**

1. Gate both Sunken Works intake stairs. A second unguarded stair would allow a bypass. Preserve the existing return routes. Check the guard before applying any stair effects such as the lighthouse sequence bits.
2. The preview solves a complete dungeon in a modal room sequence at its first stair. For production, store puzzle success separately. Grant the Signal Bell, Heartseed or Orrery only at the final tile after the required victories and puzzles. A preview room clear alone must not unlock the regional captain.
3. Walking up to a cache is possible before defeating its opponent. Check the corresponding defeat bit when opening it, or physically gate the approach. Preserve the current inventory-success check before setting the chest bit. Verify the proposed row mapping on screen, especially Deckhand Ari (37,209) and chest 4 (18,215), which are far apart despite being on the same floor.

## What was tested

- Forward and reverse graph search from (78,76) with zero through seven prefix victories, conditional stand warps, and a separate check with the lighthouse shortcut enabled. Tile reachability assumes cardinal movement, walkable TSX properties, fixed trainer and NPC obstacles and immediately applied valid warps. A closed proposed stair is treated as blocked. Use equivalent behavior if the player can stand on the closed tile.
- The separate preview graph has 5,828 reachable and returnable positions using its frame list, resident obstacles and warp links with all doors open. The preview skips some production flag requirements. Its graph cannot establish story order.
- The preview's reset handler restores the starting state for all 30 room layouts after a simulated disruption. Back closes each of the 11 room sets at its approach. The existing verify.cjs harness solves and replays main routes, bonuses and roadside rooms, tests return locations, and checks three bonus entrances before and after their clears. The route audit calls that harness in a separate process.

## Remaining limits

The eight surface rooms have valid approach tiles but no corresponding entrance warps in the production map. The three major dungeon entrances currently warp without invoking the study's puzzle handlers. The nine guard checks and chest bindings above are proposals. These checks do not run cartridge physics, actual battle outcomes, VM save/load or camera framing. Exercise A on each face, deliberate losses, retry after leaving, a reload mid-dungeon, full bags and repeated interactions in engine before shipping.
