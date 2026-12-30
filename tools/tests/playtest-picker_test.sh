#!/usr/bin/env bash
# Verify the local macOS playtest picker/launcher in isolated fixture roots.
# Uses the real generator binary to create a real shared catalog and seeds in
# build/playtest-picker-test/, then fake ARDENS and OSASCRIPT executables so no
# real emulator, user save, or Ardens preference is touched.
set -euo pipefail

root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd -P)
cd "$root"

gen=${PLAYTEST_SAVES_BIN:-build/tools/playtest-saves}
data_bin=${FXDATA_DATA_BIN:-dist/fxdata-data.bin}
picker="$root/playtest.command"
test_root="$root/build/playtest-picker-test"

fail() {
    printf 'playtest-picker test: %s\n' "$*" >&2
    if [ -d "$test_root" ]; then
        printf 'playtest-picker test: fixture kept at %s\n' "$test_root" >&2
    fi
    exit 1
}

hash_file() {
    if command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$1" | awk 'NR == 1 { print $1 }'
    else
        sha256sum "$1" | awk 'NR == 1 { print $1 }'
    fi
}

file_size() {
    wc -c <"$1" | tr -d ' \t\r\n'
}

assert_contains() {
    file=$1
    needle=$2
    label=$3
    grep -F -q -e "$needle" "$file" || {
        printf '%s\n' '--- output ---' >&2
        cat "$file" >&2 || true
        fail "$label: missing expected text: $needle"
    }
}

assert_eq() {
    actual=$1
    expected=$2
    label=$3
    [ "$actual" = "$expected" ] || fail "$label: expected [$expected], got [$actual]"
}

assert_absent() {
    path=$1
    label=$2
    [ ! -e "$path" ] || fail "$label: unexpected path exists: $path"
}

test -x "$gen" || fail "generator missing at $gen; run make test-playtest-picker"
test -f "$data_bin" || fail "data bin missing at $data_bin; run make gen"
test -f "$root/dist/fxdata-save.bin" || fail "save bin missing; run make gen"
test -f "$root/src/fxdata.h" || fail "src/fxdata.h missing; run make gen"
test -x "$picker" || fail "playtest.command is missing or not executable: $picker"

rm -rf "$test_root"
mkdir -p "$test_root"

fixture="$test_root/fixture root"
cwd_spaces="$test_root/cwd with spaces"
mkdir -p "$fixture/src" "$fixture/fxdata" "$fixture/data" "$fixture/maps" \
    "$fixture/images" "$fixture/dist" "$fixture/build" "$cwd_spaces"

cp -p "$root/playtest.sh" "$fixture/playtest.sh"
cp -p "$picker" "$fixture/playtest.command"
chmod +x "$fixture/playtest.command"
cmp -s "$picker" "$fixture/playtest.command" || fail "fixture picker copy differs"
cp -p "$data_bin" "$fixture/dist/fxdata-data.bin"
cp -p "$root/dist/fxdata-save.bin" "$fixture/dist/fxdata-save.bin"
cp -p "$root/src/fxdata.h" "$fixture/src/fxdata.h"

# Derive these expectations from the copied fixture bytes, independently of
# generated header/catalog metadata.
fixture_data_bytes=$(file_size "$fixture/dist/fxdata-data.bin")
fixture_rounded_bytes=$(( ((fixture_data_bytes + 255) / 256) * 256 ))
fixture_padding=$((fixture_rounded_bytes - fixture_data_bytes))
fixture_page=$(sed -n 's/^[[:space:]]*constexpr[[:space:]]*uint16_t[[:space:]]*FX_DATA_PAGE[[:space:]]*=[[:space:]]*\([^;[:space:]]*\)[[:space:]]*;.*/\1/p' "$fixture/src/fxdata.h" | sed -n '1p')
fixture_data_offset=$(printf '0x%06x' "$((fixture_page << 8))")

if ! "$gen" --out "$fixture/build/playtest-saves" \
    --data-bin "$fixture/dist/fxdata-data.bin" >"$test_root/generator.log" 2>&1; then
    cat "$test_root/generator.log" >&2
    fail "real generator failed while building fixture catalog"
fi
assert_contains "$test_root/generator.log" \
    'verified 19/19 checkpoints (32768 bytes each)' 'fixture generator'
test -f "$fixture/build/playtest-saves/catalog.json" || fail "fixture catalog missing"

for marker in \
    "$fixture/CreatureGathererFX.ino" \
    "$fixture/cgfx-project.json" \
    "$fixture/fxlayout.toml" \
    "$fixture/fxsprites.toml" \
    "$fixture/fxdata/data.txt" \
    "$fixture/data/authoring.toml" \
    "$fixture/maps/world_map.json" \
    "$fixture/images/tiles.png" \
    "$fixture/src/main.cpp"; do
    printf 'fixture marker %s\n' "${marker##*/}" >"$marker"
done
mkdir -p "$fixture/data/music/source"
# Top-level data/music/*.bin is a generated output rewritten by music-convert;
# authored music sources live under data/music/source/.
printf 'fixture generated music output\n' >"$fixture/data/music/coast.bin"
printf 'fixture authored music source\n' >"$fixture/data/music/source/coast.bin"

hex="$fixture/build/CreatureGathererFX.ino.hex"
elf="$fixture/build/CreatureGathererFX.ino.elf"
printf ':00000001FF\n' >"$hex"
printf 'fixture ELF with audio symbol atm_fx_compact_fill\n' >"$elf"

touch -t 202001010000 \
    "$fixture/CreatureGathererFX.ino" \
    "$fixture/cgfx-project.json" \
    "$fixture/fxlayout.toml" \
    "$fixture/fxsprites.toml" \
    "$fixture/src/fxdata.h" \
    "$fixture/src/main.cpp" \
    "$fixture/fxdata/data.txt" \
    "$fixture/data/authoring.toml" \
    "$fixture/data/music/source/coast.bin" \
    "$fixture/maps/world_map.json" \
    "$fixture/images/tiles.png" \
    "$fixture/dist/fxdata-data.bin" \
    "$fixture/dist/fxdata-save.bin"
touch -t 202101010000 "$hex" "$elf"

fake_ardens="$test_root/fake-ardens"
cat >"$fake_ardens" <<'FAKE_ARDENS'
#!/usr/bin/env bash
set -euo pipefail
log=${FAKE_ARDENS_LOG:?}
capture=${FAKE_ARDENS_CAPTURE:?}
: >"$log"
count=0
file_count=0
data_path=""
save_path=""
for arg in "$@"; do
    count=$((count + 1))
    printf 'ARG:%s\n' "$arg" >>"$log"
    case "$arg" in
        file=*)
            file_count=$((file_count + 1))
            if [ "$file_count" -eq 2 ]; then
                data_path=${arg#file=}
            fi
            ;;
        save=*)
            save_path=${arg#save=}
            ;;
    esac
done
printf 'COUNT:%s\n' "$count" >>"$log"
mkdir -p "$capture"
if [ -n "$data_path" ]; then
    cp -f "$data_path" "$capture/data.bin"
    printf '%s\n' "$data_path" >"$capture/data_path.txt"
    scratch_dir=${data_path%/*}
    if [ -d "$scratch_dir" ]; then
        printf 'yes\n' >"$capture/scratch_visible.txt"
    else
        printf 'no\n' >"$capture/scratch_visible.txt"
    fi
fi
if [ -n "$save_path" ]; then
    cp -f "$save_path" "$capture/seed.bin"
    printf '%s\n' "$save_path" >"$capture/save_path.txt"
fi
exit "${FAKE_ARDENS_EXIT:-0}"
FAKE_ARDENS
chmod +x "$fake_ardens"

stub_osascript="$test_root/stub-osascript"
cat >"$stub_osascript" <<'STUB_OSASCRIPT'
#!/usr/bin/env bash
set -euo pipefail
if [ -n "${STUB_OSASCRIPT_LOG:-}" ]; then
    : >"$STUB_OSASCRIPT_LOG"
    for arg in "$@"; do
        printf '%s\n' "$arg" >>"$STUB_OSASCRIPT_LOG"
    done
fi
mode=${STUB_OSASCRIPT_MODE:-cancel-empty}
case "$mode" in
    cancel-empty) exit 0 ;;
    cancel-false)
        printf 'false\n'
        exit 0
        ;;
    cancel-error)
        printf 'execution error: User canceled. (-128)\n' >&2
        exit 1
        ;;
    select)
        printf '%s\n' "${STUB_OSASCRIPT_SELECTION:?}"
        exit 0
        ;;
    *)
        printf 'unknown stub osascript mode: %s\n' "$mode" >&2
        exit 2
        ;;
esac
STUB_OSASCRIPT
chmod +x "$stub_osascript"

snapshot_state() {
    out=$1
    dir=$2
    {
        for rel in \
            dist/fxdata-data.bin \
            dist/fxdata-save.bin \
            build/CreatureGathererFX.ino.hex \
            build/CreatureGathererFX.ino.elf \
            build/playtest-saves/catalog.json \
            src/fxdata.h; do
            printf '%s %s\n' "$(hash_file "$dir/$rel")" "$rel"
        done
        for f in "$dir"/build/playtest-saves/*.bin; do
            printf '%s %s\n' "$(hash_file "$f")" "build/playtest-saves/${f##*/}"
        done
    } | LC_ALL=C sort >"$out"
}

snapshot_state "$test_root/state-before.txt" "$fixture"

checkpoint_ids='fresh_start starter_gather region_starter region_shellstone region_huskfield region_dewcap region_market region_crystal region_fossil dungeon_bell dungeon_heartseed dungeon_orrery pre_final_captain postgame_bridge postgame_west postgame_east field_fishing field_fossil collection_release'

# --- list / show from a cwd with spaces (fixture root also has spaces) ---
if ! (cd "$cwd_spaces" && "$fixture/playtest.command" list) \
    >"$test_root/list.out" 2>"$test_root/list.err"; then
    cat "$test_root/list.err" >&2
    fail "list failed from cwd with spaces"
fi
list_count=$(wc -l <"$test_root/list.out" | tr -d ' \t\r\n')
assert_eq "$list_count" "19" "list line count"
assert_eq "$(awk '{print $1}' "$test_root/list.out" | paste -sd ' ' -)" "$checkpoint_ids" "checkpoint order"
for id in $checkpoint_ids; do
    assert_contains "$test_root/list.out" "$id | " "list missing id $id"
done
assert_contains "$test_root/list.out" \
    'pre_final_captain | reliquary/pre_final | Grotto Club | party: ScrambleSnail Lv20, ShatterCrab Lv20, BiggestSquid Lv20 | coords: (117,73) | goal: ' \
    'list pre_final_captain fields'
assert_contains "$test_root/list.out" \
    'At (117,73) the Orrery is aligned. Enter Grotto Club, solve the footprint trial and beat the final captain.' \
    'list pre_final_captain goal'
assert_contains "$test_root/list.out" \
    'region_dewcap | dewcap/region | Dewcap Grove | party: SquableSnail Lv15, ScatterCrab Lv15, Syrupip Lv12 | coords: (69,30) | goal: ' \
    'list region_dewcap fields'

if ! (cd "$cwd_spaces" && "$fixture/playtest.command" show pre_final_captain) \
    >"$test_root/show.out" 2>"$test_root/show.err"; then
    cat "$test_root/show.err" >&2
    fail "show failed from cwd with spaces"
fi
assert_contains "$test_root/show.out" 'id: pre_final_captain' 'show id'
assert_contains "$test_root/show.out" 'label: Grotto Club' 'show label'
assert_contains "$test_root/show.out" 'region: reliquary' 'show region'
assert_contains "$test_root/show.out" 'category: pre_final' 'show category'
assert_contains "$test_root/show.out" 'coordinates: (117,73)' 'show coordinates'
assert_contains "$test_root/show.out" \
    'party: ScrambleSnail Lv20, ShatterCrab Lv20, BiggestSquid Lv20' 'show party'
assert_contains "$test_root/show.out" \
    'goal: At (117,73) the Orrery is aligned. Enter Grotto Club' 'show goal'
assert_contains "$test_root/show.out" \
    "save path: $fixture/build/playtest-saves/pre_final_captain.bin" 'show save path'
assert_contains "$test_root/show.out" 'save sha256: ' 'show save sha'
assert_contains "$test_root/show.out" 'flags hex: ff05300000000000' 'show flags'
assert_contains "$test_root/show.out" 'defeated rows: 92, 88, 38, 15, 49, 10' 'show defeated rows'
assert_contains "$test_root/show.out" 'inventory: lures=[' 'show inventory'
assert_contains "$test_root/show.out" 'consumables=[' 'show inventory consumables'
assert_contains "$test_root/show.out" 'coins=140' 'show inventory coins'

if ! (cd "$cwd_spaces" && "$picker" --help) >"$test_root/help.out" 2>"$test_root/help.err"; then
    fail "canonical playtest.command --help failed from cwd with spaces"
fi
assert_contains "$test_root/help.out" 'Usage: playtest.command' 'help usage'

# --- invalid selection ---
invalid_log="$test_root/invalid-ardens.log"
invalid_capture="$test_root/invalid-capture"
set +e
(cd "$cwd_spaces" && ARDENS="$fake_ardens" \
    FAKE_ARDENS_LOG="$invalid_log" FAKE_ARDENS_CAPTURE="$invalid_capture" \
    "$fixture/playtest.command" launch no_such_checkpoint) \
    >"$test_root/invalid.out" 2>"$test_root/invalid.err"
invalid_status=$?
set -e
[ "$invalid_status" -ne 0 ] || fail "unknown checkpoint id unexpectedly succeeded"
assert_contains "$test_root/invalid.err" 'unknown checkpoint id' 'invalid id error'
assert_contains "$test_root/invalid.err" 'valid ids: fresh_start,' 'invalid id valid-id hint'
assert_absent "$invalid_log" 'invalid id must not launch'
assert_absent "$invalid_capture" 'invalid id must not launch'
assert_absent "$fixture/build/playtest-runs" 'invalid id must not create scratch'

if (cd "$cwd_spaces" && "$fixture/playtest.command" show ../not_an_id) \
    >"$test_root/invalid-show.out" 2>"$test_root/invalid-show.err"; then
    fail "show accepted an invalid id"
fi
assert_contains "$test_root/invalid-show.err" 'unknown checkpoint id' 'invalid show error'
assert_contains "$test_root/invalid-show.err" 'valid ids:' 'invalid show valid-id hint'

# --- dry-run ---
dry_log="$test_root/dry-ardens.log"
dry_capture="$test_root/dry-capture"
if ! ARDENS="$fake_ardens" \
    FAKE_ARDENS_LOG="$dry_log" FAKE_ARDENS_CAPTURE="$dry_capture" \
    "$fixture/playtest.command" launch pre_final_captain --dry-run \
    >"$test_root/dry.out" 2>"$test_root/dry.err"; then
    cat "$test_root/dry.err" >&2
    fail "dry-run failed"
fi
assert_contains "$test_root/dry.out" 'dry-run: preflight passed' 'dry-run header'
assert_contains "$test_root/dry.out" 'selected id: pre_final_captain' 'dry-run selected id'
assert_contains "$test_root/dry.out" 'label: Grotto Club' 'dry-run label'
assert_contains "$test_root/dry.out" 'coordinates: (117,73)' 'dry-run coordinates'
assert_contains "$test_root/dry.out" \
    'party: ScrambleSnail Lv20, ShatterCrab Lv20, BiggestSquid Lv20' 'dry-run party'
assert_contains "$test_root/dry.out" 'goal: At (117,73) the Orrery is aligned.' 'dry-run goal'
assert_contains "$test_root/dry.out" "data bytes: $fixture_data_bytes" 'dry-run data bytes'
assert_contains "$test_root/dry.out" "padding: $fixture_padding" 'dry-run padding'
assert_contains "$test_root/dry.out" "data offset: $fixture_data_offset" 'dry-run data offset'
assert_contains "$test_root/dry.out" 'save offset: 0xff8000' 'dry-run save offset'
assert_contains "$test_root/dry.out" "data rounded bytes: $fixture_rounded_bytes" 'dry-run rounded'
assert_contains "$test_root/dry.out" "tagged rounded bytes: $fixture_rounded_bytes" 'dry-run tagged rounded'
dry_run_id=$(sed -n 's/^run id: //p' "$test_root/dry.out")
dry_tag=$(sed -n 's/^tag: //p' "$test_root/dry.out")
dry_scratch=$(sed -n 's/^scratch dir: //p' "$test_root/dry.out")
unexpected=''
[ -n "$dry_run_id" ] || unexpected='dry-run missing run id'
[ -n "$dry_tag" ] || unexpected='dry-run missing tag'
[ -n "$dry_scratch" ] || unexpected='dry-run missing scratch dir'
[ -z "$unexpected" ] || fail "$unexpected"
assert_eq "$dry_scratch" "$fixture/build/playtest-runs/$dry_run_id" 'dry-run scratch path'
dry_tagged=$(sed -n 's/^tagged data bytes: //p' "$test_root/dry.out")
assert_eq "$dry_tagged" "$((fixture_data_bytes + ${#dry_tag}))" 'dry-run tagged data size'
assert_contains "$test_root/dry.out" \
    "file=\"$fixture/build/CreatureGathererFX.ino.hex\"" 'dry-run command hex'
assert_contains "$test_root/dry.out" "file=\"$dry_scratch/data.bin\"" 'dry-run command data'
assert_contains "$test_root/dry.out" "save=\"$dry_scratch/seed.bin\"" 'dry-run command save'
assert_contains "$test_root/dry.out" "$fake_ardens" 'dry-run command ardens'
assert_absent "$dry_scratch" 'dry-run must not create scratch'
assert_absent "$fixture/build/playtest-runs" 'dry-run must not create runs dir'
assert_absent "$dry_log" 'dry-run must not invoke Ardens'
assert_absent "$dry_capture" 'dry-run must not invoke Ardens'

# Terminal selection bypasses the Mac chooser and uses the same isolated launch.
(
    cd "$cwd_spaces"
    export ARDENS="$fake_ardens" PLAYTEST_OSASCRIPT=/missing
    export FAKE_ARDENS_LOG="$test_root/terminal.log" FAKE_ARDENS_CAPTURE="$test_root/terminal"
    printf 'q\n' | "$fixture/playtest.sh" >"$test_root/quit.out"
    "$fixture/playtest.sh" </dev/null >"$test_root/eof.out"
    "$fixture/playtest.sh" dungeon_bell --dry-run >"$test_root/terminal-dry.out"
    assert_contains "$test_root/terminal-dry.out" 'selected id: dungeon_bell' 'direct terminal launch'
    assert_absent "$FAKE_ARDENS_LOG" 'cancel and dry run'
    printf '0\n99\n13\n' | "$fixture/playtest.sh" >"$test_root/terminal.out"
    assert_contains "$test_root/terminal.out" 'Choose 1 to 19' 'invalid selection retry'
    cmp -s "$FAKE_ARDENS_CAPTURE/seed.bin" "$fixture/build/playtest-saves/pre_final_captain.bin" ||
        fail 'wrong terminal checkpoint'
    printf '19\n' | "$fixture/playtest.sh" >"$test_root/release.out"
    cmp -s "$FAKE_ARDENS_CAPTURE/seed.bin" "$fixture/build/playtest-saves/collection_release.bin" ||
        fail 'wrong release checkpoint'
)

# --- actual launch success (twice: distinct run ids/tags/data, same seed) ---
snapshot_state "$test_root/state-after-dry.txt" "$fixture"
cmp -s "$test_root/state-before.txt" "$test_root/state-after-dry.txt" ||
    fail "dry-run altered fixture originals"

launch_one() {
    label=$1
    id=$2
    launch_log="$test_root/$label-ardens.log"
    launch_capture="$test_root/$label-capture"
    launch_out="$test_root/$label.out"
    launch_err="$test_root/$label.err"
    if ! (cd "$cwd_spaces" && ARDENS="$fake_ardens" \
        FAKE_ARDENS_LOG="$launch_log" FAKE_ARDENS_CAPTURE="$launch_capture" \
        "$fixture/playtest.command" launch "$id") >"$launch_out" 2>"$launch_err"; then
        cat "$launch_err" >&2
        fail "$label: launch failed"
    fi
    assert_contains "$launch_out" "selected id: $id" "$label selected id"
    assert_contains "$launch_out" 'coordinates: (' "$label coordinates"
    assert_contains "$launch_out" 'party: ' "$label party"
    assert_contains "$launch_out" 'goal: ' "$label goal"
    assert_contains "$launch_out" 'run id: ' "$label run id"
    assert_contains "$launch_out" 'tag: cgplay-' "$label tag"
    assert_contains "$launch_out" 'Ardens exited successfully; removed scratch dir:' "$label success message"
    l_run_id=$(sed -n 's/^run id: //p' "$launch_out")
    l_tag=$(sed -n 's/^tag: //p' "$launch_out")
    l_scratch=$(sed -n 's/^scratch dir: //p' "$launch_out")
    [ -n "$l_run_id" ] && [ -n "$l_tag" ] && [ -n "$l_scratch" ] ||
        fail "$label: missing run metadata in output"
    assert_eq "$l_scratch" "$fixture/build/playtest-runs/$l_run_id" "$label scratch path"
    assert_absent "$l_scratch" "$label scratch cleanup"
    remaining=$(find "$fixture/build/playtest-runs" -mindepth 1 -print -quit 2>/dev/null || true)
    assert_eq "$remaining" "" "$label no remaining scratch entries"
    assert_absent "$l_scratch/seed.bin" "$label seed scratch cleanup"

    expected_args="$test_root/$label-expected-args.txt"
    cat >"$expected_args" <<EOF
ARG:fxport=d1
ARG:display=ssd1306
ARG:file=$fixture/build/CreatureGathererFX.ino.hex
ARG:file=$l_scratch/data.bin
ARG:save=$l_scratch/seed.bin
COUNT:5
EOF
    cmp -s "$expected_args" "$launch_log" || {
        printf '%s\n' '--- fake ardens log ---' >&2
        cat "$launch_log" >&2 || true
        fail "$label: fake Ardens arguments mismatch"
    }
    assert_eq "$(cat "$launch_capture/data_path.txt")" "$l_scratch/data.bin" "$label data path arg"
    assert_eq "$(cat "$launch_capture/save_path.txt")" "$l_scratch/seed.bin" "$label save path arg"
    assert_eq "$(cat "$launch_capture/scratch_visible.txt")" "yes" "$label scratch visible to Ardens"

    tagged_capture="$launch_capture/data.bin"
    tag_len=${#l_tag}
    case "$l_tag" in
        *[!A-Za-z0-9_-]*) fail "$label: tag is not ASCII-safe: $l_tag" ;;
    esac
    [ "$tag_len" -gt 0 ] || fail "$label: empty tag"
    [ "$tag_len" -le 71 ] || fail "$label: tag exceeds 71-byte padding: $tag_len"
    cap_size=$(file_size "$tagged_capture")
    assert_eq "$cap_size" "$((fixture_data_bytes + tag_len))" "$label tagged data size"
    assert_eq "$(( ((cap_size + 255) / 256) * 256 ))" "$fixture_rounded_bytes" "$label tagged rounded page"
    if ! head -c "$fixture_data_bytes" "$tagged_capture" | cmp -s - "$fixture/dist/fxdata-data.bin"; then
        fail "$label: tagged data prefix differs from dist/fxdata-data.bin"
    fi
    suffix=$(tail -c "$tag_len" "$tagged_capture")
    assert_eq "$suffix" "$l_tag" "$label tagged data suffix"
    if cmp -s "$tagged_capture" "$fixture/dist/fxdata-data.bin"; then
        fail "$label: tagged data must differ from original"
    fi
    cap_seed="$launch_capture/seed.bin"
    assert_eq "$(file_size "$cap_seed")" "32768" "$label seed size"
    if ! cmp -s "$cap_seed" "$fixture/build/playtest-saves/$id.bin"; then
        fail "$label: scratch seed differs from selected seed"
    fi
}

launch_one launch1 pre_final_captain
launch_one launch2 pre_final_captain
run_id1=$(sed -n 's/^run id: //p' "$test_root/launch1.out")
tag1=$(sed -n 's/^tag: //p' "$test_root/launch1.out")
scratch1=$(sed -n 's/^scratch dir: //p' "$test_root/launch1.out")
run_id2=$(sed -n 's/^run id: //p' "$test_root/launch2.out")
tag2=$(sed -n 's/^tag: //p' "$test_root/launch2.out")
scratch2=$(sed -n 's/^scratch dir: //p' "$test_root/launch2.out")
[ "$run_id1" != "$run_id2" ] || fail "repeat launch reused run id: $run_id1"
[ "$tag1" != "$tag2" ] || fail "repeat launch reused tag: $tag1"
[ "$scratch1" != "$scratch2" ] || fail "repeat launch reused scratch dir"
if cmp -s "$test_root/launch1-capture/data.bin" "$test_root/launch2-capture/data.bin"; then
    fail "repeat launch produced identical tagged data bytes"
fi
if ! cmp -s "$test_root/launch1-capture/seed.bin" "$test_root/launch2-capture/seed.bin"; then
    fail "repeat launch changed the seed bytes"
fi
if ! cmp -s "$test_root/launch1-capture/seed.bin" "$fixture/build/playtest-saves/pre_final_captain.bin"; then
    fail "repeat launch seed differs from selected seed"
fi

# --- failed launch keeps scratch and exits nonzero ---
fail_log="$test_root/fail-ardens.log"
fail_capture="$test_root/fail-capture"
set +e
(cd "$cwd_spaces" && ARDENS="$fake_ardens" FAKE_ARDENS_EXIT=7 \
    FAKE_ARDENS_LOG="$fail_log" FAKE_ARDENS_CAPTURE="$fail_capture" \
    "$fixture/playtest.command" launch starter_gather) \
    >"$test_root/fail.out" 2>"$test_root/fail.err"
fail_status=$?
set -e
[ "$fail_status" -ne 0 ] || fail "failing Ardens exit was reported as success"
fail_scratch=$(sed -n 's/^scratch dir: //p' "$test_root/fail.out")
fail_tag=$(sed -n 's/^tag: //p' "$test_root/fail.out")
[ -n "$fail_scratch" ] || fail "failed launch output missing scratch dir"
assert_contains "$test_root/fail.err" "Ardens exited with status $fail_status" 'failed launch status'
assert_contains "$test_root/fail.err" "kept scratch dir for debugging: $fail_scratch" 'failed launch kept scratch'
[ -d "$fail_scratch" ] || fail "failed launch removed scratch dir: $fail_scratch"
if ! head -c "$fixture_data_bytes" "$fail_scratch/data.bin" | cmp -s - "$fixture/dist/fxdata-data.bin"; then
    fail "failed launch scratch data prefix mismatch"
fi
[ "$(tail -c ${#fail_tag} "$fail_scratch/data.bin")" = "$fail_tag" ] ||
    fail "failed launch scratch data suffix mismatch"
if ! cmp -s "$fail_scratch/seed.bin" "$fixture/build/playtest-saves/starter_gather.bin"; then
    fail "failed launch scratch seed mismatch"
fi
[ -f "$fail_log" ] || fail "failed launch did not invoke fake Ardens"
rm -rf "$fail_scratch"
rm -rf "$fixture/build/playtest-runs"

# --- chooser cancel and selection via stub OSASCRIPT ---
for mode in cancel-empty cancel-false cancel-error; do
    chooser_log="$test_root/chooser-$mode-ardens.log"
    chooser_capture="$test_root/chooser-$mode-capture"
    stub_log="$test_root/chooser-$mode-stub.log"
    set +e
    (cd "$cwd_spaces" && PLAYTEST_OSASCRIPT="$stub_osascript" \
        STUB_OSASCRIPT_MODE="$mode" STUB_OSASCRIPT_LOG="$stub_log" \
        ARDENS="$fake_ardens" \
        FAKE_ARDENS_LOG="$chooser_log" FAKE_ARDENS_CAPTURE="$chooser_capture" \
        "$fixture/playtest.command") >"$test_root/chooser-$mode.out" 2>"$test_root/chooser-$mode.err"
    chooser_status=$?
    set -e
    assert_eq "$chooser_status" "0" "chooser $mode exit status"
    if ! grep -E -i -q 'cancel|No checkpoint selected' "$test_root/chooser-$mode.out"; then
        cat "$test_root/chooser-$mode.out" >&2
        fail "chooser $mode missing friendly cancel message"
    fi
    assert_absent "$chooser_log" "chooser $mode must not launch"
    assert_absent "$chooser_capture" "chooser $mode must not launch"
    assert_absent "$fixture/build/playtest-runs" "chooser $mode must not create scratch"
    assert_contains "$stub_log" 'choose from list' "chooser $mode AppleScript"
    assert_contains "$stub_log" 'fresh_start | ' "chooser $mode item list"
done

chooser_sel_log="$test_root/chooser-select-ardens.log"
chooser_sel_capture="$test_root/chooser-select-capture"
chooser_stub_log="$test_root/chooser-select-stub.log"
selection_line=$(cd "$cwd_spaces" && "$fixture/playtest.command" list | grep -F 'region_dewcap | ' | sed -n '1p')
[ -n "$selection_line" ] || fail "unable to build chooser selection line"
if ! (cd "$cwd_spaces" && PLAYTEST_OSASCRIPT="$stub_osascript" \
    STUB_OSASCRIPT_MODE=select STUB_OSASCRIPT_SELECTION="$selection_line" \
    STUB_OSASCRIPT_LOG="$chooser_stub_log" \
    ARDENS="$fake_ardens" \
    FAKE_ARDENS_LOG="$chooser_sel_log" FAKE_ARDENS_CAPTURE="$chooser_sel_capture" \
    "$fixture/playtest.command") >"$test_root/chooser-select.out" 2>"$test_root/chooser-select.err"; then
    cat "$test_root/chooser-select.err" >&2
    fail "chooser selection failed"
fi
assert_contains "$test_root/chooser-select.out" 'selected id: region_dewcap' 'chooser selection id'
assert_contains "$test_root/chooser-select.out" 'label: Dewcap Grove' 'chooser selection label'
assert_contains "$test_root/chooser-select.out" 'coordinates: (69,30)' 'chooser selection coords'
assert_contains "$test_root/chooser-select.out" 'Ardens exited successfully; removed scratch dir:' \
    'chooser selection success'
assert_contains "$chooser_stub_log" 'choose from list' 'chooser selection AppleScript'
assert_contains "$chooser_stub_log" 'region_dewcap | ' 'chooser selection item list'
[ -f "$chooser_sel_log" ] || fail "chooser selection did not launch fake Ardens"
if ! cmp -s "$chooser_sel_capture/seed.bin" "$fixture/build/playtest-saves/region_dewcap.bin"; then
    fail "chooser selection launched wrong seed"
fi
if ! head -c "$fixture_data_bytes" "$chooser_sel_capture/data.bin" | cmp -s - "$fixture/dist/fxdata-data.bin"; then
    fail "chooser selection tagged data prefix mismatch"
fi
sel_run_id=$(sed -n 's/^run id: //p' "$test_root/chooser-select.out")
assert_absent "$fixture/build/playtest-runs/$sel_run_id" 'chooser selection scratch cleanup'

invalid_osascript_log="$test_root/invalid-osascript-ardens.log"
invalid_osascript_capture="$test_root/invalid-osascript-capture"
if (cd "$cwd_spaces" && PLAYTEST_OSASCRIPT="$test_root/no-such-osascript" \
    ARDENS="$fake_ardens" \
    FAKE_ARDENS_LOG="$invalid_osascript_log" \
    FAKE_ARDENS_CAPTURE="$invalid_osascript_capture" \
    "$fixture/playtest.command") >"$test_root/invalid-osascript.out" 2>"$test_root/invalid-osascript.err"; then
    fail "chooser accepted missing/non-executable osascript"
fi
assert_contains "$test_root/invalid-osascript.err" 'osascript not found or not executable' \
    'missing osascript error'
assert_absent "$invalid_osascript_log" 'missing osascript must not launch'
assert_absent "$invalid_osascript_capture" 'missing osascript must not launch'

snapshot_state "$test_root/state-after-base.txt" "$fixture"
cmp -s "$test_root/state-before.txt" "$test_root/state-after-base.txt" ||
    fail "valid launches or chooser altered fixture originals"

# --- preflight failure fixtures (fail closed, no launch, no scratch) ---
case_run() {
    case_label=$1
    case_dir=$2
    case_ardens=$3
    shift 3
    case_log="$test_root/cases/$case_label/ardens.log"
    case_capture="$test_root/cases/$case_label/capture"
    case_out="$test_root/cases/$case_label/out.txt"
    case_err="$test_root/cases/$case_label/err.txt"
    mkdir -p "$test_root/cases/$case_label"
    set +e
    (cd "$cwd_spaces" && ARDENS="$case_ardens" \
        FAKE_ARDENS_LOG="$case_log" FAKE_ARDENS_CAPTURE="$case_capture" \
        "$case_dir/playtest.command" "$@") >"$case_out" 2>"$case_err"
    case_status=$?
    set -e
}

expect_case_preflight_fail() {
    label=$1
    case_dir=$2
    label_text=$3
    shift 3
    [ "$case_status" -ne 0 ] || fail "$label: preflight error unexpectedly succeeded"
    for needle in "$@"; do
        assert_contains "$case_err" "$needle" "$label error message"
    done
    assert_absent "$case_log" "$label must not launch Ardens"
    assert_absent "$case_capture" "$label must not launch Ardens"
    assert_absent "$case_dir/build/playtest-runs" "$label must not create scratch"
}

make_case() {
    name=$1
    mkdir -p "$test_root/cases/$name"
    dest="$test_root/cases/$name/fixture root"
    cp -Rp "$fixture" "$dest"
    printf '%s\n' "$dest"
}

rm -rf "$fixture/build/playtest-runs"

dir=$(make_case generated-music-ignored)
touch "$dir/data/music/coast.bin"
[ "$dir/data/music/coast.bin" -nt "$dir/build/CreatureGathererFX.ino.hex" ] ||
    fail "generated-music-ignored: fixture generated music is not newer than hex"
case_run generated-music-ignored "$dir" "$fake_ardens" launch pre_final_captain --dry-run
assert_eq "$case_status" "0" "generated-music-ignored dry-run exit status"
assert_contains "$case_out" 'dry-run: preflight passed' "generated-music-ignored dry-run output"
assert_absent "$case_log" "generated-music-ignored must not launch Ardens"
assert_absent "$case_capture" "generated-music-ignored must not invoke Ardens"
assert_absent "$dir/build/playtest-runs" "generated-music-ignored must not create scratch"

dir=$(make_case missing-catalog)
rm -f "$dir/build/playtest-saves/catalog.json"
case_run missing-catalog "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail missing-catalog "$dir" 'missing-catalog' \
    'playtest catalog not found' 'make playtest-saves'
if (cd "$cwd_spaces" && "$dir/playtest.command" list) \
    >"$test_root/cases/missing-catalog/list.out" 2>"$test_root/cases/missing-catalog/list.err"; then
    fail "missing-catalog: list unexpectedly succeeded"
fi
assert_contains "$test_root/cases/missing-catalog/list.err" 'playtest catalog not found' \
    'missing-catalog list error'
assert_contains "$test_root/cases/missing-catalog/list.err" 'make playtest-saves' \
    'missing-catalog list hint'

dir=$(make_case old-catalog)
catalog="$dir/build/playtest-saves/catalog.json"
/usr/bin/python3 - "$catalog" <<'PYTHON'
import json, sys
with open(sys.argv[1]) as f:
    catalog = json.load(f)
catalog["checkpoint_count"] = 16
catalog["checkpoints"] = catalog["checkpoints"][:16]
with open(sys.argv[1], "w") as f:
    json.dump(catalog, f)
PYTHON
case_run old-catalog "$dir" "$fake_ardens" list
expect_case_preflight_fail old-catalog "$dir" 'old-catalog' 'stale checkpoint list' 'make playtest-saves'
"$gen" --out "$dir/build/playtest-saves" --data-bin "$dir/dist/fxdata-data.bin" >"$test_root/regen.log"
case_run regenerated "$dir" "$fake_ardens" list
assert_eq "$case_status" 0 "regenerated catalog"
cmp -s "$case_out" "$test_root/list.out" || fail "regenerated checkpoint list differs"

dir=$(make_case invalid-catalog)
printf '{invalid json\n' >"$dir/build/playtest-saves/catalog.json"
case_run invalid-catalog "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail invalid-catalog "$dir" 'invalid-catalog' \
    'invalid playtest catalog' 'not valid JSON' 'make playtest-saves'

dir=$(make_case missing-seed)
rm -f "$dir/build/playtest-saves/pre_final_captain.bin"
case_run missing-seed "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail missing-seed "$dir" 'missing-seed' \
    'checkpoint save missing' 'make playtest-saves'

dir=$(make_case wrong-seed-size)
printf 'x' >>"$dir/build/playtest-saves/pre_final_captain.bin"
case_run wrong-seed-size "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail wrong-seed-size "$dir" 'wrong-seed-size' \
    'checkpoint save size mismatch' 'expected 32768' 'make playtest-saves'

dir=$(make_case seed-sha-mismatch)
dd if=/dev/zero of="$dir/build/playtest-saves/pre_final_captain.bin" \
    bs=32768 count=1 2>/dev/null
case_run seed-sha-mismatch "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail seed-sha-mismatch "$dir" 'seed-sha-mismatch' \
    'checkpoint save SHA-256 mismatch' 'make playtest-saves'

dir=$(make_case missing-hex)
rm -f "$dir/build/CreatureGathererFX.ino.hex"
case_run missing-hex "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail missing-hex "$dir" 'missing-hex' \
    'sketch hex missing' 'make build'

dir=$(make_case missing-elf)
rm -f "$dir/build/CreatureGathererFX.ino.elf"
case_run missing-elf "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail missing-elf "$dir" 'missing-elf' \
    'sketch ELF missing' 'make build'

dir=$(make_case audio-off-elf)
printf 'fake audio-off ELF without the compact audio symbol\n' \
    >"$dir/build/CreatureGathererFX.ino.elf"
case_run audio-off-elf "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail audio-off-elf "$dir" 'audio-off-elf' \
    'audio-off' 'atm_fx_compact_fill' 'make build'

dir=$(make_case missing-data)
rm -f "$dir/dist/fxdata-data.bin"
case_run missing-data "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail missing-data "$dir" 'missing-data' \
    'FX data image missing' 'make gen'

dir=$(make_case missing-save)
rm -f "$dir/dist/fxdata-save.bin"
case_run missing-save "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail missing-save "$dir" 'missing-save' \
    'FX save image missing' 'make gen'

dir=$(make_case missing-header)
rm -f "$dir/src/fxdata.h"
case_run missing-header "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail missing-header "$dir" 'missing-header' \
    'generated FX header missing' 'make gen'

dir=$(make_case data-size-mismatch)
printf 'x' >>"$dir/dist/fxdata-data.bin"
case_run data-size-mismatch "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail data-size-mismatch "$dir" 'data-size-mismatch' \
    'FX data image size mismatch' "FX_DATA_BYTES=$fixture_data_bytes" 'make gen'

dir=$(make_case save-size-mismatch)
dd if=/dev/zero of="$dir/dist/fxdata-save.bin" bs=100 count=1 2>/dev/null
case_run save-size-mismatch "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail save-size-mismatch "$dir" 'save-size-mismatch' \
    'FX save image size mismatch' 'expected 32768' 'make gen'

dir=$(make_case insufficient-padding)
dd if=/dev/zero bs="$fixture_padding" count=1 >>"$dir/dist/fxdata-data.bin" 2>/dev/null
sed "s/FX_DATA_BYTES = $fixture_data_bytes;/FX_DATA_BYTES = $fixture_rounded_bytes;/" \
    "$dir/src/fxdata.h" >"$dir/src/fxdata.h.tmp"
mv -f "$dir/src/fxdata.h.tmp" "$dir/src/fxdata.h"
new_data_sha=$(hash_file "$dir/dist/fxdata-data.bin")
/usr/bin/python3 - "$dir/build/playtest-saves/catalog.json" "$new_data_sha" "$fixture_rounded_bytes" <<'PY'
import json
import sys

path = sys.argv[1]
sha = sys.argv[2]
with open(path, "r", encoding="utf-8") as handle:
    catalog = json.load(handle)
catalog["fxdata_bytes"] = int(sys.argv[3])
catalog["fxdata_sha256"] = sha
with open(path, "w", encoding="utf-8") as handle:
    json.dump(catalog, handle, separators=(",", ":"))
    handle.write("\n")
PY
assert_eq "$(file_size "$dir/dist/fxdata-data.bin")" "$fixture_rounded_bytes" 'padding fixture data size'
case_run insufficient-padding "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail insufficient-padding "$dir" 'insufficient-padding' \
    'insufficient trailing page padding' 'padding 0' "FX_DATA_BYTES=$fixture_rounded_bytes"

dir=$(make_case stale-build)
printf 'newer source than hex\n' >"$dir/src/newer.cpp"
case_run stale-build "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail stale-build "$dir" 'stale-build' \
    'stale build' 'src/newer.cpp' 'make build'
rm -f "$dir/src/newer.cpp"
touch "$dir/dist/fxdata-data.bin"
case_run stale-data "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail stale-data "$dir" 'stale-data' \
    'stale build' 'dist/fxdata-data.bin' 'make build'

dir=$(make_case stale-music-source)
touch "$dir/data/music/source/coast.bin"
[ "$dir/data/music/source/coast.bin" -nt "$dir/build/CreatureGathererFX.ino.hex" ] ||
    fail "stale-music-source: fixture source music is not newer than hex"
case_run stale-music-source "$dir" "$fake_ardens" launch pre_final_captain
expect_case_preflight_fail stale-music-source "$dir" 'stale-music-source' \
    'stale build' 'data/music/source/coast.bin' 'make build'

# Reproduce a shell opened before the Ardens checkout moved.
moved_fixture=$(make_case moved-ardens)
mock_home="$test_root/home with spaces"
app_path="Ardens/build/Ardens.app/Contents/MacOS/Ardens"
installed="$mock_home/code/arduboy/$app_path"
mkdir -p "$(dirname "$installed")"
ln -s "$fake_ardens" "$installed"
printf '1\n' | HOME="$mock_home" ARDENS="$mock_home/code/$app_path" \
    FAKE_ARDENS_LOG="$test_root/moved.log" FAKE_ARDENS_CAPTURE="$test_root/moved" \
    "$moved_fixture/playtest.sh" >"$test_root/moved.out"
assert_contains "$test_root/moved.out" 'selected id: fresh_start' 'moved Ardens selection'
assert_contains "$test_root/moved.out" "$installed" 'moved Ardens path'
cmp -s "$test_root/moved/seed.bin" "$fixture/build/playtest-saves/fresh_start.bin" ||
    fail 'moved Ardens received wrong seed'

dir=$(make_case missing-ardens)
case_run missing-ardens "$dir" "$test_root/no-such-ardens" launch pre_final_captain
expect_case_preflight_fail missing-ardens "$dir" 'missing-ardens' \
    'Ardens executable not found' 'ARDENS'
assert_absent "$test_root/cases/missing-ardens-dry/out.txt" 'unused'

non_exec_ardens="$test_root/non-executable-ardens"
printf '#!/bin/sh\nexit 0\n' >"$non_exec_ardens"
chmod 644 "$non_exec_ardens"
case_run non-exec-ardens "$dir" "$non_exec_ardens" launch pre_final_captain
expect_case_preflight_fail non-exec-ardens "$dir" 'non-exec-ardens' \
    'Ardens is not executable' 'ARDENS'

rm -rf "$test_root"
echo 'playtest-picker: list/show, invalid ids, dry-run, fake launches, chooser, and preflight failures PASS'
