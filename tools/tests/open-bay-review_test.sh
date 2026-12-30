#!/usr/bin/env bash
set -euo pipefail

repo=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd -P)
studies="$repo/build/studies/open-turn"
mkdir -p "$studies"
fixture=$(mktemp -d "$studies/open-bay-test.XXXXXX")
cleanup() { rm -rf "$fixture"; }
trap cleanup EXIT HUP INT TERM

package="$fixture/package"
home="$fixture/home"
temp="$fixture/tmp"
mkdir -p "$package/checkpoints" "$home" "$temp"
cp -f "$repo/tools/open-bay-review.sh" "$package/play.sh"
chmod +x "$package/play.sh"
printf 'review elf\n' >"$package/game.elf"
printf 'fast elf\n' >"$package/fast.elf"
printf 'fxdata fixture\n' >"$package/data.bin"
dd if=/dev/zero of="$package/blank.bin" bs=32768 count=1 2>/dev/null
dd if=/dev/zero of="$package/checkpoints/demo.bin" bs=32768 count=1 2>/dev/null
(cd "$package" && shasum -a 256 ./play.sh ./game.elf ./fast.elf ./data.bin ./blank.bin ./checkpoints/demo.bin >build.sha256)

fake="$fixture/fake-ardens"
cat >"$fake" <<'FAKE'
#!/usr/bin/env bash
set -eu
printf '%s\n' "$@" >"$HOME/last-args"
elf= data= seed=
for arg in "$@"; do
  case "$arg" in
    file=*) if [ -z "$elf" ]; then elf=${arg#file=}; else data=${arg#file=}; fi ;;
    save=*) seed=${arg#save=} ;;
  esac
done
cp -f "$data" "$HOME/last-data"
cp -f "$seed" "$HOME/last-seed"
cache="$HOME/Library/Application Support/Ardens"
mkdir -p "$cache"
# Model a second Ardens session that saves while this process is running.
printf 'unrelated concurrent save\n' >"$cache/absim_feedface01234567.save"
case "$seed" in
  */demo.bin) name=absim_cdef0123456789.save ;;
  *) name=absim_abcdef0123456789.save ;;
esac
printf 'saved fake Ardens save\n' >"$cache/$name"
printf 'Saved %s/%s\n' "$cache" "$name"
[ "${FAKE_FAIL:-0}" != 1 ] || exit 7
FAKE
chmod +x "$fake"

run() { HOME="$home" TMPDIR="$temp" ARDENS="$fake" "$package/play.sh" "$@"; }
fail() { printf 'FAIL: %s\n' "$*" >&2; exit 1; }

run --help >/dev/null
run --help | grep -q -- '--checkpoint' || fail '--help omitted checkpoint support'
run --check >"$fixture/check.out"
grep -q 'Hash check passed' "$fixture/check.out" || fail '--check did not report validation'
[ ! -e "$home/last-args" ] || fail '--check launched fake Ardens'

run >"$fixture/default.out"
grep -q 'file=.*game.elf' "$home/last-args" || fail 'default launch did not use game.elf'
grep -q 'file=.*data.bin' "$home/last-args" || fail 'default launch did not use data.bin'
grep -q 'save=.*blank.bin' "$home/last-args" || fail 'default launch did not use blank.bin'
[ -s "$package/cache-name" ] || fail 'default launch did not save its cache guard'
[ -n "$(find "$package" -maxdepth 1 -name '*.save' -print -quit)" ] || fail 'default launch did not back up the successful save'
[ -n "$(find "$package" -maxdepth 1 -name '*.log' -print -quit)" ] || fail 'default launch did not create a timestamped log'

default_name=$(cat "$package/cache-name")
rm -f "$home/Library/Application Support/Ardens/$default_name"
if run >"$fixture/guard.out" 2>&1; then fail 'default launch ignored its missing cache guard'; fi

run --fast >"$fixture/fast.out"
grep -q 'file=.*fast.elf' "$home/last-args" || fail '--fast did not use fast.elf'
grep -q 'file=.*data.bin' "$home/last-args" || fail '--fast changed data image'
[ -s "$package/cache-name-fast" ] || fail '--fast did not use its separate cache guard'
[ -n "$(find "$package" -maxdepth 1 -name '*-fast.save' -print -quit)" ] || fail '--fast did not use its separate backup name'
[ -n "$(find "$package" -maxdepth 1 -name '*-fast.log' -print -quit)" ] || fail '--fast did not use its separate log name'

before=$(shasum -a 256 "$package/data.bin" | awk '{print $1}')
rm -f "$home/Library/Application Support/Ardens/absim_feedface01234567.save"
run --checkpoint demo >"$fixture/checkpoint.out"
grep -q '/game.elf' "$home/last-args" || fail 'checkpoint default launch used wrong firmware'
grep -q '/demo.bin' "$home/last-args" || fail 'checkpoint launch did not use its seed copy'
cmp -s "$home/last-seed" "$package/checkpoints/demo.bin" || fail 'checkpoint seed copy changed'
cmp -s "$package/data.bin" <(head -c "$(wc -c <"$package/data.bin" | tr -d ' \t\r\n')" "$home/last-data") || fail 'checkpoint tag changed the original data prefix'
tagged_size=$(wc -c <"$home/last-data" | tr -d ' \t\r\n')
data_size=$(wc -c <"$package/data.bin" | tr -d ' \t\r\n')
[ "$tagged_size" -gt "$data_size" ] || fail 'checkpoint data has no appended tag'
[ -z "$(find "$temp" -mindepth 1 -print -quit)" ] || fail 'checkpoint scratch data was not cleaned up'
[ ! -e "$home/Library/Application Support/Ardens/absim_cdef0123456789.save" ] || fail 'new checkpoint Ardens save was not removed'
[ -s "$home/Library/Application Support/Ardens/absim_feedface01234567.save" ] || fail 'unrelated concurrent save was removed'
[ "$(shasum -a 256 "$package/data.bin" | awk '{print $1}')" = "$before" ] || fail 'original data.bin changed'
[ -s "$package/cache-name" ] && [ -s "$package/cache-name-fast" ] || fail 'checkpoint run changed regular save guards'

rm -f "$home/Library/Application Support/Ardens/absim_feedface01234567.save"
run --fast --checkpoint demo >"$fixture/fast-checkpoint.out"
grep -q '/fast.elf' "$home/last-args" || fail 'fast checkpoint launch did not use fast.elf'
[ -z "$(find "$temp" -mindepth 1 -print -quit)" ] || fail 'fast checkpoint scratch files were not cleaned up'
[ ! -e "$home/Library/Application Support/Ardens/absim_cdef0123456789.save" ] || fail 'fast checkpoint save was not removed'
[ -s "$home/Library/Application Support/Ardens/absim_feedface01234567.save" ] || fail 'fast checkpoint removed an unrelated concurrent save'

rm -f "$home/Library/Application Support/Ardens/absim_feedface01234567.save"
if FAKE_FAIL=1 run --checkpoint demo >"$fixture/failed-checkpoint.out" 2>&1; then
    fail 'failed checkpoint launch returned success'
fi
[ -z "$(find "$temp" -mindepth 1 -print -quit)" ] || fail 'failed checkpoint scratch files were not cleaned up'
[ ! -e "$home/Library/Application Support/Ardens/absim_cdef0123456789.save" ] || fail 'failed checkpoint save was not removed'
[ -s "$home/Library/Application Support/Ardens/absim_feedface01234567.save" ] || fail 'failed checkpoint removed an unrelated concurrent save'

cp -f "$package/data.bin" "$fixture/original-data.bin"
printf x >>"$package/data.bin"
if run --check >"$fixture/tamper.out" 2>&1; then fail '--check accepted a changed data.bin'; fi
cp -f "$fixture/original-data.bin" "$package/data.bin"
if HOME="$home" TMPDIR="$temp" ARDENS=relative/path "$package/play.sh" >"$fixture/relative-ardens.out" 2>&1; then
    fail 'relative ARDENS override was accepted'
fi

if run --checkpoint '../blank' >"$fixture/invalid.out" 2>&1; then fail 'invalid checkpoint id was accepted'; fi
if run --checkpoint '' >"$fixture/empty.out" 2>&1; then fail 'empty checkpoint id was accepted'; fi
if run --checkpoint missing >"$fixture/missing.out" 2>&1; then fail 'missing checkpoint id was accepted'; fi
printf 'PASS: Open Bay launcher defaults, fast mode, hashes, cache guards, checkpoint isolation and cleanup\n'
