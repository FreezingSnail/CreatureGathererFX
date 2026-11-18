#!/usr/bin/env bash
# Fast fixtures for the gate report: complete, failed, missing, interrupted and
# mismatched-run cases, including fxdatatest.ino and named stack figures.
set -euo pipefail

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd -P)
cd "$ROOT"
base=build/suite-report-test
report=tools/suite-report.sh
rm -rf "$base"
mkdir -p "$base"

suite_list() {
    count=$1
    shift
    : >"$run/suites.txt"
    for name in "$@"; do
        printf 'tst/fxdatatest/%s.ino\n' "$name" >>"$run/suites.txt"
    done
    test "$(wc -l <"$run/suites.txt" | tr -d ' ')" -eq "$count"
}

marker_series() {
    for name in "$@"; do
        printf '=== %s ===\n' "$name"
        printf '%s PASSED=1 FAILED=0\n' "$name"
        printf 'P\n'
        printf '%s: PASS\n' "$name"
    done
}

run_report() {
    dir=$1
    out=$2
    "$report" "$dir" >"$out" 2>&1
}

expect_line() {
    file=$1
    pattern=$2
    grep -Fq -- "$pattern" "$file" || {
        echo "suite-report missing expected line: $pattern" >&2
        cat "$file" >&2
        exit 1
    }
}

expect_absent() {
    file=$1
    pattern=$2
    if grep -Fq -- "$pattern" "$file"; then
        echo "suite-report unexpectedly reported: $pattern" >&2
        cat "$file" >&2
        exit 1
    fi
}

# Complete run: 36 selected suites including fxdatatest, paired PASS status and
# RAM, plus the named save/menu/mode stack figures.
run=$base/complete
mkdir -p "$run"
names=fxdatatest
for i in $(seq -w 1 35); do names="$names test_case$i"; done
# shellcheck disable=SC2086
suite_list 36 $names
# shellcheck disable=SC2086
marker_series $names >"$run/check.log"
printf 'stack headroom=0x167 (359)\r\n' >>"$run/check.log"
printf 'menu chain headroom=0x10F (271)\r\n' >>"$run/check.log"
printf 'mode transition headroom=0x1B7 (439)\r\n' >>"$run/check.log"
printf 'player render headroom=492\r\n' >>"$run/check.log"
printf 'worst frame us=7252\r\n' >>"$run/check.log"
cat >"$run/run.env" <<'EOF'
RUN_ID=run-complete
STARTED_UTC=2026-11-17T00:00:00Z
ARDENS=/fixture/Ardens
FQBN=fixture:fx
AUDIO=0
BUILD_DIR=build
AVR_SHIPPING_CPP_FLAGS=-fixture-shipping-flags
AVR_FXTEST_CPP_FLAGS=-fixture-test-flags
FXDATA_BIN=dist/fxdata.bin
FXDATA_SHA256_INPUT=stale-input-hash
FXDATA_SHA256=abc123
SUITE_COUNT=36
CHECK_SECONDS=42
RAM_SECONDS=3
FINISHED_UTC=2026-11-17T00:00:45Z
STATUS=PASS
EOF
printf 'RUN_ID=run-complete\nSTATUS=PASS\nCOMMAND_EXIT=0\n' >"$run/check.log.status"
printf 'RAM_FLASH_BYTES=27520\nRAM_STATIC_BYTES=1782\nRAM_FREE_BYTES=778\n' >"$run/ram.log"
printf 'RUN_ID=run-complete\nSTATUS=PASS\nCOMMAND_EXIT=0\n' >"$run/ram.log.status"

run_report "$run" "$base/complete.out"
expect_line "$base/complete.out" 'run status: PASS'
expect_line "$base/complete.out" 'selected suites: 36'
expect_line "$base/complete.out" 'device PASS: 36'
expect_line "$base/complete.out" 'accounted: 36/36 selected suites'
expect_line "$base/complete.out" 'stack: save chain=359 B (0x167)'
expect_line "$base/complete.out" 'stack: menu chain=271 B (0x10F)'
expect_line "$base/complete.out" 'stack: mode transition=439 B (0x1B7)'
expect_line "$base/complete.out" 'stack: player render=492 B'
expect_line "$base/complete.out" 'frame: worst=7252 us'
expect_line "$base/complete.out" 'RAM_STATIC_BYTES=1782'
expect_line "$base/complete.out" 'sha256=abc123'
expect_absent "$base/complete.out" 'stale-input-hash'

# fxdatatest.ino specifically: the old report filtered it out because it does
# not match test_*.ino.
run=$base/fxdatatest-only
mkdir -p "$run"
suite_list 1 fxdatatest
marker_series fxdatatest >"$run/check.log"
printf 'RUN_ID=fx-only\nSTATUS=PASS\nCOMMAND_EXIT=0\n' >"$run/check.log.status"
printf 'RUN_ID=fx-only\n' >"$run/run.env"
printf 'STATUS=PASS\n' >>"$run/run.env"
run_report "$run" "$base/fxdatatest-only.out"
expect_line "$base/fxdatatest-only.out" 'selected suites: 1'
expect_line "$base/fxdatatest-only.out" 'device PASS: 1'
expect_line "$base/fxdatatest-only.out" 'accounted: 1/1 selected suites'

# Failed run: the FAIL is counted, the run is FAIL, and a RAM log from the same
# directory is not attributed.
run=$base/failed
mkdir -p "$run"
suite_list 2 test_alpha test_beta
marker_series test_alpha >"$run/check.log"
printf '=== test_beta ===\n' >>"$run/check.log"
printf 'test_beta: FAIL\n' >>"$run/check.log"
printf 'RUN_ID=run-fail\n' >"$run/run.env"
printf 'STATUS=FAIL\n' >>"$run/run.env"
printf 'RUN_ID=run-fail\nSTATUS=FAIL\nCOMMAND_EXIT=7\n' >"$run/check.log.status"
printf 'RAM_FLASH_BYTES=99999\nRAM_STATIC_BYTES=99999\nRAM_FREE_BYTES=99999\n' >"$run/ram.log"
printf 'RUN_ID=run-fail\nSTATUS=PASS\nCOMMAND_EXIT=0\n' >"$run/ram.log.status"
run_report "$run" "$base/failed.out"
expect_line "$base/failed.out" 'run status: FAIL'
expect_line "$base/failed.out" 'device FAIL: 1'
expect_line "$base/failed.out" 'shipping RAM: not reported'
expect_absent "$base/failed.out" 'RAM_STATIC_BYTES=99999'

# Missing selected suite: a green command status cannot hide a suite that never
# reported; the run is INCOMPLETE and RAM is withheld.
run=$base/missing
mkdir -p "$run"
suite_list 3 test_alpha test_beta test_gamma
marker_series test_alpha test_beta >"$run/check.log"
printf 'RUN_ID=run-missing\n' >"$run/run.env"
printf 'STATUS=PASS\n' >>"$run/run.env"
printf 'RUN_ID=run-missing\nSTATUS=PASS\nCOMMAND_EXIT=0\n' >"$run/check.log.status"
printf 'RAM_STATIC_BYTES=4242\n' >"$run/ram.log"
printf 'RUN_ID=run-missing\nSTATUS=PASS\nCOMMAND_EXIT=0\n' >"$run/ram.log.status"
run_report "$run" "$base/missing.out"
expect_line "$base/missing.out" 'run status: INCOMPLETE (missing results'
expect_line "$base/missing.out" 'device MISSING: 1'
expect_line "$base/missing.out" 'missing suites: test_gamma'
expect_line "$base/missing.out" 'shipping RAM: not reported (check run is not PASS)'
expect_absent "$base/missing.out" 'RAM_STATIC_BYTES=4242'

# Interrupted log: no completion status or sentinel.
run=$base/interrupted
mkdir -p "$run"
suite_list 2 test_alpha test_beta
marker_series test_alpha >"$run/check.log"
printf 'RUN_ID=run-interrupted\n' >"$run/run.env"
printf 'RAM_STATIC_BYTES=5252\n' >"$run/ram.log"
printf 'RUN_ID=run-interrupted\nSTATUS=PASS\nCOMMAND_EXIT=0\n' >"$run/ram.log.status"
run_report "$run" "$base/interrupted.out"
expect_line "$base/interrupted.out" 'run status: INCOMPLETE (no completion marker'
expect_line "$base/interrupted.out" 'device MISSING: 1'
expect_line "$base/interrupted.out" 'shipping RAM: not reported (check run is not PASS)'
expect_absent "$base/interrupted.out" 'RAM_STATIC_BYTES=5252'

# Mismatched run identity: a stale/other-run status must not complete or pair
# this run, even though every suite line and the RAM status look green.
run=$base/mismatched
mkdir -p "$run"
suite_list 2 test_alpha test_beta
marker_series test_alpha test_beta >"$run/check.log"
printf 'RUN_ID=run-current\n' >"$run/run.env"
printf 'STATUS=PASS\n' >>"$run/run.env"
printf 'RUN_ID=run-other\nSTATUS=PASS\nCOMMAND_EXIT=0\n' >"$run/check.log.status"
printf 'RAM_STATIC_BYTES=6363\n' >"$run/ram.log"
printf 'RUN_ID=run-current\nSTATUS=PASS\nCOMMAND_EXIT=0\n' >"$run/ram.log.status"
run_report "$run" "$base/mismatched.out"
expect_line "$base/mismatched.out" 'run status: INCOMPLETE (completion status belongs to run'
expect_line "$base/mismatched.out" 'shipping RAM: not reported (check run is not PASS)'
expect_absent "$base/mismatched.out" 'RAM_STATIC_BYTES=6363'

# Legacy complete log: 36 passes without run metadata stay countable, but the
# pairing is explicitly unverified rather than claimed as fresh evidence.
run=$base/legacy
mkdir -p "$run"
names=fxdatatest
for i in $(seq -w 1 35); do names="$names test_case$i"; done
# shellcheck disable=SC2086
suite_list 36 $names
# shellcheck disable=SC2086
marker_series $names >"$run/check.log"
printf 'RAM_STATIC_BYTES=7777\n' >"$run/ram.log"
run_report "$run" "$base/legacy.out"
expect_line "$base/legacy.out" 'run status: UNVERIFIED'
expect_line "$base/legacy.out" 'device PASS: 36'
expect_line "$base/legacy.out" 'shipping RAM (legacy sibling log; run pairing unverified):'
expect_line "$base/legacy.out" 'RAM_STATIC_BYTES=7777'

# Archived gate evidence (local checkout only; CI may not retain build/): the
# old suite report said 35, but the log contains 36 actual device passes.
archived=$ROOT/build/reports/rhs7/final-gate-nsv1/check.log
if test -f "$archived"; then
    "$report" "$archived" >"$base/archived.out" 2>&1
    expect_line "$base/archived.out" 'selected suites: 36'
    expect_line "$base/archived.out" 'device PASS: 36'
fi

echo 'suite report contract: PASS'
