#!/usr/bin/env bash
# Local macOS picker and launcher for the generated CreatureGathererFX playtest
# checkpoints. Launch with no arguments for the osascript picker, or use:
#   playtest.command list
#   playtest.command show <id>
#   playtest.command launch <id> [--dry-run]
# See docs/playtest-saves.md. This script only reads the shared generated
# catalog, seeds and distribution inputs; launches use isolated scratch copies.
set -euo pipefail

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
root=$script_dir
python=/usr/bin/python3
catalog="$root/build/playtest-saves/catalog.json"

die() {
    printf 'error: %s\n' "$*" >&2
    exit 1
}

sha256_file() {
    if command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$1" | awk 'NR == 1 { print $1 }'
    elif command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | awk 'NR == 1 { print $1 }'
    else
        die "neither shasum nor sha256sum is available to verify files"
    fi
}

file_size() {
    wc -c <"$1" | tr -d ' \t\r\n'
}

usage() {
    cat <<'EOF'
Usage: playtest.command [command]

  (no arguments)             choose a checkpoint with the macOS list picker and launch it
  list                       list all checkpoints with id, region/category, label, party, coordinates and goal
  show <id>                  show checkpoint details (save path, goal, party, flags, inventory, coordinates)
  launch <id> [--dry-run]    run preflight and launch a checkpoint, or print the plan with --dry-run
  help, --help, -h           show this help

The catalog, seeds and build inputs are read from this repository; see docs/playtest-saves.md.
EOF
}

# Read-only catalog validation and extraction. The catalog stays the single shared
# build/playtest-saves/catalog.json; this helper never writes it.
catalog_python() {
    [ -x "$python" ] || die "Python 3 not found at $python (needed to read $catalog)"
    "$python" - "$catalog" "$@" <<'PY'
import json
import os
import re
import sys

catalog_path = sys.argv[1]
mode = sys.argv[2] if len(sys.argv) > 2 else "validate"
arg = sys.argv[3] if len(sys.argv) > 3 else None


def fail(reason):
    sys.stderr.write(
        "error: invalid playtest catalog (%s): %s (run: make playtest-saves)\n"
        % (catalog_path, reason)
    )
    sys.exit(1)


def is_int(value):
    return type(value) is int


def require_text(cp, cid, key):
    value = cp.get(key)
    if not isinstance(value, str) or not value:
        fail("%s: %s must be a non-empty string" % (cid, key))
    if any(ch in value for ch in "\t\n\r\0"):
        fail("%s: %s contains unsupported control characters" % (cid, key))
    return value


try:
    with open(catalog_path, "r", encoding="utf-8") as handle:
        raw = handle.read()
except FileNotFoundError:
    sys.stderr.write(
        "error: playtest catalog not found: %s (run: make playtest-saves)\n" % catalog_path
    )
    sys.exit(2)
except OSError as exc:
    fail("unreadable: %s" % exc)

try:
    catalog = json.loads(raw)
except ValueError as exc:
    fail("not valid JSON: %s" % exc)

if not isinstance(catalog, dict):
    fail("top-level value must be an object")
if catalog.get("format") != "cgfx-playtest-saves":
    fail("format must be cgfx-playtest-saves")
if not is_int(catalog.get("version")) or catalog.get("version") != 1:
    fail("version must be integer 1")
if not is_int(catalog.get("save_bytes")) or catalog.get("save_bytes") != 32768:
    fail("save_bytes must be 32768")

fxdata_bytes = catalog.get("fxdata_bytes")
if not is_int(fxdata_bytes) or fxdata_bytes <= 0:
    fail("fxdata_bytes must be a positive integer")
fxdata_sha = catalog.get("fxdata_sha256")
if not isinstance(fxdata_sha, str) or re.fullmatch(r"[0-9a-f]{64}", fxdata_sha) is None:
    fail("fxdata_sha256 must be 64 lowercase hex characters")

checkpoints = catalog.get("checkpoints")
if not isinstance(checkpoints, list) or not checkpoints:
    fail("checkpoints must be a non-empty array")
count = catalog.get("checkpoint_count")
if not is_int(count) or count != len(checkpoints):
    fail("checkpoint_count must equal the number of checkpoints")

seen = set()
for index, cp in enumerate(checkpoints):
    if not isinstance(cp, dict):
        fail("checkpoint %d must be an object" % index)
    cid = cp.get("id")
    if not isinstance(cid, str) or re.fullmatch(r"[A-Za-z0-9_.-]+", cid) is None:
        fail("checkpoint %d id must use letters, digits, underscore, dot or hyphen" % index)
    if cid in seen:
        fail("duplicate checkpoint id: %s" % cid)
    seen.add(cid)
    for key in ("label", "goal", "region", "category", "party"):
        require_text(cp, cid, key)
    if (
        not is_int(cp.get("x"))
        or not is_int(cp.get("y"))
        or cp.get("x") < 0
        or cp.get("x") > 255
        or cp.get("y") < 0
        or cp.get("y") > 255
    ):
        fail("%s: x and y must be integers 0..255" % cid)
    save = cp.get("save")
    if (
        not isinstance(save, str)
        or not save.endswith(".bin")
        or os.path.basename(save) != save
        or save == ".bin"
    ):
        fail("%s: save must be a plain .bin filename" % cid)
    save_sha = cp.get("save_sha256")
    if not isinstance(save_sha, str) or re.fullmatch(r"[0-9a-f]{64}", save_sha) is None:
        fail("%s: save_sha256 must be 64 lowercase hex characters" % cid)
    flags = cp.get("flags_hex")
    if not isinstance(flags, str) or re.fullmatch(r"[0-9a-fA-F]*", flags) is None or len(flags) % 2 != 0:
        fail("%s: flags_hex must be even-length hex" % cid)
    rows = cp.get("defeated_rows")
    if not isinstance(rows, list) or any(not is_int(row) or row < 0 or row > 127 for row in rows):
        fail("%s: defeated_rows must be an array of row ids 0..127" % cid)
    inventory = cp.get("inventory")
    if not isinstance(inventory, dict):
        fail("%s: inventory must be an object" % cid)
    if not is_int(inventory.get("coins")) or inventory.get("coins") < 0:
        fail("%s: inventory.coins must be a non-negative integer" % cid)
    for list_key in ("lures", "consumables"):
        entries = inventory.get(list_key)
        if not isinstance(entries, list):
            fail("%s: inventory.%s must be an array" % (cid, list_key))
        for entry in entries:
            if (
                not isinstance(entry, dict)
                or not is_int(entry.get("id"))
                or not is_int(entry.get("count"))
                or entry.get("id") < 0
                or entry.get("count") < 0
            ):
                fail("%s: inventory.%s entries need integer id and count" % (cid, list_key))
    stages = cp.get("plant_stages_hex")
    if not isinstance(stages, str) or re.fullmatch(r"[0-9a-fA-F]*", stages) is None or len(stages) % 2 != 0:
        fail("%s: plant_stages_hex must be even-length hex" % cid)


def find_checkpoint(cid):
    for cp in checkpoints:
        if cp["id"] == cid:
            return cp
    sys.stderr.write("error: unknown checkpoint id: %s\n" % json.dumps(cid))
    sys.stderr.write("valid ids: %s\n" % ", ".join(cp["id"] for cp in checkpoints))
    sys.exit(3)


if mode == "validate":
    sys.exit(0)

if mode == "meta":
    sys.stdout.write(
        "%d\t%s\t%d\t%d\n"
        % (fxdata_bytes, fxdata_sha, catalog["save_bytes"], len(checkpoints))
    )
    sys.exit(0)

if mode == "list":
    for cp in checkpoints:
        sys.stdout.write(
            "%s | %s/%s | %s | party: %s | coords: (%d,%d) | goal: %s\n"
            % (
                cp["id"],
                cp["region"],
                cp["category"],
                cp["label"],
                cp["party"],
                cp["x"],
                cp["y"],
                cp["goal"],
            )
        )
    sys.exit(0)

if mode == "show":
    cp = find_checkpoint(arg if arg is not None else "")
    save_path = os.path.normpath(
        os.path.join(os.path.dirname(os.path.abspath(catalog_path)), cp["save"])
    )
    inventory = cp["inventory"]
    lures = ", ".join(
        "%d x%d" % (entry["id"], entry["count"]) for entry in inventory["lures"]
    ) or "none"
    consumables = ", ".join(
        "%d x%d" % (entry["id"], entry["count"]) for entry in inventory["consumables"]
    ) or "none"
    rows = ", ".join(str(row) for row in cp["defeated_rows"]) or "none"
    sys.stdout.write("id: %s\n" % cp["id"])
    sys.stdout.write("label: %s\n" % cp["label"])
    sys.stdout.write("region: %s\n" % cp["region"])
    sys.stdout.write("category: %s\n" % cp["category"])
    sys.stdout.write("coordinates: (%d,%d)\n" % (cp["x"], cp["y"]))
    sys.stdout.write("party: %s\n" % cp["party"])
    sys.stdout.write("goal: %s\n" % cp["goal"])
    sys.stdout.write("save path: %s\n" % save_path)
    sys.stdout.write("save sha256: %s\n" % cp["save_sha256"])
    sys.stdout.write("flags hex: %s\n" % cp["flags_hex"])
    sys.stdout.write("defeated rows: %s\n" % rows)
    sys.stdout.write(
        "inventory: lures=[%s] consumables=[%s] coins=%d\n"
        % (lures, consumables, inventory["coins"])
    )
    sys.stdout.write("plant stages hex: %s\n" % cp["plant_stages_hex"])
    sys.exit(0)

if mode == "resolve":
    cp = find_checkpoint(arg if arg is not None else "")
    fields = [
        cp["id"],
        cp["label"],
        cp["region"],
        cp["category"],
        str(cp["x"]),
        str(cp["y"]),
        cp["party"],
        cp["goal"],
        cp["save"],
        cp["save_sha256"],
    ]
    sys.stdout.write("\t".join(fields) + "\n")
    sys.exit(0)

fail("unknown catalog helper mode: %s" % mode)
PY
}

launch_checkpoint() {
    id=$1
    mode=$2

    local meta cat_fxdata_bytes cat_fxdata_sha cat_save_bytes cat_count
    if ! meta=$(catalog_python meta); then
        exit 1
    fi
    IFS=$'\t' read -r cat_fxdata_bytes cat_fxdata_sha cat_save_bytes cat_count <<<"$meta"
    if [ -z "$cat_fxdata_bytes" ] || [ -z "$cat_fxdata_sha" ] ||
       [ -z "$cat_save_bytes" ] || [ -z "$cat_count" ]; then
        die "unable to read playtest catalog metadata: $catalog (run: make playtest-saves)"
    fi

    local resolved cp_id cp_label cp_region cp_category cp_x cp_y cp_party cp_goal
    local cp_save_name cp_save_sha
    if ! resolved=$(catalog_python resolve "$id"); then
        exit 1
    fi
    IFS=$'\t' read -r cp_id cp_label cp_region cp_category cp_x cp_y cp_party cp_goal \
        cp_save_name cp_save_sha <<<"$resolved"
    if [ "$cp_id" != "$id" ] || [ -z "$cp_save_name" ] || [ -z "$cp_save_sha" ]; then
        die "playtest catalog resolution mismatch for checkpoint '$id' (run: make playtest-saves)"
    fi

    local seed_src="$root/build/playtest-saves/$cp_save_name"
    [ -f "$seed_src" ] || die "checkpoint save missing for '$id': $seed_src (run: make playtest-saves)"
    local saved_size
    saved_size=$(file_size "$seed_src")
    if [ "$saved_size" != "32768" ]; then
        die "checkpoint save size mismatch for '$id': $seed_src is $saved_size bytes, expected 32768 (run: make playtest-saves)"
    fi
    local seed_sha
    seed_sha=$(sha256_file "$seed_src")
    if [ "$seed_sha" != "$cp_save_sha" ]; then
        die "checkpoint save SHA-256 mismatch for '$id': $seed_src (catalog ${cp_save_sha}, file ${seed_sha}; run: make playtest-saves)"
    fi

    local hex="$root/build/CreatureGathererFX.ino.hex"
    local elf="$root/build/CreatureGathererFX.ino.elf"
    local dist_data="$root/dist/fxdata-data.bin"
    local dist_save="$root/dist/fxdata-save.bin"
    local fxdata_h="$root/src/fxdata.h"

    [ -f "$hex" ] && [ -s "$hex" ] || die "sketch hex missing: $hex (run: make build)"
    [ -f "$elf" ] && [ -s "$elf" ] || die "sketch ELF missing: $elf (run: make build)"
    if ! LC_ALL=C grep -a -F -q 'atm_fx_compact_fill' "$elf"; then
        die "sketch ELF looks audio-off (missing atm_fx_compact_fill symbol): $elf (rebuild with audio on: make build)"
    fi

    [ -f "$dist_data" ] || die "FX data image missing: $dist_data (run: make gen)"
    [ -f "$dist_save" ] || die "FX save image missing: $dist_save (run: make gen)"
    [ -f "$fxdata_h" ] || die "generated FX header missing: $fxdata_h (run: make gen)"

    local bytes_tok page_tok
    bytes_tok=$(sed -n 's/^[[:space:]]*constexpr[[:space:]]*uint24_t[[:space:]]*FX_DATA_BYTES[[:space:]]*=[[:space:]]*\([^;[:space:]]*\)[[:space:]]*;.*$/\1/p' "$fxdata_h" | sed -n '1p')
    page_tok=$(sed -n 's/^[[:space:]]*constexpr[[:space:]]*uint16_t[[:space:]]*FX_DATA_PAGE[[:space:]]*=[[:space:]]*\([^;[:space:]]*\)[[:space:]]*;.*$/\1/p' "$fxdata_h" | sed -n '1p')
    if [ -z "$bytes_tok" ] || [ -z "$page_tok" ]; then
        die "cannot parse FX_DATA_BYTES and FX_DATA_PAGE from $fxdata_h (run: make gen)"
    fi
    if ! printf '%s\n' "$bytes_tok" | grep -Eq '^(0[xX][0-9a-fA-F]+|[0-9]+)$' ||
       ! printf '%s\n' "$page_tok" | grep -Eq '^(0[xX][0-9a-fA-F]+|[0-9]+)$'; then
        die "invalid FX_DATA_BYTES/FX_DATA_PAGE constant in $fxdata_h (run: make gen)"
    fi
    local fxdata_bytes fxdata_page
    case "$bytes_tok" in
        0[xX]*) fxdata_bytes=$((bytes_tok)) ;;
        *) fxdata_bytes=$((10#$bytes_tok)) ;;
    esac
    case "$page_tok" in
        0[xX]*) fxdata_page=$((page_tok)) ;;
        *) fxdata_page=$((10#$page_tok)) ;;
    esac
    if [ "$fxdata_bytes" -le 0 ]; then
        die "FX_DATA_BYTES must be positive in $fxdata_h (got $fxdata_bytes; run: make gen)"
    fi
    if [ "$fxdata_page" -lt 0 ] || [ "$fxdata_page" -gt 65535 ]; then
        die "FX_DATA_PAGE is out of range in $fxdata_h (got $fxdata_page; run: make gen)"
    fi
    if [ "$cat_fxdata_bytes" != "$fxdata_bytes" ]; then
        die "playtest catalog fxdata_bytes=$cat_fxdata_bytes does not match src/fxdata.h FX_DATA_BYTES=$fxdata_bytes (run: make playtest-saves)"
    fi

    local data_size save_size dist_data_sha
    data_size=$(file_size "$dist_data")
    if [ "$data_size" != "$fxdata_bytes" ]; then
        die "FX data image size mismatch: $dist_data is $data_size bytes, expected FX_DATA_BYTES=$fxdata_bytes (run: make gen)"
    fi
    save_size=$(file_size "$dist_save")
    if [ "$save_size" != "32768" ]; then
        die "FX save image size mismatch: $dist_save is $save_size bytes, expected 32768 (run: make gen)"
    fi
    dist_data_sha=$(sha256_file "$dist_data")
    if [ "$dist_data_sha" != "$cat_fxdata_sha" ]; then
        die "playtest catalog fxdata_sha256 does not match $dist_data (run: make gen then make playtest-saves)"
    fi

    local padding rounded_bytes total_pages data_offset save_offset
    padding=$(( (256 - (fxdata_bytes % 256)) % 256 ))
    rounded_bytes=$(( fxdata_bytes + padding ))
    total_pages=$(( rounded_bytes / 256 ))
    data_offset=$(( fxdata_page << 8 ))
    save_offset=$(( 16 * 1024 * 1024 - 32768 ))
    if [ "$data_offset" -ne "$((fxdata_page << 8))" ] ||
       [ "$save_offset" -ne $((0xFF8000)) ]; then
        die "packed layout offset assertion failed (data_offset=$data_offset, save_offset=$save_offset)"
    fi
    if [ "$data_offset" -gt "$save_offset" ] ||
       [ "$((data_offset + rounded_bytes))" -gt "$save_offset" ]; then
        die "packed layout overflow: data offset $data_offset + rounded FX data $rounded_bytes exceeds save offset $save_offset (FX_DATA_PAGE=$fxdata_page, FX_DATA_BYTES=$fxdata_bytes; run: make gen)"
    fi
    local data_offset_hex save_offset_hex
    data_offset_hex=$(printf '0x%06x' "$data_offset")
    save_offset_hex=$(printf '0x%06x' "$save_offset")

    local run_id tag tag_len tagged_bytes tagged_rounded
    run_id="$(date -u +%Y%m%dT%H%M%SZ)-$$-$(od -An -N4 -tx1 /dev/urandom | tr -d ' \n')"
    tag="cgplay-${run_id}"
    tag_len=${#tag}
    if [ "$tag_len" -le 0 ]; then
        die "internal isolation tag is empty"
    fi
    case "$tag" in
        *[!A-Za-z0-9_-]*) die "internal isolation tag is not ASCII-safe: $tag" ;;
    esac
    if [ "$tag_len" -gt "$padding" ]; then
        die "insufficient trailing page padding for isolation tag: tag length $tag_len exceeds padding $padding (FX_DATA_BYTES=$fxdata_bytes, rounded=$rounded_bytes; tag=$tag)"
    fi
    tagged_bytes=$(( fxdata_bytes + tag_len ))
    tagged_rounded=$(( ((tagged_bytes + 255) / 256) * 256 ))
    if [ "$tagged_bytes" -gt "$rounded_bytes" ] ||
       [ "$tagged_rounded" -ne "$rounded_bytes" ] ||
       [ "$(( ((fxdata_bytes + 255) / 256) * 256 ))" -ne "$rounded_bytes" ]; then
        die "insufficient trailing page padding for isolation tag: tag length $tag_len exceeds padding $padding (FX_DATA_BYTES=$fxdata_bytes, rounded=$rounded_bytes; tag=$tag)"
    fi

    local runs_dir="$root/build/playtest-runs"
    local scratch="$runs_dir/$run_id"
    local data_file="$scratch/data.bin"
    local seed_file="$scratch/seed.bin"

    local stale_path="" newer f d
    for f in "$root/CreatureGathererFX.ino" "$root/cgfx-project.json" \
             "$root/fxlayout.toml" "$root/fxsprites.toml" \
             "$root/src/fxdata.h" "$root/dist/fxdata-data.bin"; do
        if [ -f "$f" ] && [ "$f" -nt "$hex" ]; then
            stale_path=$f
            break
        fi
    done
    if [ -z "$stale_path" ]; then
        for d in "$root/src" "$root/fxdata" "$root/data" "$root/maps" "$root/images"; do
            [ -d "$d" ] || continue
            if [ "$d" = "$root/data" ]; then
                # data/music/*.bin are ignored generated outputs rewritten by
                # music-convert; exclude only direct children, not source/*.bin
                # or other authored music metadata.
                newer=$(find "$d" -path "$root/data/music" -prune -o \
                    -type f -newer "$hex" -print -quit 2>/dev/null || true)
                if [ -z "$newer" ] && [ -d "$root/data/music" ]; then
                    newer=$(find "$root/data/music" -mindepth 2 -type f \
                        -newer "$hex" -print -quit 2>/dev/null || true)
                fi
                if [ -z "$newer" ] && [ -d "$root/data/music" ]; then
                    newer=$(find "$root/data/music" -mindepth 1 -maxdepth 1 \
                        -type f ! -name '*.bin' -newer "$hex" -print -quit 2>/dev/null || true)
                fi
            else
                newer=$(find "$d" -type f -newer "$hex" -print -quit 2>/dev/null || true)
            fi
            if [ -n "$newer" ]; then
                stale_path=$newer
                break
            fi
        done
    fi
    if [ -n "$stale_path" ]; then
        die "stale build: $stale_path is newer than $hex (run make build; run make gen first if FX data or content changed)"
    fi

    local app_path="Ardens/build/Ardens.app/Contents/MacOS/Ardens"
    local default_ardens="$HOME/code/arduboy/$app_path"
    local ardens="${ARDENS:-$default_ardens}"
    # Older shells export the previous checkout. Keep other overrides strict.
    if [[ "$ardens" == "$HOME/code/$app_path" && ! -e "$ardens" && -x "$default_ardens" ]]; then
        ardens=$default_ardens
    fi
    [ -f "$ardens" ] || die "Ardens executable not found at $ardens (set ARDENS=/path/to/Ardens or build headless Ardens)"
    [ -x "$ardens" ] || die "Ardens is not executable: $ardens (chmod +x or set ARDENS=/path/to/Ardens)"

    local command_text
    command_text=$(printf '%s fxport=d1 display=ssd1306 file="%s" file="%s" save="%s"' \
        "$ardens" "$hex" "$data_file" "$seed_file")

    if [ "$mode" = "dry-run" ]; then
        printf 'dry-run: preflight passed; no Ardens launch and no scratch directory created\n'
        printf 'selected id: %s\n' "$cp_id"
        printf 'label: %s\n' "$cp_label"
        printf 'region/category: %s/%s\n' "$cp_region" "$cp_category"
        printf 'coordinates: (%s,%s)\n' "$cp_x" "$cp_y"
        printf 'party: %s\n' "$cp_party"
        printf 'goal: %s\n' "$cp_goal"
        printf 'save path: %s\n' "$seed_src"
        printf 'run id: %s\n' "$run_id"
        printf 'tag: %s\n' "$tag"
        printf 'tag length: %s\n' "$tag_len"
        printf 'scratch dir: %s\n' "$scratch"
        printf 'data bytes: %s\n' "$fxdata_bytes"
        printf 'padding: %s\n' "$padding"
        printf 'data offset: %s\n' "$data_offset_hex"
        printf 'save offset: %s\n' "$save_offset_hex"
        printf 'data rounded bytes: %s\n' "$rounded_bytes"
        printf 'data pages: %s\n' "$total_pages"
        printf 'tagged data bytes: %s\n' "$tagged_bytes"
        printf 'tagged rounded bytes: %s\n' "$tagged_rounded"
        printf 'data file: %s\n' "$data_file"
        printf 'save file: %s\n' "$seed_file"
        printf 'command: %s\n' "$command_text"
        return 0
    fi

    cleanup_scratch() {
        case "$scratch" in
            "$runs_dir"/*)
                rm -rf "$scratch"
                ;;
            *)
                die "refusing to remove unexpected scratch path: $scratch"
                ;;
        esac
    }

    setup_fail() {
        rm -rf "$scratch"
        die "$*"
    }

    mkdir -p "$runs_dir" || die "unable to create playtest runs directory: $runs_dir"
    if ! mkdir "$scratch" 2>/dev/null; then
        die "run scratch directory already exists: $scratch"
    fi
    if ! cp -f "$dist_data" "$data_file"; then
        setup_fail "unable to copy FX data image into scratch: $data_file"
    fi
    if ! printf '%s' "$tag" >>"$data_file"; then
        setup_fail "unable to append isolation tag to scratch data: $data_file"
    fi
    if ! cp -f "$seed_src" "$seed_file"; then
        setup_fail "unable to copy checkpoint seed into scratch: $seed_file"
    fi

    local scratch_data_size
    scratch_data_size=$(file_size "$data_file")
    if [ "$scratch_data_size" != "$tagged_bytes" ]; then
        setup_fail "scratch tagged data size assertion failed: $data_file is $scratch_data_size bytes, expected $tagged_bytes"
    fi
    if ! head -c "$fxdata_bytes" "$data_file" | cmp -s - "$dist_data"; then
        setup_fail "scratch tagged data prefix assertion failed: $data_file differs from $dist_data"
    fi
    local suffix
    suffix=$(tail -c "$tag_len" "$data_file")
    if [ "$suffix" != "$tag" ]; then
        setup_fail "scratch tagged data suffix assertion failed: $data_file does not end with tag $tag"
    fi
    local scratch_seed_size
    scratch_seed_size=$(file_size "$seed_file")
    if [ "$scratch_seed_size" != "32768" ]; then
        setup_fail "scratch seed size assertion failed: $seed_file is $scratch_seed_size bytes, expected 32768"
    fi
    if ! cmp -s "$seed_file" "$seed_src"; then
        setup_fail "scratch seed copy assertion failed: $seed_file differs from $seed_src"
    fi

    printf 'selected id: %s\n' "$cp_id"
    printf 'label: %s\n' "$cp_label"
    printf 'region/category: %s/%s\n' "$cp_region" "$cp_category"
    printf 'coordinates: (%s,%s)\n' "$cp_x" "$cp_y"
    printf 'party: %s\n' "$cp_party"
    printf 'goal: %s\n' "$cp_goal"
    printf 'run id: %s\n' "$run_id"
    printf 'tag: %s\n' "$tag"
    printf 'scratch dir: %s\n' "$scratch"
    printf 'command: %s\n' "$command_text"
    printf 'launching Ardens...\n'

    local status=0
    set +e
    "$ardens" fxport=d1 display=ssd1306 file="$hex" file="$data_file" save="$seed_file"
    status=$?
    set -e
    if [ "$status" -eq 0 ]; then
        cleanup_scratch
        printf 'Ardens exited successfully; removed scratch dir: %s\n' "$scratch"
        return 0
    fi
    printf 'error: Ardens exited with status %s; kept scratch dir for debugging: %s\n' \
        "$status" "$scratch" >&2
    return "$status"
}

choose_and_launch() {
    local osascript
    osascript=${PLAYTEST_OSASCRIPT:-${OSASCRIPT:-/usr/bin/osascript}}
    if [ ! -f "$osascript" ] || [ ! -x "$osascript" ]; then
        die "osascript not found or not executable: $osascript (set PLAYTEST_OSASCRIPT=/usr/bin/osascript)"
    fi

    local list_output
    if ! list_output=$(catalog_python list); then
        exit 1
    fi
    local lines=()
    local line
    while IFS= read -r line; do
        [ -n "$line" ] || continue
        lines[${#lines[@]}]=$line
    done <<<"$list_output"
    if [ "${#lines[@]}" -eq 0 ]; then
        die "playtest catalog has no checkpoints (run: make playtest-saves)"
    fi

    local chosen status=0
    set +e
    chosen=$("$osascript" \
        -e 'on run argv' \
        -e 'set chosenItem to choose from list argv with title "CreatureGathererFX Playtest" with prompt "Choose a checkpoint to launch in Ardens:" without multiple selections allowed and empty selection allowed' \
        -e 'if chosenItem is false then return ""' \
        -e 'return item 1 of chosenItem' \
        -e 'end run' \
        "${lines[@]}" 2>/dev/null)
    status=$?
    set -e
    if [ "$status" -ne 0 ]; then
        printf 'No checkpoint selected (chooser cancelled or failed; osascript status %s); nothing launched.\n' "$status"
        return 0
    fi
    chosen=${chosen%$'\r'}
    if [ -z "$chosen" ] || [ "$chosen" = "false" ] || [ "$chosen" = "missing value" ]; then
        printf 'No checkpoint selected (chooser cancelled); nothing launched.\n'
        return 0
    fi
    local chosen_id
    chosen_id=${chosen%% *}
    if [ -z "$chosen_id" ]; then
        printf 'No checkpoint selected (empty chooser result); nothing launched.\n'
        return 0
    fi
    launch_checkpoint "$chosen_id" launch
}

main() {
    if [ "$#" -eq 0 ]; then
        choose_and_launch
        return 0
    fi
    case "$1" in
        -h|--help|help)
            usage
            return 0
            ;;
        list)
            if [ "$#" -ne 1 ]; then
                die "usage: playtest.command list"
            fi
            catalog_python list
            ;;
        show)
            if [ "$#" -ne 2 ]; then
                die "usage: playtest.command show <id>"
            fi
            catalog_python show "$2"
            ;;
        launch)
            shift
            local id="" dry_run=0
            while [ "$#" -gt 0 ]; do
                case "$1" in
                    --dry-run)
                        dry_run=1
                        ;;
                    --help|-h)
                        usage
                        return 0
                        ;;
                    -*)
                        die "unknown option for launch: $1 (usage: playtest.command launch <id> [--dry-run])"
                        ;;
                    *)
                        if [ -n "$id" ]; then
                            die "unexpected extra argument for launch: $1 (usage: playtest.command launch <id> [--dry-run])"
                        fi
                        id=$1
                        ;;
                esac
                shift
            done
            if [ -z "$id" ]; then
                die "usage: playtest.command launch <id> [--dry-run]"
            fi
            if [ "$dry_run" -eq 1 ]; then
                launch_checkpoint "$id" dry-run
            else
                launch_checkpoint "$id" launch
            fi
            ;;
        *)
            die "unknown command: $1 (run: playtest.command --help)"
            ;;
    esac
}

main "$@"
