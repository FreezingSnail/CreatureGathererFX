#!/usr/bin/env bash
# Verify the host-only playtest-save generator: deterministic regeneration,
# required 19 checkpoint IDs, 32 KiB save sizes, shared catalog parse/fields,
# and missing/bad data-bin failures.
set -euo pipefail

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd -P)
cd "$root"

gen=${PLAYTEST_SAVES_BIN:-build/tools/playtest-saves}
data_bin=${FXDATA_DATA_BIN:-dist/fxdata-data.bin}

test -x "$gen" || {
    echo "playtest-saves test: generator missing at $gen; run make test-playtest-saves" >&2
    exit 1
}
test -f "$data_bin" || {
    echo "playtest-saves test: data bin missing at $data_bin; run make gen" >&2
    exit 1
}

test_root=build/playtest-saves-test
rm -rf "$test_root"
mkdir -p "$test_root"

run1="$test_root/run1"
run2="$test_root/run2"

"$gen" --out "$run1" --data-bin "$data_bin" >"$test_root/run1.log"
"$gen" --out "$run2" --data-bin "$data_bin" >"$test_root/run2.log"
grep -Fq 'verified 19/19 checkpoints (32768 bytes each)' "$test_root/run1.log"
grep -Fq 'verified 19/19 checkpoints (32768 bytes each)' "$test_root/run2.log"

catalog="$run1/catalog.json"
test -f "$catalog" || {
    echo 'playtest-saves test: catalog.json missing' >&2
    exit 1
}
test -f "$run2/catalog.json" || {
    echo 'playtest-saves test: second catalog.json missing' >&2
    exit 1
}
cmp -s "$catalog" "$run2/catalog.json" || {
    echo 'playtest-saves test: catalog differs across runs' >&2
    exit 1
}

sha_of() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | awk '{print $1}'
    else
        shasum -a 256 "$1" | awk '{print $1}'
    fi
}

data_size=$(wc -c <"$data_bin" | tr -d ' ')
data_sha=$(sha_of "$data_bin")
grep -Fq '"format":"cgfx-playtest-saves"' "$catalog"
grep -Fq '"version":1' "$catalog"
grep -Fq '"save_bytes":32768' "$catalog"
grep -Fq "\"fxdata_bytes\":$data_size" "$catalog"
grep -Fq "\"fxdata_sha256\":\"$data_sha\"" "$catalog"
grep -Fq '"checkpoint_count":19' "$catalog"
grep -Fq '"checkpoints":[' "$catalog"

# id x y flags_hex
checkpoints='
fresh_start 78 76 000000000000000000000000000000000000000000000000000000000000
starter_gather 68 76 0a0000000000000000000000000000000000000000000000000000000000
region_starter 44 74 0e0000000000000000000000000000000000000000000000000000000000
region_shellstone 38 74 0f0000000000000000000000000000000000000000000000000000000000
region_huskfield 28 34 1f0010000000000000000000000000000000000000000000000000000000
region_dewcap 69 30 3f0010000000000000000000000000000000000000000000000000000000
region_market 115 28 7f0030000000000000000000000000000000000000000000000000000000
region_crystal 150 41 ff0030000000000000000000000000000000000000000000000000000000
region_fossil 134 80 ff0130000000000000000000000000000000000000000000000000000000
dungeon_bell 21 72 0f0000060000000000000000000000000000000000000000000000000000
dungeon_heartseed 78 24 3f0010000000000000000000000000000000000000000000000000000000
dungeon_orrery 126 70 ff0130000000000000000000000000000000000000000000000000000000
pre_final_captain 117 73 ff0530000000000000000000000000000000000000000000000000000000
postgame_bridge 12 138 ff0730000000000000000000000000000000000000000000000000000000
postgame_west 74 64 ff0730000000000000000000000000000000000000000000000000000000
postgame_east 99 50 ff0730000000000000000000000000000000000000000000000000000000
field_fishing 17 74 0f0000000000200000000000000000000000000000000000000000000000
field_fossil 26 82 0f0000000000010000000000000000000000000000000000000000000000
collection_release 38 74 0f0000000000000000000000000000000000000000000000000000000000
'

# Check the actual discovery ledger, including all four quality groups.
python3 - "$catalog" <<'PYTHON'
import json, pathlib, sys
catalog = pathlib.Path(sys.argv[1])
for row in json.loads(catalog.read_text())["checkpoints"]:
    items = {item["id"] for item in row["inventory"]["lures"] if item["count"]}
    assert items <= {2, 5, 8, 11, *range(12, 22)}, row["id"]
    designs = {i // 3 if i < 12 else i - 8 for i in items}
    if row["id"] == "postgame_east":
        assert designs == set(range(14))
    if row["id"] in ("field_fishing", "field_fossil"):
        assert 5 in items
    if row["id"] == "region_fossil":
        assert {5, 18} <= items
    raw = (catalog.parent / row["save"]).read_bytes()
    assert raw[0x2000 + 2] == 15 and raw[0x2000 + 7] == 176, row["id"]
    assert raw[0x2000 + 18:0x2000 + 48].hex() == row["flags_hex"], row["id"]
    assert raw[0x2000 + 190:0x2000 + 192] == bytes([78, 76]), row["id"]
    ledger = raw[0x2000 + 16 + 38:0x2000 + 16 + 49]
    assert int.from_bytes(ledger, "little") == sum(1 << d for d in designs), row["id"]
PYTHON

seen=0
while read -r id x y flags_hex; do
    test -n "$id" || continue
    seen=$((seen + 1))
    for side in 1 2; do
        dir="$test_root/run$side"
        test -f "$dir/$id.bin" || {
            echo "playtest-saves test: missing save $dir/$id.bin" >&2
            exit 1
        }
        size=$(wc -c <"$dir/$id.bin" | tr -d ' ')
        test "$size" -eq 32768 || {
            echo "playtest-saves test: $dir/$id.bin is $size bytes, expected 32768" >&2
            exit 1
        }
    done
    cmp -s "$run1/$id.bin" "$run2/$id.bin" || {
        echo "playtest-saves test: $id.bin differs across runs" >&2
        exit 1
    }
    line=$(awk -v needle="\"id\":\"$id\"" 'index($0, needle) { print; exit }' "$catalog")
    test -n "$line" || {
        echo "playtest-saves test: catalog missing checkpoint $id" >&2
        exit 1
    }
    sha=$(sha_of "$run1/$id.bin")
    printf '%s\n' "$line" | grep -Fq "\"x\":$x,\"y\":$y," || {
        echo "playtest-saves test: $id coordinates mismatch" >&2
        exit 1
    }
    printf '%s\n' "$line" | grep -Fq "\"save\":\"$id.bin\"" || {
        echo "playtest-saves test: $id save filename mismatch" >&2
        exit 1
    }
    printf '%s\n' "$line" | grep -Fq "\"save_sha256\":\"$sha\"" || {
        echo "playtest-saves test: $id save sha mismatch" >&2
        exit 1
    }
    printf '%s\n' "$line" | grep -Fq "\"flags_hex\":\"$flags_hex\"" || {
        echo "playtest-saves test: $id flags_hex mismatch" >&2
        exit 1
    }
    for field in '"label":"' '"goal":"' '"region":"' '"category":"' '"party":"' \
                 '"defeated_rows":[' '"inventory":{'; do
        printf '%s\n' "$line" | grep -Fq "$field" || {
            echo "playtest-saves test: $id missing catalog field $field" >&2
            exit 1
        }
    done
done <<EOF
$checkpoints
EOF

test "$seen" -eq 19 || {
    echo "playtest-saves test: expected 19 required checkpoints, saw $seen" >&2
    exit 1
}

bin_count=$(find "$run1" -maxdepth 1 -type f -name '*.bin' | wc -l | tr -d ' ')
test "$bin_count" -eq 19 || {
    echo "playtest-saves test: expected 19 .bin files, found $bin_count" >&2
    exit 1
}
id_count=$(grep -c '^{"id":"' "$catalog")
test "$id_count" -eq 19 || {
    echo "playtest-saves test: expected 19 catalog checkpoint lines, found $id_count" >&2
    exit 1
}

expect_failure() {
    label=$1
    shift
    log="$test_root/$label.log"
    if "$@" >"$log" 2>&1; then
        echo "playtest-saves test: $label unexpectedly succeeded" >&2
        exit 1
    fi
}

expect_failure missing-data "$gen" --out "$test_root/bad-missing" \
    --data-bin "$test_root/no-such-data-bin.bin"
grep -Fq 'data bin not found or unreadable' "$test_root/missing-data.log"
grep -Fq 'run make gen' "$test_root/missing-data.log"

bad_data="$test_root/bad-data.bin"
printf 'not a packed fxdata image' >"$bad_data"
expect_failure bad-size "$gen" --out "$test_root/bad-size" --data-bin "$bad_data"
grep -Fq 'data bin size mismatch' "$test_root/bad-size.log"
grep -Fq 'FX_DATA_BYTES=' "$test_root/bad-size.log"

echo 'playtest-saves: determinism, 19 checkpoints, catalog fields, and error paths PASS'
