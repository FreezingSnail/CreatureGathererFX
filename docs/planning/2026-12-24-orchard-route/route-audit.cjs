// Run in the Orchard planning directory with the local walkable study present.
const fs=require('fs'),vm=require('vm'),assert=require('node:assert/strict');
const study=__dirname+'/../../../build/orchard-route/study/';
process.chdir(study);
const map=require('../../../maps/world_map.json');
const check=fs.readFileSync('verify.cjs','utf8');
const code=check.slice(check.indexOf('const els='),check.indexOf('vm.runInContext(js,scope);'))+'vm.runInContext(js,scope);return scope';
const scope=new Function('fs','vm','assert',code)(fs,vm,assert);
const run=src=>vm.runInContext(src,scope);
const view=run('({frames:Object.keys(frames),links:{...stairs,...entrances,...exits},residents:residents.map(p=>[p.u,p.v]),sites:entrancesAll.map(t=>[t.name,t.site,t.approach]),habitats:Object.keys(habitatGate),rooms:entrancesAll.reduce((n,t)=>n+t.rooms.length,0)})');
const walkable=new Set([...fs.readFileSync('../../../maps/tiles.tsx','utf8').matchAll(/<tile id="(\d+)">([^]*?)<\/tile>/g)].filter(m=>m[2].includes('name="walkable" type="bool" value="true"')).map(m=>+m[1]+1));
const ground=new Set(map.tiles.flatMap((row,y)=>row.flatMap((t,x)=>walkable.has(t)?[[x,y].join()]:[])));
const start=map.npcs.find(n=>n.script==='@start'),origin=[start.x,start.y].join();
const demos=new Set(view.frames),coords=t=>[t.x,t.y].join();
for(const t of map.trainers.concat(map.npcs.filter(n=>n!==start)))ground.delete(coords(t));
for(const p of view.residents)demos.delete(String(p));
const flags=['beta','shellstone','huskfield','dewcap','market','crystal','fossil'].map(k=>'flag_'+k+'_complete');
const warps={};
for(const s of map.scripts.filter(s=>s.script.startsWith('on stand;'))){
 const m=s.script.match(/(?:if (\w+) )?warp (\d+) (\d+);/);
 if(m)warps[coords(s)]={gate:m[1],end:m.slice(2).join()};
}
const dirs=[[1,0],[0,1],[-1,0],[0,-1]];
function neighbors(k){const [x,y]=k.split(',').map(Number);return dirs.map(([u,v])=>[x+u,y+v].join())}
function reach(n,locked=[],studyOnly=false,cacheOpen=false){
 const cells=studyOnly?demos:ground,open=new Set(flags.slice(0,n)),seen=new Set([origin]),back=new Map(),used=new Set(),queue=[origin];
 if(cacheOpen)open.add('flag_lighthouse_cache_open');
 for(const tile of queue)for(const z of neighbors(tile)){
  if(locked.includes(z))continue;
  const w=studyOnly?view.links[z]&&{end:String(view.links[z])}:warps[z];
  if(!cells.has(z)&&!(studyOnly&&w))continue;
  const dest=w&&(!w.gate||open.has(w.gate))?w.end:z;
  if(dest!==z)used.add(z);
  if(!back.has(dest))back.set(dest,new Set());back.get(dest).add(tile);
  if(!seen.has(dest)){seen.add(dest);queue.push(dest)}
 }
 const rev=[origin],safe=new Set(rev);
 for(const k of rev)for(const p of back.get(k)||[])if(!safe.has(p)){rev.push(p);safe.add(p)}
 return {n,seen,safe,used,adj:k=>neighbors(k).some(p=>seen.has(p)),returnable:k=>neighbors(k).some(p=>safe.has(p))};
}
const paths=Array.from({length:8},(_,i)=>reach(i)),preview=reach(7,[],true);
const {roster}=JSON.parse(fs.readFileSync(__dirname+'/collectors.html','utf8').split('const {roster,icons,tiles,circuit,captains}=')[1].split(';\n')[0]);
const guards=roster.filter(r=>r.role==='Route'||r.role==='Treasure'||r.role==='Captain');
const order=[
 [1,['intake-kit','pumpkeeper-sol','keeper-mae'],[['21,115','28,115'],['31,124'],['23,216']]],
 [3,['scout-ivy','warden-ash','keeper-elm'],[['82,111'],['68,184'],['71,215']]],
 [6,['warden-paz','guard-rae','keeper-noa'],[['122,124'],['140,124'],['111,165']]]
];
const plan=require('./world-plan.json');
const chests=[...fs.readFileSync('../../../src/engine/world/TreasureData.hpp','utf8').matchAll(/\{(\d+), (\d+), (\d+)\}/g)].map(m=>m.slice(1,3).join());
const sameSize=p=>assert.equal(p.safe.size,p.seen.size,'One-way trap at checkpoint '+p.n);
const earliest=(test)=>paths.findIndex(test);
for(const p of [...paths,preview])sameSize(p);
for(let i=1;i<=7;i++)sameSize(reach(i,[],false,true));
const expected=[1,3,6,1,5,0,2,3,4,7,7];
for(const [i,[name,site,at]] of view.sites.entries()){
 assert.equal(earliest(p=>p.seen.has(String(at))),expected[i],name);
 assert(preview.safe.has(String(at)),name);
 assert(neighbors(String(site)).includes(String(at)));
 if(i>=3)assert(!ground.has(String(site))&&!warps[site],name+' now has a mapped entrance, update the audit');
}
assert.equal(view.rooms,30);
for(const t of roster)assert(paths[7].adj(coords(t))&&preview.adj(coords(t)),t.key);
for(const z of view.residents)assert(preview.adj(String(z))&&paths[7].adj(String(z)),String(z));
const recoveries=map.scripts.filter(s=>s.script==='on face; heal; say {Party rested};');
for(const [i,t] of guards.filter(t=>t.role==='Captain').entries()){
 assert.equal(earliest(p=>p.adj(coords(t))),i,t.key);
 assert(recoveries.some(r=>earliest(p=>p.adj(coords(r)))===i),'No new rest before '+t.key);
}
for(const [n,keys,cuts] of order){
 const goal=cuts.at(-1)[0];
 for(let i=0;i<=3;i++){
  // Earlier victories may leave forward stairs open. A bonus warp cannot skip the next guard.
  const p=reach(7,cuts.slice(i).flat(),false,true);
  sameSize(p);
  assert.equal(p.used.has(goal),i===3);
  for(const [j,k] of keys.entries())assert.equal(p.adj(coords(roster.find(t=>t.key===k))),j<=i);
 }
 const area=roster.find(t=>t.key===keys[0]).area;
 const stages=Array.from({length:4},(_,i)=>reach(n,[...view.habitats,...cuts.slice(i).flat()]));
 for(const [i,p] of stages.entries()){
  sameSize(p);
  for(const [j,k] of keys.entries()){
   const t=roster.find(r=>r.key===k);
   assert.equal(p.adj(coords(t)),j<=i,'Gate order '+k+' stage '+i);
   for(const tile of cuts[j])assert.equal(p.used.has(tile),j<i,tile);
  }
 }
 for(const t of guards.filter(t=>t.area===area&&t.role==='Treasure')){
  const chest=chests[plan.chestRows[t.key]];
  const gate=stages.findIndex(p=>p.adj(coords(t)));
  assert(gate>=0&&preview.adj(chest),t.key);
  assert.equal(stages.findIndex(p=>p.adj(chest)),gate,'Cache in a different floor band from '+t.key);
 }
 console.log(area,'ordered gate and cache checks passed');
}
for(const tile of view.habitats){
 assert(paths[7].used.has(tile));
 assert(!reach(7,view.habitats).seen.has(warps[tile].end));
}
// Simulate a reset from a modified state in every study room including the seal hub.
// verify.cjs below separately solves and replays the puzzles using actual player inputs.
run(`
for(const t of entrancesAll){
 enterRoom(t);
 for(let i=0;i<t.rooms.length;i++){
  stage=i;inBonus=!t.item&&i===t.rooms.length-1;restartRoom();
  const state=()=>JSON.stringify([hero,boxesInRoom,progress,opened]);
  const original=state();hero=[0,0];boxesInRoom=[];progress=999;opened=!opened;
  el('retry').onclick();assert.equal(state(),original,t.name+' '+stage);
 }
 el('back').onclick();assert(!vault.open);assert(same([x,y],t.approach));
}
`);
require('child_process').execFileSync(process.execPath,['verify.cjs'],{stdio:['ignore','ignore','inherit']});
console.log('Reachable and returnable positions by completed captain count 0–7:',paths.map(p=>p.safe.size).join(', '));
console.log('Study',preview.safe.size,'positions,',view.sites.length,'approaches,',view.rooms,'room layouts,',roster.length,'collectors,',view.residents.length,'residents. Study replay passed.');
