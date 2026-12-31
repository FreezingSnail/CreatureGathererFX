#!/bin/bash
# Run inside the scratch sketch after size-trial.sh stage 6.
set -eu
test -f ../.orchard-trial
study=$(cd "$(dirname "$0")" && pwd -P)
tools=$(cd "$study/../../../../CreatureGathererTools" && pwd -P)
mkdir ../compiler
cp -R "$tools"/{Cargo.toml,Cargo.lock,crates,src-tauri} ../compiler/
(
 cd ../compiler
 python3 - <<'PY'
from pathlib import Path
p=Path("crates/core/src/trainers.rs")
s=p.read_text()
i=s.index("pub const CAPTAIN_COMPLETE_FLAGS")
j=s.index("];",i)+2
old=s[i:j]
assert old.count('"flag_reliquary_complete"')==1
p.write_text(s[:i]+old.replace('CAPTAIN_COMPLETE_FLAGS','PINNED_XP_FLAGS')+'\n'+old.replace('flag_reliquary_complete','flag_beta_complete')+s[j:])
p=Path('crates/core/src/script/event.rs')
s=p.read_text()
assert s.count('crate::trainers::CAPTAIN_COMPLETE_FLAGS')==1
p.write_text(s.replace('crate::trainers::CAPTAIN_COMPLETE_FLAGS','crate::trainers::PINNED_XP_FLAGS'))
PY
 cargo build --locked --offline -p cgfx-core --bin cgfx-tools >../cargo.log 2>&1 || { tail -18 ../cargo.log; exit 1; }
)
export CGFX_TOOLS="$(cd ../compiler && pwd -P)/target/debug/cgfx-tools"
node "$study/size-trial.cjs" 6
node <<'JS'
const fs=require('fs'),file='maps/world_map.json',map=JSON.parse(fs.readFileSync(file,'utf8'));
let count=0;
for(const t of map.trainers)for(const s of t.stages)if(s.when?.set?.length===7){
 s.when.set=s.when.set.map(k=>k==='flag_reliquary_complete'?'flag_beta_complete':k).sort();
 ++count;
}
require('assert/strict').equal(count,15);
fs.writeFileSync(file,JSON.stringify(map));
JS
make gen-data
"$CGFX_TOOLS" --project cgfx-project.json --pack --layout fxlayout.toml
make ram AUDIO=1 >../ram7.log 2>&1 || { tail -20 ../ram7.log; exit 1; }
grep -E '^RAM_(FLASH_BYTES|STATIC_BYTES)' ../ram7.log
wc -c dist/fxdata-data.bin dist/fxdata.bin
node "$study/trial-check-packed.cjs"
