#!/usr/bin/env bash
# Terminal front end. Keep validation, save isolation and launch in one place.
set -euo pipefail
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
launcher="$root/playtest.command"

case "${1:-}" in
    -h|--help|help)
        printf '%s\n' 'Usage: ./playtest.sh [--dry-run]' \
            '       ./playtest.sh <checkpoint-id> [--dry-run]' \
            '       ./playtest.sh list | show <checkpoint-id>'
        exit 0 ;;
    list|show|launch) exec "$launcher" "$@" ;;
    ''|--dry-run) ;;
    *) exec "$launcher" launch "$@" ;;
esac

rows=$("$launcher" list)
printf '\nOpen Bay  /  Playtest checkpoints\n\n'
ids=()
while IFS='|' read -r id region label rest; do
    id=${id% }
    ids+=("$id")
    printf '  %2d  %-26s %s\n' "${#ids[@]}" "${label# }" "$id"
done <<<"$rows"

while true; do
    printf '\nCheckpoint number or ID (q to quit) > '
    read -r choice || exit 0
    case "$choice" in q|Q|quit|'') exit 0 ;; esac
    for index in "${!ids[@]}"; do
        if [[ "$choice" == "$((index + 1))" || "$choice" == "${ids[index]}" ]]; then
            printf '\n'
            exec "$launcher" launch "${ids[index]}" "$@"
        fi
    done
    printf 'Choose 1 to %d or enter a listed ID.\n' "${#ids[@]}"
done
