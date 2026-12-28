# Open Bay sound-on control reproduction (CreatureGathererFX-fsgc.1)

December 28, 2026 · Status: ready-for-review (producer closes after review)

## Verdict

The current working tree reproduces the playtest program **byte-for-byte**.
Zero drift from the review control: 29,674 B program flash, 1,947 B static
SRAM, 22 B flash free of 29,696 B. This is the pinned baseline for the
Open Bay wave; children .2-.7 and later beads measure against it.

## Identity

| Item | Value |
|---|---|
| HEAD both sides | `818536119954a13dc597e768b061e51242e3748e` (`../Open-Bay-Review/revision.txt`) |
| Review `cache-name` | `absim_152fae2d4a956f95.save` |
| `game.elf` SHA-256 | `183760e58289635410ff2ac6f324463e51e4ff9892bb7fd62e2d4fb79dbdb947` (257,328 B) — identical current vs review |
| `game.hex` SHA-256 | `425aa33f31013959bf925c4cb5c1fe3ef73729488ddfa3a4393af63116b09454` (83,476 B) — `cmp` identical |
| Review `data.bin` SHA-256 | `d6885a225d7a06a6fecbbdf9b9ca232186d7d0368714e9a806b5f28d88693853` (2,659,958 B) |
| Current `dist/fxdata.bin` | 2,692,864 B, SHA-256 `af143ebdbfa795cbcd96aca62cf52c4bab6f928bb3defd2f83dea7a35fb8c539`; first 2,659,926 B `cmp`-match the review `data.bin` prefix. Full-file equality is **not** claimed (tails/sizes differ; `make ram` does not repack). Program identity is proven by ELF/HEX, the stronger evidence. |
| Compiler | avr-gcc 7.3.0 (7.3.0-atmel3.6.1-arduino7), arduino-cli 1.2.0, cgfx-tools 0.3.0+g65d5e80c |
| Profile | sound-on shipping FX (AUDIO=1 default), `BUILD_DIR=build` reused |

Dirty-input delta vs `../Open-Bay-Review/revision.txt` (verified by sorted
path-set diff, current minus review; nothing in the review list is absent
now): genuine additions only are modified `README.md` and
`tools/playtest-saves.cpp`, plus untracked `docs/assets/guidebook/`,
`docs/planning/2026-12-28-open-bay-budget.md`, this file
(`docs/planning/2026-12-28-open-bay-control.md`), `docs/save-editor.md`,
`tools/save-core/`, and `tools/save-editor/`. `Makefile` and `.cargo/` are
already recorded in `revision.txt` and are not additions. No shipping `src/`
file differs from the review status list — consistent with the
byte-identical ELF. Nothing under `../Open-Bay-Review/` was written.

## Counts (host profile decoder, reused)

- `make world-script-profile-check`: **2060 slots (2048 local + 12 global),
  184 flags, 11 field sources, event profile valid**.
- SAVE_VERSION = **14** (`src/save/SaveFile.hpp`); saved flag capacity
  192 bits / 24 B.
- Text bank: first LE word of `fxdata/generated/text.bin` = **1022** pages
  (36 B/page fixed stride; cap 1024 in profile decoder and Tools builder).
- Live command use over all 2060 slots (existing decoder inventory,
  `build/studies/8631/inventory.log`, revalidated this run by the passing
  profile check): zero uses of **Picker, PickerRegular, IfStation,
  ClearLure, Heals, Move** (bead .2 candidates), and also zero of **Plant,
  Harvest, IfStage**. Live paths to keep: PickerStarter (2), Station (14),
  Heal (13), Xp (1), plus Say/SetFlag/ClearFlag/Stop/Warp/Train/GiveLure/
  Field/Shop/Arena/If*/GrantCompanion as inventoried there.
- Fixture-only coverage is distinct from live use: the profile decoder and
  VM suites exercise opcodes (e.g. Move/PickerRegular in `tst/script_tests/`)
  that no live slot emits. Absence above means *no live slot*, not *no test*.

## Stack baseline (painted, test_stack profile — not shipping ELF)

`make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_stack.ino` (also runs
arena/shop companions): all PASS (10+2+1).

| Chain | Painted headroom |
|---|---:|
| mode transition | 335 B (`stack low=2583`, base 2248/top 2738) |
| station | 388 B |
| growth / menu | 428 B |
| arena | 581 B |
| shop | 763 B |

Repeatable control for motion/battles/audio: these suites plus the passing
`music catalog: 178 passed` inside `make ram`. Limits: stack numbers are
from the test_stack sketch profile (26,538 B flash / 1,992 B static), not
the shipping ELF; no per-path shipping-ELF painted stack was taken, and no
motion/battle/audio device run beyond these suites was performed here.

## Commands run

```
../Open-Bay-Review/play.sh --check     # OK x4 (hex, blank, data, elf)
make ram                                # 29674 flash / 1947 static, exit 0
make world-script-profile-check         # 2060 slots, 184 flags, valid
make fxtest-spike FXTEST_SPIKE_INO=tst/fxdatatest/test_stack.ino ARDENS=... # PASS
```

Logs: `build/studies/fsgc1/{play-check,ram,world-script-profile,stack}.log`.
Disk at start: 16 GiB free, `build/` 7.2 GiB — over the 5 GiB default build
budget; the larger budget is user-authorised for this wave and recorded here
and in the bead report. No cleanup performed (evidence retained; lane reused
a single `BUILD_DIR=build`, which the stack spike subsequently reused — the
shipping ELF hash above was captured from `make ram` before that).

## Unknowns

- Why current `dist/fxdata.bin` is 32,906 B longer than review `data.bin`
  beyond the matching 2,659,926 B prefix (pack tail/padding; not investigated
  — ELF/HEX identity makes it non-blocking for .2+).
- Shipping-ELF painted stack on exercised menu/swap paths (test_stack is the
  available proxy; .2 handlers removal should re-run it).

## Verified integrated control (CreatureGathererFX-fsgc.5)

December 28, 2026 · Status: ready-for-review (no code change; verification only)

Commits integrated: .1 `c6e6a82` 29,674/1,947 → .2 `89530d3` (−100) →
.3 `4fab9da` (−26/−23 static) → .4 `db82af5` (−104/+5 static) = **29,444 flash / 1,929 static**.

Fresh sound-on `make ram` (BUILD_DIR=build, AUDIO=1 default, music catalog
178 passed) on the current working tree — including pre-existing dirty hunks
(quest flags 169–183 in `src/flags/*`, `GiveLure` random draw in
`src/vm/ScriptVM.cpp`, regenerated `src/fxdata.h`; none added by .5) —
measures exactly the expected integrated numbers:

| Measure | Value |
|---|---:|
| Program flash | **29,444 / 29,696 B** (≤29,546 acceptance ✓) |
| Static SRAM | **1,929 / 2,160 B** project limit (≤2,160 ✓); 631 B below 2,560 physical |
| Flash free | **252 B** = **102 B above the 150 B reserve** |
| Static free (project limit) | 231 B |
| ELF SHA-256 | `3dbb341a0244f6b571e7b19346efab7437f774c1fb87a4099a4c3f15a8539193` (255,784 B) |
| HEX SHA-256 | `756e2f7872cc0f466ddccfc91ea51204719cd3266cd1dabf8b4b4dbfbf0311bd` (82,834 B) |
| FX data SHA-256 | `af143ebdbfa795cbcd96aca62cf52c4bab6f928bb3defd2f83dea7a35fb8c539` (`dist/fxdata.bin`, 2,692,864 B — unchanged since .1; `make ram` does not repack) |
| Profile | sound-on shipping FX, arduino-cli 1.2.0, cgfx-tools 0.3.0+g65d5e80c, BUILD_DIR=build |

No placeholder FX ranges: .2–.4 shipped no generated-data changes, and the
cart hash above is byte-identical to the .1 reproduction. Scripted walks
kept: `Move` handler preserved by .2's shipping profile (only Picker,
PickerRegular, IfStation, ClearLure, Heals omitted; profile check rejects
any live use of an omitted command).

Checks run on this tree (logs `build/studies/fsgc5/`):

- `make test` PASS 6,117/0; `make testvm` PASS 13,745/0
- `make world-script-profile-check`: 2060 slots, 184 flags, valid
- `make test-open-bay` PASS (static routes: start→box/rest/boss reachable)
- Device (Ardens headless, captureserial verified): test_save 529/0,
  test_save_flags 74/0, test_save_cuts 10,709/0, test_journal_boot 288/0,
  test_fossil_journey 28/0, test_scripts 104/0
- `make audio-smoke` PASS: test_readcounter_audio 379/0, ticks=107
  serviced=100 underruns=0 error=0 (plus music catalog 178/0 inside `make ram`)
- Painted stack (test_stack + arena/shop companions, every spike):
  mode 353 B (low=2583), station 408 B, growth/menu 446 B, arena 599 B,
  shop 758 B — all improved vs .1 baseline except shop (−5 B); min headroom 353 B
- `../Open-Bay-Review/play.sh --check` OK ×4 both before and after (untouched)

Limits: stack numbers are the test_stack sketch profile, not the shipping
ELF; shipping-ELF painted stack on menu/swap paths remains unmeasured
(paths only shrank in .2–.4). SAVE_VERSION stays 14, on-disk layout
unchanged by .3. No physical-hardware run; Ardens serial only. Disk:
16 GiB free, `build/` 7.2 GiB retained lane (user-authorised).
