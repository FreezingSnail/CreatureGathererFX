#!/usr/bin/env bash
# Authoritative device-suite, run-identity, stack and resource summary.
# Usage: tools/suite-report.sh [run-dir | check.log]
# With no argument, use build/final-gate/latest or the newest gate check.log.
set -euo pipefail

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd -P)
arg=${1:-}
run_dir=
log=
if test -n "$arg" && test -d "$arg"; then
    run_dir=$arg
    log=$run_dir/check.log
elif test -n "$arg"; then
    log=$arg
    run_dir=$(dirname -- "$log")
else
    latest=$root/build/final-gate/latest
    if test -d "$latest" && test -f "$latest/check.log"; then
        run_dir=$latest
        log=$run_dir/check.log
    else
        log=$(ls -t "$root"/build/final-gate/*/check.log \
            "$root"/build/reports/rhs7/final-gate-*/check.log \
            "$root"/build/final-gate/check.log \
            "$root"/build/rhs7-lane/final-gate/check.log 2>/dev/null | head -n 1 || true)
        test -z "$log" || run_dir=$(dirname -- "$log")
    fi
fi

run_env=
if test -n "$run_dir" && test -f "$run_dir/run.env"; then
    run_env=$run_dir/run.env
fi

env_field() {
    test -n "$run_env" || return 0
    sed -n "s/^$1=//p" "$run_env" | head -n 1
}

status_field() {
    test -f "$2" || return 0
    sed -n "s/^$1=//p" "$2" | head -n 1
}

suite_files=$(find "$root/tst/fxdatatest" -maxdepth 1 -type f -name '*.ino' -print | wc -l | tr -d ' ')
printf 'device suite files: %s\n' "$suite_files"


if test -z "$log" || test ! -f "$log"; then
    printf 'gate log: none found; pass a run directory or check.log path, or run make final-gate\n'
    exit 0
fi

# Serial captures retain CR line endings; normalize once for all parsing.
parsed=$(mktemp "${TMPDIR:-/tmp}/cgfx-suite-report.XXXXXX")
trap 'rm -f "$parsed"' 0
tr -d '\r' <"$log" >"$parsed"

selected=
if test -n "$run_dir" && test -s "$run_dir/suites.txt"; then
    selected=$(sed '/^$/d' "$run_dir/suites.txt" | sed 's|.*/||; s|\.ino$||')
else
    selected=$(grep -E '^=== [A-Za-z0-9_]+ ===$' "$parsed" | sed 's/^=== //; s/ ===$//' || true)
    if test -z "$selected"; then
        selected=$(find "$root/tst/fxdatatest" -maxdepth 1 -type f -name '*.ino' -print \
            | sed 's|.*/||; s|\.ino$||' | sort)
    fi
fi
selected_count=$(printf '%s\n' "$selected" | grep -c . || true)
printf 'gate log: %s\n' "$log"
test -z "$run_dir" || printf 'run directory: %s\n' "$run_dir"
run_id=$(env_field RUN_ID)
test -z "$run_id" || printf 'run id: %s\n' "$run_id"
test -z "$run_dir" || test ! -f "$run_dir/commands.txt" || printf 'run commands: %s\n' "$run_dir/commands.txt"
printf 'selected suites: %s of %s available\n' "$selected_count" "$suite_files"

ram_log=
ram_present=0
ram_state=
ram_run=
if test -n "$run_dir" && test -f "$run_dir/ram.log"; then
    ram_log=$run_dir/ram.log
    ram_present=1
    ram_status_file=$ram_log.status
    if test -f "$ram_status_file"; then
        ram_state=$(status_field STATUS "$ram_status_file")
        ram_run=$(status_field RUN_ID "$ram_status_file")
    fi
fi

state=
reason=
status_file=$log.status
if test -f "$status_file"; then
    st_status=$(status_field STATUS "$status_file")
    st_run=$(status_field RUN_ID "$status_file")
    if test -n "$run_id" && test "$st_run" != "$run_id"; then
        state=INCOMPLETE
        reason="completion status belongs to run '$st_run', not '$run_id'"
    elif test "$st_status" = PASS; then
        state=PASS
    else
        state=FAIL
        reason="gate command exited $(status_field COMMAND_EXIT "$status_file")"
    fi
else
    sentinel=$(grep -E '^GATE_COMMAND_STATUS=' "$parsed" | tail -n 1 | cut -d= -f2 || true)
    if test "$sentinel" = PASS; then
        state=PASS
    elif test "$sentinel" = FAIL; then
        state=FAIL
        reason='gate command reported failure'
    elif test -n "$run_env"; then
        state=INCOMPLETE
        reason='no completion marker; log is interrupted or truncated'
    elif grep -qE '^=== [A-Za-z0-9_]+ ===$' "$parsed"; then
        state=UNVERIFIED
        reason='legacy log: no completion marker; all selected suites must report'
    else
        state=INCOMPLETE
        reason='no completion marker; log is interrupted or truncated'
    fi
fi

pass=0
fail=0
missing=0
missing_names=
failed_lines=
while IFS= read -r name; do
    test -n "$name" || continue
    if grep -qxF "$name: PASS" "$parsed"; then
        pass=$((pass + 1))
    elif grep -qE "^$name: FAIL" "$parsed"; then
        fail=$((fail + 1))
        failed_lines="$failed_lines$(grep -E "^$name: FAIL" "$parsed" | head -n 1)"$'\n'
    else
        missing=$((missing + 1))
        missing_names="$missing_names $name"
    fi
done <<EOF
$selected
EOF

if test "$fail" -ne 0 && test "$state" = PASS; then
    state=FAIL
    reason="$fail selected suite(s) reported FAIL"
fi
if test "$missing" -ne 0 && test "$state" = PASS; then
    state=INCOMPLETE
    reason="missing results for $missing selected suite(s)"
fi
if test -n "$run_env"; then
    final_status=$(env_field STATUS)
    if test "$final_status" = FAIL; then
        state=FAIL
        reason='run.env reports FAIL'
    elif test "$state" = PASS && test "$final_status" != PASS; then
        state=INCOMPLETE
        reason="run.env status '${final_status:-missing}' is not PASS"
    fi
fi
if test -n "$run_env" && test "$state" = PASS; then
    if test "$ram_present" -eq 0; then
        state=INCOMPLETE
        reason='RAM log is missing'
    elif test -z "$ram_state" || test "$ram_run" != "$run_id"; then
        state=INCOMPLETE
        reason='RAM log is missing, interrupted, or belongs to another run'
    elif test "$ram_state" = FAIL; then
        state=FAIL
        reason='RAM report failed'
    elif test "$ram_state" != PASS; then
        state=INCOMPLETE
        reason="RAM report status '${ram_state}' is not PASS"
    fi
fi

case "$state" in
    PASS) printf 'run status: PASS\n' ;;
    FAIL) printf 'run status: FAIL (%s)\n' "$reason" ;;
    INCOMPLETE) printf 'run status: INCOMPLETE (%s)\n' "$reason" ;;
    UNVERIFIED) printf 'run status: UNVERIFIED (%s)\n' "$reason" ;;
esac
printf 'device PASS: %s\n' "$pass"
printf 'device FAIL: %s\n' "$fail"
if test "$missing" -ne 0; then
    printf 'device MISSING: %s\n' "$missing"
    printf 'missing suites:%s\n' "$missing_names"
fi
printf 'accounted: %s/%s selected suites (PASS+FAIL+MISSING)\n' \
    "$((pass + fail + missing))" "$selected_count"
if test -n "$failed_lines"; then
    printf 'failures:\n%s' "$failed_lines"
fi

# Named painted-stack and frame figures. `stack headroom` is the save chain;
# other labels already name their path.
hex_headroom=$(grep -E '^[A-Za-z][A-Za-z0-9 ]* headroom=0x[0-9A-Fa-f]+ \([0-9]+\)$' "$parsed" || true)
while IFS= read -r line; do
    test -n "$line" || continue
    label=${line%% headroom=*}
    hex=${line#*headroom=}
    hex=${hex%% *}
    dec=${line##*\(}
    dec=${dec%)}
    test "$label" != "stack" || label="save chain"
    printf 'stack: %s=%s B (%s)\n' "$label" "$dec" "$hex"
done <<EOF
$hex_headroom
EOF
dec_headroom=$(grep -E '^[A-Za-z][A-Za-z0-9 ]* headroom=[0-9]+$' "$parsed" || true)
while IFS= read -r line; do
    test -n "$line" || continue
    label=${line%% headroom=*}
    dec=${line#*headroom=}
    printf 'stack: %s=%s B\n' "$label" "$dec"
done <<EOF
$dec_headroom
EOF
frame_lines=$(grep -E '^worst frame us=[0-9]+$' "$parsed" | sed 's/^worst frame us=/frame: worst=/' \
    | sed 's/$/ us/' | sort -u || true)
test -z "$frame_lines" || printf '%s\n' "$frame_lines"

if test "$ram_present" -eq 1; then
    if test -n "$run_id"; then
        if test "$state" != PASS; then
            if test "$ram_state" = FAIL; then
                printf 'shipping RAM: not reported (RAM report failed)\n'
            else
                printf 'shipping RAM: not reported (check run is not PASS)\n'
            fi
        elif test -z "$ram_state" || test "$ram_run" != "$run_id"; then
            printf 'shipping RAM: not reported (RAM log is missing or belongs to another run)\n'
        elif test "$ram_state" != PASS; then
            printf 'shipping RAM: not reported (RAM report failed)\n'
        else
            printf 'shipping RAM:\n'
            tr -d '\r' <"$ram_log" | grep -E '^(RAM_FLASH_BYTES|RAM_STATIC_BYTES|RAM_FREE_BYTES)=' || true
        fi
    else
        printf 'shipping RAM (legacy sibling log; run pairing unverified):\n'
        tr -d '\r' <"$ram_log" | grep -E '^(RAM_FLASH_BYTES|RAM_STATIC_BYTES|RAM_FREE_BYTES)=' || true
    fi
fi

if test -n "$run_env"; then
    started=$(env_field STARTED_UTC)
    fqbn=$(env_field FQBN)
    audio=$(env_field AUDIO)
    flags=$(env_field AVR_SHIPPING_CPP_FLAGS)
    image=$(env_field FXDATA_BIN)
    sha=$(env_field FXDATA_SHA256)
    input_sha=$(env_field FXDATA_SHA256_INPUT)
    test -n "$sha" || sha="unavailable (run did not finish; input ${input_sha:-unknown})"
    ardens=$(env_field ARDENS)
    check_seconds=$(env_field CHECK_SECONDS)
    ram_seconds=$(env_field RAM_SECONDS)
    test -z "$started" || printf 'run started: %s\n' "$started"
    test -z "$fqbn$audio" || printf 'run profile: FQBN=%s AUDIO=%s\n' "$fqbn" "$audio"
    test -z "$flags" || printf 'build flags: %s\n' "$flags"
    test -z "$image$sha" || printf 'packed image: %s sha256=%s\n' "$image" "$sha"
    test -z "$ardens" || printf 'ardens: %s\n' "$ardens"
    test -z "$check_seconds$ram_seconds" || printf 'elapsed: check=%ss ram=%ss\n' "$check_seconds" "$ram_seconds"
fi
