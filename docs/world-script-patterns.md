# More reactions per story flag

These examples use the event syntax in `maps/world_map.json`. They are
placement sketches for the Orchard plan. Byte counts follow the current
wire format in `src/vm/ScriptVM.hpp`. Each includes a four-byte local record
header and one End byte. Reserve one more zero byte per chunk to end the list.
The 128-byte slot is already allocated on FX. Its unused space cannot move
to another 8×4 chunk.

## Make a victory visible in several places

Reuse the Signal Bell milestone set by Sunken Works. A sailor at home can
react to the rescue for 21 bytes and zero new flags.

```
on face;
if !flag_signal_bell say {My boy is out|in that fog.};
if flag_signal_bell say {He came home!|I heard the bell.};
```

A museum case can double as a clue before the same milestone and as a
record of the discovery afterward. This also takes 21 bytes.

```
on face;
if !flag_signal_bell say {A bell rope|lost below port.};
if flag_signal_bell say {Bell rope|Salt in each knot.};
```

For a shortcut, put the condition on the entrance and leave the exit
unconditional. Budget 20 bytes at the entrance and 8 for a simple return
warp. Replace the sample destination with a verified walkable landing
away from the return trigger. Test the route in both directions.

```
on stand;
if !flag_signal_bell say {No boat in fog.};
if flag_signal_bell warp 68 98;
```

## Let collectors remember more than one event

Check the most important milestone first. Each guard applies to one
instruction, so repeat it on the stop. A player who clears the captain
before ringing the bell still hears the rescue clue. This costs 35 bytes.

```
on face;
if flag_signal_bell say {We race the tide|again tomorrow.};
if flag_signal_bell stop;
if flag_shellstone_complete say {Beat the captain?|Try the bell.};
if flag_shellstone_complete stop;
say {Meet our captain|down by the bay.};
```

Use separate collector rows for actual rival battles. Check their existing
defeat state through the trainer authoring flow before allocating any
additional story flags.

## Spend a bit only when the player can make an independent choice

For a hidden object, set a new flag on inspection and have the museum read
that same flag. The find takes 25 bytes and the case takes 21. The order
matters because the VM observes writes immediately.

```
on face;
if flag_compass say {An empty box.};
if flag_compass stop;
say {A brass compass!};
set flag_compass;
```

For a one-time lure reward, keep the claim separate from discovery if the
player may return with a full bag. This 37-byte example assumes the giver
is already behind the progression gate. Reserve one claim bit.

```
on face;
if flag_net_paid say {The net holds!};
if flag_net_paid stop;
give_lure 13;
if !ok say {Make room first.};
if ok set flag_net_paid;
if ok say {Take a Pearl lure.};
```

## Placement checks

- Keep each line within 18 glyphs and a dispatch within six pages.
  The text bank accepts 1,024 pages. Each fresh page adds a 384-byte
  panel plus text data on FX.
- Prefer an existing milestone for a story exhibit. Use an independent
  bit only if the object can be missed after that milestone.
- Check the generated flag assignments before and after adding names.
  Preserve existing save meanings. The save reserves six story bytes.
- Count a new record against the chunk containing its trigger. Check both
  sides of a chunk boundary. The December 24 build has 242 occupied local
  slots, including two with over 110 record bytes.
- Run generation and the world script profile check after placement.
  Test before and after the milestone, repeat interactions, full bags,
  and save/reload.
