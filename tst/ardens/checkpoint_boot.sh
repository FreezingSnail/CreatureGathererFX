#!/bin/bash
# From CreatureGathererFX, pass the path to an unpacked review build.
set -euo pipefail
review=$(cd "${1:?supply the review directory}" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
nm=${AVR_NM:-$(command -v avr-nm || find "$HOME/Library/Arduino15/packages" -path '*/bin/avr-nm' -print -quit)}
(cd "$review" && shasum -a 256 -c build.sha256 >/dev/null)
"$nm" -S "$review/game.elf" >"$out/symbols"
python3 - "$review" "$out/symbols" >"$out/inputs" <<'PY'
import hashlib, json, pathlib, sys
root = pathlib.Path(sys.argv[1])
catalog = json.loads((root / "checkpoints/catalog.json").read_text())
def verify(file, size, digest):
    data = (root / file).read_bytes()
    if len(data) != size or hashlib.sha256(data).hexdigest() != digest:
        sys.exit(f"catalog mismatch for {file}")
verify("data.bin", catalog["fxdata_bytes"], catalog["fxdata_sha256"])
rows = catalog["checkpoints"]
if len(rows) != catalog["checkpoint_count"] or len({r["save"] for r in rows}) != len(rows):
    sys.exit("missing or duplicate save")
symbols = pathlib.Path(sys.argv[2]).read_text().splitlines()
symbol, = [line.split() for line in symbols if line.endswith(" gameState")]
if int(symbol[1], 16) != 4:
    sys.exit("review the GameState layout before using this probe")
print(int(symbol[0], 16) - 0x800000)
for row in rows:
    path = pathlib.Path("checkpoints") / row["save"]
    verify(path, catalog["save_bytes"], row["save_sha256"])
    print(path, row["x"], row["y"])
PY
a="${ARDENS_SOURCE:-$HOME/code/arduboy/Ardens}"
# Use the existing CMake Unix Makefiles build's ABI and dependencies.
# Rebase include paths if the build tree has moved since configuration.
old=$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$a/build/CMakeCache.txt")
flags=$(sed -nE 's/^CXX_(DEFINES|INCLUDES|FLAGS) = //p' \
    "$a/build/CMakeFiles/ardensdebuggerlib.dir/flags.make" | sed "s|$old|$a|g")
libs=$(sed 's/^.*-o integration_tests  *//' "$a/build/CMakeFiles/integration_tests.dir/link.txt")
src="$PWD/tst/ardens/checkpoint_boot.cpp"
(cd "$a/build" && c++ $flags "$src" -o "$out/boot" $libs)
(cd "$review" && "$out/boot" <"$out/inputs")
