#!/bin/sh
# Validate the public Make command API without requiring hardware/tool installs.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd -P)
cd "$ROOT"

optin_ino_pattern='test_arenacatalog|test_arenademo|test_arenaview|test_readcounter_audio'
all_inos=$(printf '%s\n' tst/fxdatatest/*.ino)
all_ino_count=$(printf '%s\n' "$all_inos" | grep -c . || true)
default_inos=$(printf '%s\n' "$all_inos" | grep -vE "/($optin_ino_pattern)\.ino$" || true)
default_expected=$(printf '%s\n' "$default_inos" | grep -c . || true)
audio_optin_expected=0
if test -f tst/fxdatatest/test_readcounter_audio.ino; then audio_optin_expected=1; fi
silent_compile_expected=$((all_ino_count - audio_optin_expected))
audio_compile_expected=$all_ino_count

help=$(make --no-print-directory help)
for target in setup doctor gen gen-if-needed test testvm build ram run dev arena-demo check final-gate fxtest fxtest-headless fxtest-demo audio-smoke music-catalog-check fxtest-spike test-fxtest-ram test-avr-build-budget test-open-bay test-beta-area lure-world-preview; do
    printf '%s\n' "$help" | grep -Fq "  $target " || {
        printf 'missing help entry: %s\n' "$target" >&2
        exit 1
    }
done
if printf '%s\n' "$help" | grep -Fq 'test-music'; then
    printf 'help retains the retired test-music target\n' >&2
    exit 1
fi

case $help in
    *'/Users/'*|*'/home/'*)
        printf 'help exposes machine-specific path\n' >&2
        exit 1
        ;;
esac

# Exercise wrappers without compiling firmware or launching Ardens.
gate_dir="$ROOT/build/contract/gate"
true_bin=/usr/bin/true
mkdir -p "$gate_dir"

# Fake compiler/size tools capture the actual fxtest-build arguments instead of
# grepping shell branches from a make dry run.
probe_dir="$ROOT/build/contract/probes"
mkdir -p "$probe_dir"
fake_arduino="$probe_dir/arduino-cli"
cat >"$fake_arduino" <<'FAKE_ARDUINO'
#!/bin/sh
set -eu
log=${FAKE_ARDUINO_LOG:?}
printf 'CACHE=%s\n' "${ARDUINO_BUILD_CACHE_PATH:-}" >>"$log"
for arg in "$@"; do
    printf 'ARG=%s\n' "$arg" >>"$log"
done
prev=
for arg in "$@"; do
    case "$prev" in
        --output-dir) outdir=$arg ;;
        --build-path) buildpath=$arg ;;
    esac
    prev=$arg
done
[ -n "${outdir:-}" ] && [ -n "${buildpath:-}" ] || { echo 'fake arduino-cli missing output/build dir' >&2; exit 2; }
mkdir -p "$outdir" "$buildpath"
: >"$outdir/suite.ino.hex"
: >"$buildpath/suite.ino.elf"
FAKE_ARDUINO
chmod +x "$fake_arduino"
fake_size="$probe_dir/avr-size"
cat >"$fake_size" <<'FAKE_SIZE'
#!/bin/sh
[ "$#" -eq 2 ] && [ "$1" = -A ] || exit 2
printf '%s\n' 'fixture.elf:' 'section size addr' '.data 20 8388864' '.bss 80 8388884'
FAKE_SIZE
chmod +x "$fake_size"
probe_field() {
    sed -n "s/^ARG=$2=//p" "$1" | head -n 1
}
probe_fail() {
    printf 'fxtest-build probe failed (%s): %s\n' "$1" "$2" >&2
    exit 1
}
probe_suite() {
    label=$1
    suite=$2
    probe_log="$probe_dir/$label.log"
    : >"$probe_log"
    FAKE_ARDUINO_LOG="$probe_log" make --no-print-directory fxtest-build \
        ARDUINO_CLI="$fake_arduino" FQBN=fixture:fx BUILD_DIR=build/contract \
        FXTEST_BUILD_DIR="build/contract/fxtest-probe" AUDIO=0 \
        FXTEST_INOS="tst/fxdatatest/$suite.ino" AVR_SIZE="$fake_size" \
        >"$probe_dir/$label.make.log" 2>&1 || {
        cat "$probe_dir/$label.make.log" >&2
        probe_fail "$label" 'fxtest-build failed'
    }
    test "$(sed -n 's/^CACHE=//p' "$probe_log" | head -n 1)" = "build/contract/arduino-cache" \
        || probe_fail "$label" 'unexpected Arduino cache path'
    cpp=$(probe_field "$probe_log" compiler.cpp.extra_flags)
    c=$(probe_field "$probe_log" compiler.c.extra_flags)
    elf=$(probe_field "$probe_log" compiler.c.elf.extra_flags)
    test -n "$cpp" && test -n "$c" && test -n "$elf" \
        || probe_fail "$label" 'missing build-property arguments'
    printf '%s\n' "$elf" | grep -Fq -- '-fno-gcse' \
        || probe_fail "$label" 'link-only -fno-gcse missing from link flags'
    if printf '%s\n' "$cpp" | grep -Fq -- '-fno-gcse' || printf '%s\n' "$c" | grep -Fq -- '-fno-gcse'; then
        probe_fail "$label" '-fno-gcse leaked into compile flags'
    fi
}
GATE_CALL_LOG="$gate_dir/calls.log"
export GATE_CALL_LOG
fixture_make="$ROOT/tools/tests/fixtures/gate-make.sh"
: >"$GATE_CALL_LOG"
spike=$(make --no-print-directory fxtest-spike MAKE="$fixture_make" \
    FXTEST_SPIKE_INO=tst/fxdatatest/test_dialog.ino ARDENS=fixture-ardens)
grep -Fxq -- '--no-print-directory -j1 fxtest-headless FXTEST_INOS=tst/fxdatatest/test_dialog.ino tst/fxdatatest/test_stack.ino tst/fxdatatest/test_stack_arena.ino tst/fxdatatest/test_stack_shop.ino' "$GATE_CALL_LOG"
: >"$GATE_CALL_LOG"
make --no-print-directory fxtest-spike MAKE="$fixture_make" \
    FXTEST_SPIKE_INO=tst/fxdatatest/test_stack.ino ARDENS=fixture-ardens >/dev/null
grep -Fxq -- '--no-print-directory -j1 fxtest-headless FXTEST_INOS=tst/fxdatatest/test_stack.ino tst/fxdatatest/test_stack_arena.ino tst/fxdatatest/test_stack_shop.ino' "$GATE_CALL_LOG"
: >"$GATE_CALL_LOG"
make --no-print-directory fxtest-spike MAKE="$fixture_make" \
    FXTEST_SPIKE_INO=tst/fxdatatest/test_readcounter.ino ARDENS=fixture-ardens >/dev/null
grep -Fxq -- '--no-print-directory -j1 fxtest-headless FXTEST_INOS=tst/fxdatatest/test_readcounter.ino tst/fxdatatest/test_readcounter_battle.ino tst/fxdatatest/test_stack.ino tst/fxdatatest/test_stack_arena.ino tst/fxdatatest/test_stack_shop.ino' "$GATE_CALL_LOG"
: >"$GATE_CALL_LOG"
make --no-print-directory fxtest-spike MAKE="$fixture_make" \
    FXTEST_SPIKE_INO=tst/fxdatatest/test_readcounter.ino ARDENS=fixture-ardens AUDIO=1 >/dev/null
grep -Fxq -- '--no-print-directory -j1 fxtest-headless FXTEST_INOS=tst/fxdatatest/test_readcounter.ino tst/fxdatatest/test_readcounter_audio.ino tst/fxdatatest/test_readcounter_battle.ino tst/fxdatatest/test_stack.ino tst/fxdatatest/test_stack_arena.ino tst/fxdatatest/test_stack_shop.ino' "$GATE_CALL_LOG"
: >"$GATE_CALL_LOG"
make --no-print-directory fxtest-demo MAKE="$fixture_make" ARDENS=fixture-ardens >/dev/null
grep -Fxq -- '--no-print-directory -j1 fxtest-headless FXTEST_INOS=tst/fxdatatest/test_arenacatalog.ino tst/fxdatatest/test_arenademo.ino tst/fxdatatest/test_arenaview.ino' "$GATE_CALL_LOG"
: >"$GATE_CALL_LOG"
make --no-print-directory audio-smoke MAKE="$fixture_make" ARDENS=fixture-ardens >/dev/null
grep -Fxq -- '--no-print-directory -j1 fxtest-headless AUDIO=1 FXTEST_INOS=tst/fxdatatest/test_readcounter_audio.ino' "$GATE_CALL_LOG"
for arguments in '' 'FXTEST_SPIKE_INO=missing.ino' 'FXTEST_SPIKE_INO=tst/fxdatatest/test_dialog.ino'; do
    if make --no-print-directory fxtest-spike MAKE="$fixture_make" ARDENS= $arguments >"$gate_dir/error.log" 2>&1; then
        echo 'spike accepted missing suite or Ardens' >&2
        exit 1
    fi
done
for optin_target in fxtest-demo audio-smoke; do
    if make --no-print-directory "$optin_target" MAKE="$fixture_make" ARDENS= >"$gate_dir/error.log" 2>&1; then
        echo "$optin_target accepted missing Ardens" >&2
        exit 1
    fi
done
: >"$GATE_CALL_LOG"
make --no-print-directory fxtest-compile-all MAKE="$fixture_make" AUDIO=0 >/dev/null
compile_silent=$(sed -n 's/^.* FXTEST_INOS=//p' "$GATE_CALL_LOG")
for demo in test_arenacatalog test_arenademo test_arenaview; do
    printf '%s\n' "$compile_silent" | grep -Fq "tst/fxdatatest/$demo.ino" || {
        printf 'fxtest-compile-all omitted demo suite: %s\n' "$demo" >&2
        exit 1
    }
done
if printf '%s\n' "$compile_silent" | grep -Fq 'test_readcounter_audio'; then
    printf 'fxtest-compile-all compiled the silent audio stub\n' >&2
    exit 1
fi
test "$(printf '%s\n' "$compile_silent" | wc -w | tr -d ' ')" -eq "$silent_compile_expected"
: >"$GATE_CALL_LOG"
make --no-print-directory fxtest-compile-all MAKE="$fixture_make" AUDIO=1 >/dev/null
compile_audio=$(sed -n 's/^.* FXTEST_INOS=//p' "$GATE_CALL_LOG")
printf '%s\n' "$compile_audio" | grep -Fq 'tst/fxdatatest/test_readcounter_audio.ino'
test "$(printf '%s\n' "$compile_audio" | wc -w | tr -d ' ')" -eq "$audio_compile_expected"
if make --no-print-directory final-gate ARDENS= >"$gate_dir/error.log" 2>&1; then
    echo 'final gate accepted missing Ardens' >&2
    exit 1
fi
: >"$GATE_CALL_LOG"
sha_of() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | awk '{print $1}'
    else
        shasum -a 256 "$1" | awk '{print $1}'
    fi
}
gate_fxdata="$gate_dir/fxdata.bin"
printf 'stale-pre-check-image\n' >"$gate_fxdata"
stale_sha=$(sha_of "$gate_fxdata")
gate=$(make --no-print-directory -j4 final-gate MAKE="$fixture_make" \
    ARDENS=fixture-ardens FINAL_GATE_LOG_DIR="$gate_dir/logs" \
    FXDATA_BIN="$gate_fxdata" \
    FXTEST_INOS=tst/fxdatatest/test_dialog.ino)
test "$(awk '{print $3}' "$GATE_CALL_LOG")" = "$(printf 'check\nram-report')"
if grep -Eq '(^| )ram( |$)' "$GATE_CALL_LOG"; then
    echo 'final gate invoked the building ram target a second time' >&2
    exit 1
fi
success_run=$(ls -dt "$gate_dir"/logs/*/ | head -n 1)
grep -Fxq 'AUDIO=1' "$success_run/run.env"
if make --no-print-directory final-gate AUDIO=0 ARDENS=fixture-ardens MAKE="$fixture_make" >"$gate_dir/silent.log" 2>&1; then
    echo "silent final gate accepted" >&2
    exit 1
fi
grep -Fq 'FX requires AUDIO=1' "$gate_dir/silent.log"
run_id=$(sed -n 's/^RUN_ID=//p' "$success_run/run.env" | head -n 1)
test -n "$run_id"
default_count=$((default_expected + 1))
grep -Fxq tst/fxdatatest/test_readcounter_audio.ino "$success_run/suites.txt"
test "$(sed -n 's/^SUITE_COUNT=//p' "$success_run/run.env" | head -n 1)" -eq "$default_count"
test "$(wc -l <"$success_run/suites.txt" | tr -d ' ')" -eq "$default_count"
for suite in $default_inos; do
    head -n 1 "$GATE_CALL_LOG" | grep -Fq "$suite" || {
        echo "final gate omitted default suite: $suite" >&2
        exit 1
    }
done
for suite in $all_inos; do
    case "$suite" in
        *"/test_arenacatalog.ino"|*"/test_arenademo.ino"|*"/test_arenaview.ino"|*"/test_readcounter_audio.ino")
            if head -n 1 "$GATE_CALL_LOG" | grep -Fq "$suite"; then
                echo "final gate selected opt-in suite by default: $suite" >&2
                exit 1
            fi
            ;;
    esac
done
test "$(sed -n 's/^RUN_ID=//p' "$success_run/check.log.status" | head -n 1)" = "$run_id"
test "$(sed -n 's/^STATUS=//p' "$success_run/check.log.status" | head -n 1)" = PASS
test "$(sed -n 's/^RUN_ID=//p' "$success_run/ram.log.status" | head -n 1)" = "$run_id"
test "$(sed -n 's/^STATUS=//p' "$success_run/ram.log.status" | head -n 1)" = PASS
grep -Fq "RUN_ID=$run_id" "$success_run/run.env"
test "$(sha_of "$gate_fxdata")" = "$(sed -n 's/^FXDATA_SHA256=//p' "$success_run/run.env" | tail -n 1)"
test "$(sed -n 's/^FXDATA_SHA256=//p' "$success_run/run.env" | tail -n 1)" != "$stale_sha"
grep -Fq 'FXDATA_SHA256_INPUT=' "$success_run/run.env"
printf '%s\n' "$gate" | grep -Fq 'Total Passed: 123'
printf '%s\n' "$gate" | grep -Fq 'RAM_FREE_BYTES=2360'
if printf '%s\n' "$gate" | grep -Fq 'fixture full diagnostics'; then
    echo 'gate leaked full success log into summary' >&2
    exit 1
fi
grep -Fq 'fixture full diagnostics' "$success_run/check.log"
for stage in check ram-report; do
    : >"$GATE_CALL_LOG"
    if GATE_FAIL_STAGE="$stage" make --no-print-directory final-gate MAKE="$fixture_make" \
        ARDENS=fixture-ardens FINAL_GATE_LOG_DIR="$gate_dir/logs" \
        FXDATA_BIN="$gate_fxdata" >"$gate_dir/error.log" 2>&1; then
        echo 'final gate swallowed failure' >&2
        exit 1
    fi
    grep -Fq 'fixture failure detail' "$gate_dir/error.log"
    grep -Fq 'FAIL (exit 7)' "$gate_dir/error.log"
    if [ "$stage" = check ]; then
        test "$(wc -l <"$GATE_CALL_LOG" | tr -d ' ')" -eq 1
    else
        test "$(wc -l <"$GATE_CALL_LOG" | tr -d ' ')" -eq 2
    fi
done

# Arena target phases are sequential, keep flags/budget/output isolated, and
# stop before building if generation fails.
: >"$GATE_CALL_LOG"
mkdir -p "$ROOT/build/arena-contract"
: >"$ROOT/build/arena-contract/fxdata-data.bin"
: >"$ROOT/build/arena-contract/fxdata-save.bin"
make --no-print-directory arena-demo MAKE="$fixture_make" \
    ARENA_DEMO_BUILD_DIR=build/arena-contract \
    FXDATA_DATA_BIN=build/arena-contract/fxdata-data.bin \
    FXDATA_SAVE_BIN=build/arena-contract/fxdata-save.bin \
    ARDENS="$true_bin" \
    AVR_SHIPPING_CPP_FLAGS='-mrelax -DCGFX_SHIPPING_NO_USB -DLOCAL_EXTRA' >/dev/null
test "$(sed -n '1s/.* //p' "$GATE_CALL_LOG")" = gen-if-needed
test "$(wc -l <"$GATE_CALL_LOG" | tr -d ' ')" -eq 2
sed -n '2p' "$GATE_CALL_LOG" | grep -Fq 'ram BUILD_DIR='
grep -Fq 'BUILD_DIR=build/arena-contract' "$GATE_CALL_LOG"
grep -Fq 'AVR_SHIPPING_CPP_FLAGS=-mrelax -DCGFX_SHIPPING_NO_USB -DLOCAL_EXTRA -DCGFX_ARENA_DEMO' "$GATE_CALL_LOG"
grep -Fq 'AVR_FLASH_BUDGET=29184' "$GATE_CALL_LOG"
: >"$GATE_CALL_LOG"
if GATE_FAIL_STAGE=gen make --no-print-directory arena-demo MAKE="$fixture_make" \
    ARENA_DEMO_BUILD_DIR=build/arena-contract ARDENS="$true_bin" \
    FXDATA_DATA_BIN=build/arena-contract/fxdata-data.bin \
    FXDATA_SAVE_BIN=build/arena-contract/fxdata-save.bin >"$gate_dir/error.log" 2>&1; then
    echo 'arena-demo swallowed generation failure' >&2
    exit 1
fi
test "$(wc -l <"$GATE_CALL_LOG" | tr -d ' ')" -eq 1
grep -Fq 'fixture failure detail' "$gate_dir/error.log"
: >"$GATE_CALL_LOG"
if GATE_FAIL_STAGE=ram make --no-print-directory arena-demo MAKE="$fixture_make" \
    ARENA_DEMO_BUILD_DIR=build/arena-contract ARDENS="$true_bin" \
    FXDATA_DATA_BIN=build/arena-contract/fxdata-data.bin \
    FXDATA_SAVE_BIN=build/arena-contract/fxdata-save.bin >"$gate_dir/error.log" 2>&1; then
    echo 'arena-demo swallowed RAM/build failure' >&2
    exit 1
fi
test "$(wc -l <"$GATE_CALL_LOG" | tr -d ' ')" -eq 2
grep -Fq 'fixture failure detail' "$gate_dir/error.log"

arena_dry=$(make --no-print-directory -n arena-demo BUILD_DIR=build/ignored \
    ARENA_DEMO_BUILD_DIR=build/arena-contract ARDENS="$true_bin" MAKE="$fixture_make")
printf '%s\n' "$arena_dry" | grep -Fq -- '-j1 gen-if-needed'
printf '%s\n' "$arena_dry" | grep -Fq 'ram BUILD_DIR="build/arena-contract"'
printf '%s\n' "$arena_dry" | grep -Fq 'AVR_FLASH_BUDGET="29184"'
printf '%s\n' "$arena_dry" | grep -Fq 'file="build/arena-contract/CreatureGathererFX.ino.elf"'
printf '%s\n' "$arena_dry" | grep -Fq 'save="build/arena-contract/isolated/fxdata-save.bin"'
printf '%s\n' "$arena_dry" | grep -Fq -- '-DCGFX_ARENA_DEMO'
if printf '%s\n' "$arena_dry" | grep -Fq -- '-DCGFX_ARENA_SHIPPING'; then
    printf 'arena-demo retains the shipping arena define\n' >&2
    exit 1
fi

lure_dry=$(make --no-print-directory -n lure-demo BUILD_DIR=build/ignored \
    LURE_DEMO_BUILD_DIR=build/lure-contract ARDENS="$true_bin" MAKE="$fixture_make")
printf '%s\n' "$lure_dry" | grep -Fq -- '-j1 gen-if-needed'

if make --no-print-directory -n test-music BUILD_DIR=build/contract >"$gate_dir/error.log" 2>&1; then
    printf 'retired test-music target still exists\n' >&2
    exit 1
fi
music=$(make --no-print-directory -B -n music-catalog-check BUILD_DIR=build/contract)
printf '%s\n' "$music" | grep -Fq 'tst/audio/music_catalog_test.cpp'
printf '%s\n' "$music" | grep -Fq '"build/contract/tests/music" .'
printf '%s\n' "$music" | grep -Fq 'tools/convert-music.c'
printf '%s\n' "$music" | grep -Fq 'data/music/source/$theme.bin'
if printf '%s\n' "$music" | grep -Eq 'playback_test|noise_reset_test|convert-music_test|music-playback|music-noise'; then
    printf 'music-catalog-check retains retired music regression tests\n' >&2
    exit 1
fi
gen_music=$(make --no-print-directory -B -n gen BUILD_DIR=build/contract DIST_DIR=dist/contract)
printf '%s\n' "$gen_music" | grep -Fq 'tools/convert-music.c'
printf '%s\n' "$gen_music" | grep -Fq 'data/music/source/$theme.bin'
if printf '%s\n' "$gen_music" | grep -Eq 'playback_test|noise_reset_test|convert-music_test|music-playback|music-noise'; then
    printf 'gen retains retired music regression tests\n' >&2
    exit 1
fi
grep -Eq '^check:.* music-catalog-check ' Makefile || {
    printf 'default check does not run music-catalog-check directly\n' >&2
    exit 1
}
build=$(make --no-print-directory -n build AUDIO=0 \
    ARDUINO_CLI=fixture-arduino FQBN=fixture:fx BUILD_DIR=build/contract)
if printf '%s\n' "$build" | grep -Fq 'music_catalog_test.cpp'; then
    printf 'diagnostic AUDIO=0 build ran the music catalog validator\n' >&2
    exit 1
fi
audio_build=$(make --no-print-directory -B -n build \
    ARDUINO_CLI=fixture-arduino FQBN=fixture:fx BUILD_DIR=build/contract)
printf '%s\n' "$audio_build" | grep -Fq 'tst/audio/music_catalog_test.cpp'
printf '%s\n' "$audio_build" | grep -Fq '"build/contract/tests/music" .'
printf '%s\n' "$audio_build" | grep -Fq 'tools/convert-music.c'
printf '%s\n' "$audio_build" | grep -Fq 'data/music/source/$theme.bin'
printf '%s\n' "$audio_build" | grep -Fq -- '--build-property "compiler.c.elf.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -fno-gcse -fipa-pta"'
printf '%s\n' "$audio_build" | grep -Fq -- '--build-property "compiler.c.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -DCGFX_AUDIO=1 -DATM_HAS_FX_COMPACT=1 -DATM_FX_COMPACT_LOOP=1 -DATM_FX_COMPACT_LOOP_STREAMING=1 -DATM_FX_COMPACT_RING=64 -fno-tree-dominator-opts -fno-tree-fre -fno-tree-scev-cprop -fno-partial-inlining -fno-tree-loop-im"'
printf '%s\n' "$audio_build" | grep -E 'compiler.cpp.extra_flags=.*-DCGFX_AUDIO=1' >/dev/null
if printf '%s\n' "$audio_build" | grep -Fq -- '-DCGFX_FAST_TYPE_WIN=1'; then
    printf 'default audio FX build unexpectedly enables FAST_TYPE_WIN\n' >&2
    exit 1
fi
audio_fxtest=$(make --no-print-directory -B -n fxtest-build AUDIO=1 \
    ARDUINO_CLI=fixture-arduino FQBN=fixture:fx BUILD_DIR=build/contract \
    FXTEST_INOS=tst/fxdatatest/test_dialog.ino)
printf '%s\n' "$audio_fxtest" | grep -Fq 'tst/audio/music_catalog_test.cpp'
printf '%s\n' "$audio_fxtest" | grep -Fq '"build/contract/tests/music" .'
printf '%s\n' "$build" | grep -Fq 'fixture-arduino compile --fqbn "fixture:fx"'
printf '%s\n' "$build" | grep -Fq 'ARDUINO_BUILD_CACHE_PATH="build/contract/arduino-cache" fixture-arduino compile'
printf '%s\n' "$build" | grep -Fq -- '--build-path "build/contract/arduino-build/fx"'
printf '%s\n' "$build" | grep -Fq -- '--output-dir "build/contract"'
if printf '%s\n' "$build" | grep -Fq -- '-DCGFX_COMPACT_WARP_VM'; then
    printf 'shipping build retains the retired compact-warp VM selector\n' >&2
    exit 1
fi
if printf '%s\n' "$build" | grep -Fq -- '-DCGFX_FULL_WORLD_VM'; then
    printf 'shipping build retains the retired full-world VM selector\n' >&2
    exit 1
fi
printf '%s\n' "$build" | grep -Fq -- '--build-property "compiler.cpp.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -DCGFX_SHIPPING_NO_USB -fno-inline-small-functions -fno-gcse -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_DUEL_BATTLE -DCGFX_ARENA_SHIPPING -DCGFX_VM_CART_PROFILE'
printf '%s\n' "$build" | grep -Fq -- '--build-property "compiler.c.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X "'
printf '%s\n' "$build" | grep -Fq -- '--build-property "compiler.c.elf.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -fno-gcse -fipa-pta"'
if printf '%s\n' "$build" | grep -Fq -- '-DCGFX_AUDIO=1'; then
    printf 'diagnostic AUDIO=0 build unexpectedly enables audio\n' >&2
    exit 1
fi
if printf '%s\n' "$build" | grep -Fq -- '-DCGFX_FAST_TYPE_WIN=1'; then
    printf 'diagnostic AUDIO=0 FX build unexpectedly enables FAST_TYPE_WIN\n' >&2
    exit 1
fi
printf '%s\n' "$build" | grep -Fq 'check-avr-build-budget.sh "$log" "29696" "2160" FX'
grep -Fq 'if (initVariant != nullptr)' CreatureGathererFX.ino
grep -Fq 'Arduboy2Core::exitToBootloader()' CreatureGathererFX.ino
if grep -REn 'CGFX_SHIPPING_NO_USB|ARDUBOY_NO_USB|int main\(' tst/fxdatatest --include='*.ino'; then
    printf 'shipping USB-free entry point leaked into FX serial suites\n' >&2
    exit 1
fi
grep -Fq 'fxTestSetup();' tst/fxdatatest/fxdatatest.ino
grep -Fq 'Serial.begin(9600)' tst/fxdatatest/harness/fx_globals.hpp

mini=$(make --no-print-directory -n mini \
    ARDUINO_CLI=fixture-arduino MINI_FQBN=fixture:mini BUILD_DIR=build/contract)
printf '%s\n' "$mini" | grep -Fq 'fixture-arduino compile --fqbn "fixture:mini"'
printf '%s\n' "$mini" | grep -Fq -- '--build-path "build/contract/arduino-build/mini"'
printf '%s\n' "$mini" | grep -Fq -- '--output-dir "build/contract"'
printf '%s\n' "$mini" | grep -Fq -- '--build-property "compiler.cpp.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -DCGFX_SHIPPING_NO_USB -fno-inline-small-functions -fno-gcse -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_DUEL_BATTLE -DCGFX_ARENA_SHIPPING'
printf '%s\n' "$mini" | grep -Fq -- '--build-property "compiler.cpp.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X -DCGFX_SHIPPING_NO_USB -fno-inline-small-functions -fno-gcse -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_DUEL_BATTLE -DCGFX_ARENA_SHIPPING -DCGFX_VM_CART_PROFILE "'
printf '%s\n' "$mini" | grep -Fq -- '--build-property "compiler.c.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X "'
printf '%s\n' "$mini" | grep -Fq -- '--build-property "compiler.c.elf.extra_flags=-mrelax -mcall-prologues -fno-move-loop-invariants -mstrict-X"'
if printf '%s\n' "$mini" | grep -Fq -- '-DCGFX_FAST_TYPE_WIN=1'; then
    printf 'Mini build unexpectedly enables FX-only FAST_TYPE_WIN\n' >&2
    exit 1
fi
if printf '%s\n' "$mini" | grep -o -- 'compiler.c.elf.extra_flags=[^"]*' | grep -Fq -- '-fno-gcse'; then
    printf 'Mini build retains the FX-only link flag\n' >&2
    exit 1
fi
fast_fx=$(make --no-print-directory -B -n ram FAST_TYPE_WIN=1 \
    ARDUINO_CLI=fixture-arduino FQBN=fixture:fx BUILD_DIR=build/contract)
printf '%s\n' "$fast_fx" | grep -Fq -- '-DCGFX_FAST_TYPE_WIN=1'
printf '%s\n' "$fast_fx" | grep -Fq 'fixture-arduino compile --fqbn "fixture:fx"'
# Capture actual fxtest-build arguments for a real default, duel and production
# suite through the fake compiler; profile branches cannot hide behind dry-run
# output. probe_suite also asserts the link-only -fno-gcse placement.
probe_suite default test_dialog
printf '%s\n' "$cpp" | grep -Fq -- '-DFX_READ_COUNTER' || probe_fail default 'missing -DFX_READ_COUNTER'
printf '%s\n' "$cpp" | grep -Fq -- '-DCGFX_DUEL_BATTLE' || probe_fail default 'missing -DCGFX_DUEL_BATTLE'
for flag in -DCGFX_SHIPPING_NO_USB -DCGFX_BATTLE_NO_FACTS -DCGFX_BATTLE_COMPACT_RESULT -DCGFX_ARENA_SHIPPING -DCGFX_AUDIO=1; do
    if printf '%s\n' "$cpp" | grep -Fq -- "$flag"; then
        probe_fail default "unexpected $flag"
    fi
done
test -f build/contract/fxtest-probe/test_dialog/output/test_dialog.ino.elf \
    || probe_fail default 'missing compiled ELF output'

probe_suite duel test_beta_area
printf '%s\n' "$cpp" | grep -Fq -- '-DFX_READ_COUNTER' || probe_fail duel 'missing -DFX_READ_COUNTER'
printf '%s\n' "$cpp" | grep -Fq -- '-DCGFX_BATTLE_NO_FACTS' || probe_fail duel 'missing -DCGFX_BATTLE_NO_FACTS'
printf '%s\n' "$cpp" | grep -Fq -- '-DCGFX_BATTLE_COMPACT_RESULT' || probe_fail duel 'missing -DCGFX_BATTLE_COMPACT_RESULT'
printf '%s\n' "$cpp" | grep -Fq -- '-DCGFX_DUEL_BATTLE' || probe_fail duel 'missing -DCGFX_DUEL_BATTLE'
for flag in -DCGFX_SHIPPING_NO_USB -DCGFX_ARENA_SHIPPING -DCGFX_AUDIO=1; do
    if printf '%s\n' "$cpp" | grep -Fq -- "$flag"; then
        probe_fail duel "unexpected $flag"
    fi
done

probe_suite prod test_two_area_prod
printf '%s\n' "$cpp" | grep -Fq -- '-DCGFX_BATTLE_NO_FACTS' || probe_fail prod 'missing -DCGFX_BATTLE_NO_FACTS'
printf '%s\n' "$cpp" | grep -Fq -- '-DCGFX_BATTLE_COMPACT_RESULT' || probe_fail prod 'missing -DCGFX_BATTLE_COMPACT_RESULT'
printf '%s\n' "$cpp" | grep -Fq -- '-DCGFX_DUEL_BATTLE' || probe_fail prod 'missing -DCGFX_DUEL_BATTLE'
printf '%s\n' "$cpp" | grep -Fq -- '-DCGFX_ARENA_SHIPPING' || probe_fail prod 'missing -DCGFX_ARENA_SHIPPING'
for flag in -DFX_READ_COUNTER -DCGFX_SHIPPING_NO_USB -DCGFX_AUDIO=1; do
    if printf '%s\n' "$cpp" | grep -Fq -- "$flag"; then
        probe_fail prod "unexpected $flag"
    fi
done

# Arena shipping and demo defines are mutually exclusive at compile time.
for define in -DCGFX_ARENA_SHIPPING -DCGFX_ARENA_DEMO; do
    printf '#include "src/engine/arena/ArenaTypes.hpp"\n' | ${CXX:-c++} -std=c++17 -I. -x c++ "$define" -fsyntax-only - || {
        printf 'arena define rejected alone: %s\n' "$define" >&2
        exit 1
    }
done
if printf '#include "src/engine/arena/ArenaTypes.hpp"\n' | ${CXX:-c++} -std=c++17 -I. -x c++ -DCGFX_ARENA_SHIPPING -DCGFX_ARENA_DEMO -fsyntax-only - >/dev/null 2>&1; then
    printf 'arena shipping and demo defines compiled together\n' >&2
    exit 1
fi
printf '%s\n' "$mini" | grep -Fq 'check-avr-build-budget.sh "$log" "29696" "2160" Mini'

override=$(make --no-print-directory -n build \
    ARDUINO_CLI=fixture-arduino FQBN=fixture:fx BUILD_DIR=build/contract \
    AVR_SHIPPING_BUILD_PROPERTIES='--build-property compiler.cpp.extra_flags=-DLOCAL')
printf '%s\n' "$override" | grep -Fq -- '--build-property compiler.cpp.extra_flags=-DLOCAL'
if printf '%s\n' "$override" | grep -Fq -- 'CGFX_SHIPPING_NO_USB'; then
    printf 'AVR_SHIPPING_BUILD_PROPERTIES override was ignored\n' >&2
    exit 1
fi

device_override_log="$probe_dir/override.log"
: >"$device_override_log"
FAKE_ARDUINO_LOG="$device_override_log" make --no-print-directory fxtest-build \
    ARDUINO_CLI="$fake_arduino" BUILD_DIR=build/contract \
    FXTEST_BUILD_DIR="build/contract/fxtest-probe" AUDIO=0 \
    FXTEST_INOS=tst/fxdatatest/test_dialog.ino AVR_SIZE="$fake_size" \
    AVR_FXTEST_BUILD_PROPERTIES='--build-property compiler.cpp.extra_flags=-DLOCAL' \
    >"$probe_dir/override.make.log" 2>&1 || {
    cat "$probe_dir/override.make.log" >&2
    probe_fail override 'fxtest-build failed'
}
grep -Fxq -- 'ARG=compiler.cpp.extra_flags=-DLOCAL' "$device_override_log" \
    || probe_fail override 'build property override was ignored'
if grep -Fq -- 'CGFX_SHIPPING_NO_USB' "$device_override_log"; then
    probe_fail override 'shipping USB-free flags leaked into FX device-test builds'
fi

ram=$(make --no-print-directory -n ram \
    ARDUINO_CLI=fixture-arduino BUILD_DIR=build/contract \
    AVR_SIZE=fixture-size AVR_NM=fixture-nm)
printf '%s\n' "$ram" | grep -Fq 'fixture-arduino compile --fqbn'
printf '%s\n' "$ram" | grep -Fq 'elf="build/contract/CreatureGathererFX.ino.elf"'
printf '%s\n' "$ram" | grep -Fq 'fixture-size" --format=avr --mcu=atmega32u4'
printf '%s\n' "$ram" | grep -Fq 'fixture-nm" --print-size --size-sort --radix=d'
for key in RAM_ELF RAM_FLASH_BYTES RAM_FLASH_LIMIT RAM_STATIC_BYTES RAM_STATIC_LIMIT RAM_FREE_BYTES; do
    printf '%s\n' "$ram" | grep -Fq "$key=" || {
        printf 'ram target missing machine-readable key: %s\n' "$key" >&2
        exit 1
    }
done
printf '%s\n' "$ram" | grep -Fq 'RAM_TOP_SYMBOLS_BEGIN'
printf '%s\n' "$ram" | grep -Fq 'address size type name'
printf '%s\n' "$ram" | grep -Fq 'RAM_TOP_SYMBOLS_END'
if printf '%s\n' "$ram" | grep -Fq '7.3.0-atmel3.6.1-arduino7'; then
    printf 'ram target pins an AVR-GCC toolchain version\n' >&2
    exit 1
fi

fxtest=$(make --no-print-directory -n fxtest-build \
    ARDUINO_CLI=fixture-arduino FQBN=fixture:fx BUILD_DIR=build/contract)
printf '%s\n' "$fxtest" | grep -Fq 'stage="build/contract/fxtest/'
printf '%s\n' "$fxtest" | grep -Fq -- '--fqbn "fixture:fx"'
printf '%s\n' "$fxtest" | grep -Fq -- '--build-path "$stage/build"'
printf '%s\n' "$fxtest" | grep -Fq 'ARDUINO_BUILD_CACHE_PATH="build/contract/arduino-cache" fixture-arduino compile'
printf '%s\n' "$fxtest" | grep -Fq 'check-fxtest-ram.sh "$outdir/$ino.ino.elf"'
grep -Fxq 'FXTEST_DEFAULT_INOS = $(filter-out $(FXTEST_OPT_IN_INOS),$(FXTEST_ALL_INOS))' Makefile
grep -Fxq 'FXTEST_AUDIO_SMOKE_INOS = tst/fxdatatest/test_readcounter_audio.ino' Makefile

grep -Fxq 'fxtest: fxtest-headless' Makefile

# dev = gen, then the interactive Ardens run, sequenced through a sub-make.
grep -Fxq 'dev: gen' Makefile
dev=$(make --no-print-directory -n dev \
    ARDENS=fixture-ardens ARDUINO_CLI=fixture-arduino BUILD_DIR=build/contract)
printf '%s\n' "$dev" | grep -Fq './tools/resolve-cgfx-tools.sh .'
printf '%s\n' "$dev" | grep -Fq '"$tool" --project cgfx-project.json'
printf '%s\n' "$dev" | grep -Fq 'fixture-arduino compile'
printf '%s\n' "$dev" | grep -Fq 'file="build/contract/CreatureGathererFX.ino.elf"'
printf '%s\n' "$dev" | grep -Fq 'save="dist/fxdata-save.bin"'
grep -Fxq 'FXTEST_INOS ?= $(FXTEST_DEFAULT_INOS)' Makefile
grep -Fxq 'fxtest-headless:' Makefile
grep -Fq 'strings "$(ARDENS)" | grep -Fxq captureserial' Makefile

headless_run=$(make --no-print-directory -n fxtest-run \
    ARDENS=fixture-ardens FXDATA_BIN=dist/fixture-fxdata.bin \
    BUILD_DIR=build/contract)
printf '%s\n' "$headless_run" | grep -Fq 'fixture-ardens captureserial=$ms fxport=d1 display=ssd1306'
printf '%s\n' "$headless_run" | grep -Fq 'cp -f "dist/fixture-fxdata.bin" "$stage/fxdata.bin"'
printf '%s\n' "$headless_run" | grep -Fq 'file=$stage/fxdata.bin'
printf '%s\n' "$headless_run" | grep -Fq "grep -qx 'F'"
printf '%s\n' "$headless_run" | grep -Fq "grep -qx 'P'"
if printf '%s\n' "$headless_run" | grep -Eq '(^|[;&|[:space:]])open([[:space:];]|$)'; then
    printf 'fxtest runner launches graphical Ardens\n' >&2
    exit 1
fi

host=$(make --no-print-directory -n test BUILD_DIR=build/contract)
gen=$(make --no-print-directory -n gen BUILD_DIR=build/contract DIST_DIR=dist/contract)
printf '%s\n' "$gen" | grep -Fq 'world-script-profile-check'
if printf '%s\n' "$gen" | grep -Fq 'python3 '; then
    printf 'gen retains Python dependency\n' >&2
    exit 1
fi

# Open Bay content validation is native: no Node/npm in gen, test-open-bay or
# its test-beta-area alias. Optional gallery/preview export stays separate.
open_bay=$(make --no-print-directory -n test-open-bay BUILD_DIR=build/contract DIST_DIR=dist/contract)
printf '%s\n' "$open_bay" | grep -Fq '"$tool" world --project cgfx-project.json --authoring data/world-authoring.json validate'
open_bay_alias=$(make --no-print-directory -n test-beta-area BUILD_DIR=build/contract DIST_DIR=dist/contract)
printf '%s\n' "$open_bay_alias" | grep -Fq '"$tool" world --project cgfx-project.json --authoring data/world-authoring.json validate'
for surface in gen open_bay open_bay_alias; do
    case $surface in
        gen) text=$gen ;;
        open_bay) text=$open_bay ;;
        open_bay_alias) text=$open_bay_alias ;;
    esac
    if printf '%s\n' "$text" | grep -Eq '(^|[^A-Za-z0-9_-])(node|npm)([^A-Za-z0-9_-]|$)'; then
        printf '%s retains a Node/npm dependency\n' "$surface" >&2
        exit 1
    fi
done
preview=$(make --no-print-directory -n lure-world-preview)
printf '%s\n' "$preview" | grep -Fq 'node tools/export-lure-world-spike.mjs'

pack=$(make --no-print-directory -n pack BUILD_DIR=build/contract DIST_DIR=dist/contract)
printf '%s\n' "$pack" | grep -Fq '"$tool" --project "$stage/cgfx-project.json"'
printf '%s\n' "$pack" | grep -Fq -- '--pack --layout "$stage/fxlayout.toml"'
for excluded in .git .beads .codex .battle-carve-spike build dist .cache harness/workspaces; do
    printf '%s\n' "$pack" | grep -Fq -- "--exclude='./$excluded'"
done
printf '%s\n' "$pack" | grep -Fq "trap 'rm -rf \"\$stage\"' 0"
printf '%s\n' "$pack" | grep -Fq '"dist/contract/fxdata.bin"'
if printf '%s\n' "$pack" | grep -Fq 'fxdata-build.py fxdata/fxdata.txt'; then
    printf 'pack retains direct legacy Python generation\n' >&2
    exit 1
fi
sh tools/tests/pack-stage-contract.sh
printf '%s\n' "$host" | grep -Fq -- '-o "build/contract/tests/host"'
if printf '%s\n' "$host" | grep -Fq -- '-I/src'; then
    printf 'host build retains machine-root include path\n' >&2
    exit 1
fi

if grep -Eq 'test_battle_(facts|compact)|profile=(facts|compact)|MUSIC_PLAYBACK_BIN|MUSIC_NOISE_TEST_BIN|^test-music:|convert-music_test' Makefile; then
    printf 'Makefile retains retired test or music rules\n' >&2
    exit 1
fi

printf '%s\n' 'make contract: PASS'
