#!/bin/bash
# Scratch-only shipping-profile comparison. No uploads or production edits.
set -eu
study=$(cd "$(dirname "$0")" && pwd -P)
root=$(cd "$study/../../.." && pwd -P)
cd "$root"
export CGFX_TOOLS="${CGFX_TOOLS:-$root/../CreatureGathererTools/target/debug/cgfx-tools}"
export CGFX_TOOLS="$(tools/resolve-cgfx-tools.sh .)"
dir=$(mktemp -d "${TMPDIR:-/tmp}/orchard-sizing.XXXXXX")
echo "Trial logs and copied sketch in $dir"
mkdir "$dir/CreatureGathererFX"
cp -R ./*.ino ./*.json ./*.toml Makefile src maps data images fxdata tools dist tst "$dir/CreatureGathererFX/"
cd "$dir/CreatureGathererFX"
touch ../.orchard-trial
cp -R data ../base-data
cp maps/world_map.json ../world.json
cp fxdata/data/encounters.txt ../encounters.txt
cp src/vm/ScriptVM.cpp ../original-vm.cpp
for stage in 0 1 2 3 4 5 6; do
  if [ "$stage" != 0 ]; then node "$study/size-trial.cjs" "$stage"; fi
  make gen-data
  "$CGFX_TOOLS" --project cgfx-project.json --pack --layout fxlayout.toml
  make ram AUDIO=1 >"../ram$stage.log" 2>&1 || { tail -20 "../ram$stage.log"; exit 1; }
  echo "Stage $stage"
  grep -E '^RAM_(FLASH_BYTES|STATIC_BYTES)' "../ram$stage.log"
  wc -c dist/fxdata-data.bin dist/fxdata.bin
  cp build/CreatureGathererFX.ino.elf "../step$stage.elf"
  cp dist/fxdata.bin "../step$stage.bin"
done
node "$study/trial-check-packed.cjs"
