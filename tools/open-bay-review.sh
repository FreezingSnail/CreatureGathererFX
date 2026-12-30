#!/usr/bin/env bash
# Portable launcher for the Open Bay review package. Copy beside game.elf,
# data.bin, blank.bin, checkpoints/, and build.sha256 as play.sh.
set -euo pipefail

root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
cd "$root"

die() { printf 'error: %s\n' "$*" >&2; exit 1; }

usage() {
    cat <<'EOF'
Usage: ./play.sh [--fast] [--checkpoint <id>] [--check]
       ./play.sh --help

Launch the sound-enabled Open Bay review build in Ardens. The default uses
game.elf, data.bin, and blank.bin. --fast uses fast.elf with the same data.
--checkpoint <id> starts from checkpoints/<id>.bin with an isolated data tag;
checkpoint runs are disposable and do not update regular save guards/backups.
--check validates build.sha256 without opening Ardens. --fast may be combined
with --checkpoint or --check.

Set ARDENS to an absolute path to override the default Ardens executable.
EOF
}

fast=0
check=0
checkpoint=
while [ "$#" -gt 0 ]; do
    case "$1" in
        --fast) [ "$fast" -eq 0 ] || die '--fast was specified more than once'; fast=1; shift ;;
        --check) [ "$check" -eq 0 ] || die '--check was specified more than once'; check=1; shift ;;
        --checkpoint)
            [ "$#" -ge 2 ] || die '--checkpoint needs an id'
            [ -n "$2" ] || die '--checkpoint needs a non-empty id'
            [ -z "$checkpoint" ] || die '--checkpoint was specified more than once'
            checkpoint=$2; shift 2 ;;
        --help|-h) usage; exit 0 ;;
        *) die "unknown argument: $1 (use --help)" ;;
    esac
done

[ -f build.sha256 ] || die 'build.sha256 is missing'
if [ "$fast" -eq 1 ]; then
    elf=fast.elf
    mode=fast
    guard=cache-name-fast
else
    elf=game.elf
    mode=review
    guard=cache-name
fi

manifest_has() {
    awk -v path="$1" '$2 == path || $2 == "./" path { found=1 } END { exit !found }' build.sha256
}
for artifact in "$elf" data.bin blank.bin; do
    manifest_has "$artifact" || die "build.sha256 does not cover $artifact"
done

if [ -n "$checkpoint" ]; then
    case "$checkpoint" in
        ''|.|..|*[!A-Za-z0-9_.-]*) die "invalid checkpoint id: $checkpoint" ;;
    esac
    seed_source="checkpoints/$checkpoint.bin"
    [ -f "$seed_source" ] && [ -s "$seed_source" ] || die "checkpoint not found: $seed_source"
    manifest_has "$seed_source" || die "checkpoint is not covered by build.sha256: $seed_source"
    seed_size=$(wc -c <"$seed_source" | tr -d ' \t\r\n')
    [ "$seed_size" = 32768 ] || die "checkpoint has invalid size: $seed_source ($seed_size bytes, expected 32768)"
else
    seed_source=blank.bin
fi

shasum -a 256 -c build.sha256
if [ "$check" -eq 1 ]; then
    printf 'Hash check passed. Ardens was not launched.\n'
    exit 0
fi

[ -f "$elf" ] && [ -s "$elf" ] || die "missing build: $elf"
[ -f data.bin ] && [ -s data.bin ] || die 'missing build: data.bin'
[ -f "$seed_source" ] && [ -s "$seed_source" ] || die "missing save image: $seed_source"

ardens=${ARDENS:-"$HOME/code/arduboy/Ardens/build/Ardens.app/Contents/MacOS/Ardens"}
[ "${ardens#/}" != "$ardens" ] || die 'ARDENS must be an absolute path'
[ -x "$ardens" ] || die "Ardens executable not found or not executable: $ardens (set ARDENS=/absolute/path/to/Ardens)"

cache="$HOME/Library/Application Support/Ardens"
if [ -z "$checkpoint" ] && [ -f "$guard" ]; then
    old_name=$(cat "$guard")
    if [ ! -s "$cache/$old_name" ]; then
        die "Ardens save missing. Restore the latest ${mode} backup under the filename recorded in $guard before continuing."
    fi
fi

stamp="$(date +%Y%m%d-%H%M%S)-$$"
if [ "$fast" -eq 1 ]; then
    log="$stamp-fast.log"
    backup="$stamp-fast.save"
else
    log="$stamp.log"
    backup="$stamp.save"
fi

temporary=
isolated_save=$seed_source
isolated_data=data.bin
if [ -n "$checkpoint" ]; then
    data_bytes=$(wc -c <data.bin | tr -d ' \t\r\n')
    padding=$(( (256 - data_bytes % 256) % 256 ))
    tag="openbay-${stamp}-$$-$(od -An -N4 -tx1 /dev/urandom | tr -d ' \n')"
    tag_length=${#tag}
    rounded_bytes=$(( ((data_bytes + 255) / 256) * 256 ))
    tagged_bytes=$((data_bytes + tag_length))
    tagged_rounded=$(( ((tagged_bytes + 255) / 256) * 256 ))
    [ "$padding" -gt 0 ] && [ "$tag_length" -le "$padding" ] && \
        [ "$tagged_rounded" -eq "$rounded_bytes" ] || \
        die "insufficient remaining 256-byte page padding for unique checkpoint tag ($tag_length bytes needed, $padding available)"

    temporary=$(mktemp -d "${TMPDIR:-/tmp}/open-bay-review.XXXXXX") || die 'unable to create disposable checkpoint directory'
    cleanup() { [ -z "$temporary" ] || rm -rf "$temporary"; }
    trap cleanup EXIT HUP INT TERM
    isolated_data="$temporary/data.bin"
    isolated_save="$temporary/$checkpoint.bin"
    cp -f data.bin "$isolated_data"
    printf '%s' "$tag" >>"$isolated_data"
    cp -f "$seed_source" "$isolated_save"
    [ "$(wc -c <"$isolated_data" | tr -d ' \t\r\n')" = "$tagged_bytes" ] || die 'tagged data size check failed'
    head -c "$data_bytes" "$isolated_data" | cmp -s - data.bin || die 'tagged data prefix differs from data.bin'
    [ "$(tail -c "$tag_length" "$isolated_data")" = "$tag" ] || die 'tagged data suffix check failed'
    cmp -s "$isolated_save" "$seed_source" || die 'checkpoint copy differs from source'
    : >"$temporary/cache-before.txt"
    if [ -d "$cache" ]; then
        for existing_save in "$cache"/absim_*.save; do
            [ -f "$existing_save" ] || continue
            printf '%s\n' "${existing_save##*/}" >>"$temporary/cache-before.txt"
        done
    fi
fi

printf 'Open Bay · %s\n' "$mode"
if [ -n "$checkpoint" ]; then printf 'checkpoint: %s (isolated run)\n' "$checkpoint"; fi
printf 'log: %s/%s\n' "$root" "$log"

set +e
if [ -n "$checkpoint" ]; then
    data_argument=$isolated_data
    save_argument=$isolated_save
else
    data_argument="$root/data.bin"
    save_argument="$root/$seed_source"
fi
"$ardens" fxport=d1 display=ssd1306 file="$root/$elf" file="$data_argument" save="$save_argument" 2>&1 | tee "$log"
status=${PIPESTATUS[0]}
set -e
if [ -n "$checkpoint" ]; then
    # Only a Saved line names a file this invocation actually wrote. Never
    # infer ownership from cache-directory changes: another Ardens session may
    # be saving concurrently while this checkpoint is open.
    saved_path=$(sed -nE 's@^Saved (/.*/absim_[0-9a-f]+\.save)$@\1@p' "$log" | tail -1)
    case "$saved_path" in
        "$cache"/absim_*.save)
            saved_name=${saved_path##*/}
            protected_name=0
            [ ! -f cache-name ] || [ "$(cat cache-name)" != "$saved_name" ] || protected_name=1
            [ ! -f cache-name-fast ] || [ "$(cat cache-name-fast)" != "$saved_name" ] || protected_name=1
            if [ "$protected_name" -eq 0 ] &&
               ! grep -F -x -q "$saved_name" "$temporary/cache-before.txt" &&
               [ -f "$saved_path" ]; then
                rm -f "$saved_path"
                printf 'Removed disposable Ardens save %s\n' "$saved_name"
            fi
            ;;
    esac
fi
if [ "$status" -ne 0 ]; then
    die "Ardens exited with status $status; see $log"
fi

if [ -z "$checkpoint" ]; then
    name=$(sed -nE 's@^(Saved|Loaded) .*/(absim_[0-9a-f]+\.save).*@\2@p' "$log" | tail -1)
    if [ -n "$name" ] && [ -s "$cache/$name" ]; then
        cp -p "$cache/$name" "$backup"
        printf '%s\n' "$name" >"$guard"
        printf 'Review backup saved in %s/%s\n' "$root" "$backup"
    else
        printf 'No Ardens save confirmed. Keep this log and verify SAVE before playing further.\n'
    fi
else
    printf 'Checkpoint scratch files were temporary and have been removed.\n'
fi
