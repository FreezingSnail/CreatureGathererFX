# Creature Gatherer music streams

The original 11 themes came from ATMlib2FX revision `c3d5e7c`. The Overworld
score is now retained in the local score folder; its original export matched
the tracked C1 stream byte for byte before this revision. Eight later themes
come from the [local scores](../../examples/music_authoring/README.md), exported
with ATMlib2FX revision `8074e8b`. The C1 streams are tracked so the
regular game build needs no external music tools. To re-export one song, run
the following from the game root with a scratch output directory.

```sh
theme=dewcap_grove
lib=$HOME/code/arduboy/ATMlib2FX
python3.12 "$lib/tools/atm-music" build "$PWD/examples/music_authoring/$theme/song.json" \
  --backend fx --ring 64 --streaming-loops --out "$PWD/build/music-export/$theme" --json
```

Verify the streaming loop and copy `stream.bin` into
`data/music/source/<theme>.bin`. Run `make music-convert`, update the D2
sizes in the catalog and device table, then run `make gen` and
`make music-catalog-check`. Keep the layout, theme list and enum in sync.
The provisional Reliquary Steps stream is packaged for audition only.

The original `0xC1` streaming-loop score streams (`--ring 64
--streaming-loops`) are retained verbatim under `data/music/source/` as
build inputs. `data/music/*.bin` are generated `0xD2`
register-write streams produced by `tools/convert-music.c`; they are ignored
generated outputs and are recreated deterministically by `make gen` (or
`make music-convert`) before packing. The converter refuses a non-`0xC1`
input, so an already-converted stream is never converted twice.

Each generated stream is a `0xD2` streaming-loop compact stream:

- byte 0: `0xD2`
- bytes 1..3: little-endian `loop_start_rel` (record boundary; upper byte 0)
- records: `<total length, even 2..64> <gap 0..0x7F> (offset, value)*`
- `0x00`: final END byte, outside the ring; the foreground refill wraps to
  `loop_start_rel` without putting END in the ring.

Offsets `0..15` address the flat `osc_params_array` bytes (mod, vol,
phase_increment low/high per channel); offset `0xFF` writes a non-zero tempo.
Authored C1 loop records carry the documented bitmap bits 4..7 restart mask
(all 11 source loop-start records use `0xF0`); the local compact player has no
active-channel gate, so conversion uses the low-nibble command groups.
Offline conversion resolves note-table indexes, volume/modulation shadows and
repeated commands. Because the real AVR mixer mutates the channel-3 noise phase
bytes between ticks, every noise phase reset writes both bytes explicitly,
high offset 15 before low offset 14, even when unchanged. Other unchanged
register bytes use last-value compression on the initial linear pass only;
tempo writes are emitted whenever a C1 record carries SET_TEMPO, even when
unchanged. The converter checks the emitted stream against the authored C1
state through the first loop wrap and rejects a loop whose entry depends on an
elided write or a preceding-iteration shadow.

The streams are packaged verbatim as raw FX data entries (see `fxlayout.toml`) and addressed by the generated `music_*` symbols in
`src/fxdata.h`. `MusicCatalog.hpp` and `catalog.tsv` carry the device table and
host-test metadata.

## Source streams and hashes

The tables below describe the current snapshot and are informational, not
enforced by tests.

| theme | source C1 file | source bytes | source sha256 |
| --- | --- | ---: | --- |
| overworld | `data/music/source/overworld.bin` | 9554 | `b00176d33186e91276be2001af5fa384c9530d988216b3bd15c37e98bf41c999` |
| combat | `data/music/source/combat.bin` | 5772 | `b5cf74f5c0e45f6920dcb638310d1f60626fa69c8105feae60809decea83b804` |
| victory | `data/music/source/victory.bin` | 1338 | `80c2f598ba07510a88ccaa683d3f735537597a8064731921b04c86df21719587` |
| defeat | `data/music/source/defeat.bin` | 674 | `28322d6237c0c0510969fa60f12d9ecc2472ab94dea37f92c3d384679323b2ee` |
| opening | `data/music/source/opening.bin` | 7208 | `a1b520059a97a8071330db4851f9d0035432807545701bbe8ce404485c0a7f9f` |
| village | `data/music/source/village.bin` | 1660 | `4ce6bd04bbd6e25d4e2e9938a3581b8297122db80a280cd1af437892e35fe636` |
| forest | `data/music/source/forest.bin` | 6204 | `6dd4e6c9a906c8491fcabf3df2025fd57be45b6f8c9da897b581c3aab5f7bb3a` |
| coast | `data/music/source/coast.bin` | 2964 | `32c31d931fa90016fede0675fc2c671c563fbb757001309c72812c92113f3390` |
| marsh | `data/music/source/marsh.bin` | 1452 | `834ecf302a17f40861ebf41433dd8774a4c26a6d7712fafd0413ee237f5e0b76` |
| ruins | `data/music/source/ruins.bin` | 7056 | `7843fb9adc8850d44523141fe130c3cf3ecd524270095fb6896184d1c1189a15` |
| exploration | `data/music/source/exploration.bin` | 1928 | `199f137cbc75c86484431f3e881cccbb014fba7e07c44595ca8b6db135c66a2a` |
| shellstone_bay | `data/music/source/shellstone_bay.bin` | 11134 | `34392c3fd294040a15357cb41ef2f3ace19b5b6847ce6db2114aac5f89b071b1` |
| huskfield_village | `data/music/source/huskfield_village.bin` | 6608 | `c4508cff6d846125809828250833a6e5ec514a31f8971d5a060f64a0046112ee` |
| dewcap_grove | `data/music/source/dewcap_grove.bin` | 6172 | `6721fed0a4d76ca9d9690bfdb891994de964abe52e188cdc3aa03d6e61e298cd` |
| market_city | `data/music/source/market_city.bin` | 11354 | `0481763d657516bdd8528503e62702f00956ac897c95723b8e18f32ec1404f21` |
| crystal_cavern | `data/music/source/crystal_cavern.bin` | 5026 | `e3b22726fcc1b8f5c7bf2c9b1509f3fc3390ae86a702d57ccac665cec0151485` |
| fossil_grotto | `data/music/source/fossil_grotto.bin` | 8330 | `6703aa24e4cbbc7f205257875df16b76943c660bf8d249d4c5dd8cd315a053a8` |
| feint_and_pounce | `data/music/source/feint_and_pounce.bin` | 14188 | `689631d2f6bbc19fd3e0725f779f2a5872759a078bc267b46a6d42a2528dcd20` |
| reliquary_steps | `data/music/source/reliquary_steps.bin` | 9392 | `2c94ecb1088a5ad1550eaed319540609d84b5e298246caf6c61a4aca7ce08afc` |

Total source payload: 111,906 B.

| theme | generated D2 file | bytes | sha256 |
| --- | --- | ---: | --- |
| overworld | `data/music/overworld.bin` | 7871 | `139af03f0d58b769d0d38009a573b0f1c1098ea806e07548cc2740cddbe705d1` |
| combat | `data/music/combat.bin` | 4811 | `cc1fd5b854f570c02fbc974c557752e59d8ed868523b76734e43343268ea4ff8` |
| victory | `data/music/victory.bin` | 1083 | `b7159ad5b0c1010b56a1f0eb1194132a7da3566e608f6b80d778a3467d41f9c1` |
| defeat | `data/music/defeat.bin` | 551 | `8ea1b302e32eb86b7145017d2bb062f4c7b9858f6418c70dd5502f29ada2ed30` |
| opening | `data/music/opening.bin` | 5929 | `ddf71916147730c3ea8bc4bf707ae44437441facc5e028011d527fca1f2b2cca` |
| village | `data/music/village.bin` | 1305 | `8ac8ee085577733f6aa8bc391436e3133a75c293ff8eb1b8b37094b708069596` |
| forest | `data/music/forest.bin` | 4783 | `3519834c4e2e9877917aa2a5ec0ad37e3d325c075a64b1f8441548e9b1189fb6` |
| coast | `data/music/coast.bin` | 2417 | `422286bc68ce199e2249888a97767977f68524913ac727996a12fabbb5b429f3` |
| marsh | `data/music/marsh.bin` | 1147 | `e1739fc6b067b3504d1b2be01b9bf7818426a9baa91274ee6e5673cb253d2614` |
| ruins | `data/music/ruins.bin` | 5703 | `f447aa45db513afbb8afee21b386760bfdea2de6bd495c975d4005776121421e` |
| exploration | `data/music/exploration.bin` | 1531 | `d2935ec6c800bb234c29d20363dfb012b2375f3a7d66a58afeab3e4be0ff916c` |
| shellstone_bay | `data/music/shellstone_bay.bin` | 8963 | `7eb47b48406b31cd3e0b3251ab8adcedb3ec9a7b8dbb2ebcf3e3d0fe3c4ac025` |
| huskfield_village | `data/music/huskfield_village.bin` | 5193 | `9a937a24301cbe992b27dd40e3c7f7112d1c8572553b27efae6d5e935cf7c827` |
| dewcap_grove | `data/music/dewcap_grove.bin` | 4759 | `8d01cf1d25967d1013b456503729edc5d2f15771ab30dbab61f357d55622e632` |
| market_city | `data/music/market_city.bin` | 9747 | `d48284a413e2cde7197e547c20caf3bb42f28431bf4b68ff8e2d4376c8a41ba8` |
| crystal_cavern | `data/music/crystal_cavern.bin` | 4003 | `7da8e786a5cc379a6973318a641100308ad5be2b2b4cf4034497d9ffa3abe721` |
| fossil_grotto | `data/music/fossil_grotto.bin` | 6561 | `4018d9f4ccca9b9f99f7ecab62fde6fc5e0b8f18c772b47b0369eb271f1921fa` |
| feint_and_pounce | `data/music/feint_and_pounce.bin` | 11783 | `41b71a8e368b1208cf4a664dc4923391e072d2b4f2e398874e8c7b1f2e146bda` |
| reliquary_steps | `data/music/reliquary_steps.bin` | 7623 | `4463da89e5cb771bd9e2e8b04ccebbb8a96b20e3811688da4760259d0b60c686` |

Total generated payload: 90,763 B. The authoritative
byte sizes are in `catalog.tsv` and mirrored by `src/audio/MusicCatalog.hpp`.

## Validation

Music is work in progress; no music regression tests pin song content, sizes,
trace hashes or old `0xC1` cartridges. `make music-catalog-check` converts the
current sources and runs `tst/audio/music_catalog_test.cpp`, a lightweight
current-content authoring validator. It validates each catalogued stream
against the compact player's D2 contract (`0xD2`, 4-byte header with 16-bit
end/loop representation, even records 2..64 bytes, single-byte gaps below
128, `0..15`/`0xFF` register pairs, valid volume/tempo ranges, adjacent noise
high-then-low pairs 15 then 14, non-zero loop-region gap and exact final END
at the loop boundary), checks delivered streams across refill/loop wraps, and
requires catalog rows, physical files and `MusicCatalog.hpp` device-table
entries to agree in order and actual size (and `music_*` symbols to be
published in append-only order). The validator reads catalog and physical
sizes directly rather than maintaining an extra hardcoded song/size list, and
does not require whitespace-specific table formatting.

The final gate runs `make audio-smoke` with sound enabled in Ardens. This
exercises the decoder, area changes, real save and reload, direct battle exit,
defeat warp and both result timers. For a full loop of every newly routed
track, use `make audio-smoke AUDIO_SOAK=1` with `ARDENS` set. The initial
linear stream includes the lead-in and a complete loop copy. The longer test
observes the offset rewind and continues for 100 more display frames.
Physical speaker quality requires hardware listening.
