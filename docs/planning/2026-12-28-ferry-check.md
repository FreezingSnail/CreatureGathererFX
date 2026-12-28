# Starter Town ferries

The west pier at (76,82) offers an early route to Shellstone once you beat the
Trail Captain. It lands by the lighthouse at (21,74). The eastern pier at
(83,80) is a shortcut back to Market City at (124,37) after its captain.

| Cleared captains | West pier | Eastern pier |
| --- | --- | --- |
| None | Win on the Trail | Clear Market City |
| Trail | (21,74), route home | Clear Market City |
| Through Shellstone | (21,74), route home | Clear Market City |
| Through Market | (21,74), route home | (124,37), route home |

The gates use `flag_beta_complete` and `flag_market_complete` respectively.
Shellstone completion leaves the west service open. Both services were
already gated in the authored scripts.

Run `make testvm` with the packed map and scripts. The Open Bay suite
executes each pier at all four stages and checks the blocking message or
warp destination. Its reverse walk from (78,76) follows incoming walkable
edges and active warps. Both destinations must belong to this set whenever
their ferry is available, so the player can get home without a reset.
