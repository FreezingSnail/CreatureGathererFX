#!/bin/sh
# Preserve complete gate diagnostics while printing only useful result lines.
# Writes a completion sentinel into the log and a run-identifying companion
# status file so a truncated/interrupted log is never mistaken for a pass and a
# RAM report cannot be paired with a different run.
set -eu
log=$1
shift
mkdir -p "$(dirname "$log")"
printf 'gate: running %s; log: %s\n' "$*" "$log"
status=0
if "$@" >"$log" 2>&1; then
    result=PASS
else
    status=$?
    result=FAIL
fi
printf '\nGATE_COMMAND_STATUS=%s\nGATE_COMMAND_EXIT=%s\n' "$result" "$status" >>"$log"
printf 'RUN_ID=%s\nSTATUS=%s\nCOMMAND_EXIT=%s\nFINISHED_UTC=%s\n' \
    "${RUN_ID:-unknown}" "$result" "$status" "$(date -u +%Y-%m-%dT%H:%M:%SZ)" \
    >"$log.status"
if [ "$status" -eq 0 ]; then
    awk '/Total Passed:|Total Failed:|: PASS$|PASSED=|stack headroom=|^RAM_(FLASH_BYTES|STATIC_BYTES|FREE_BYTES)=/ { print }' "$log"
    printf 'gate: PASS; log: %s\n' "$log"
else
    printf 'gate: FAIL (exit %s); last 80 lines of %s:\n' "$status" "$log" >&2
    tail -n 80 "$log" >&2
    exit "$status"
fi
