// Inspect the actual packed scratch cartridge, including move masks and AI rates.
const fs=require('node:fs'),assert=require('node:assert/strict');
const read=p=>fs.readFileSync(p,'utf8');
const data=fs.readFileSync('dist/fxdata-data.bin'),header=read('src/fxdata.h');
const at=(name,h=header)=>parseInt(h.split(name+' = 0x')[1].split(';')[0],16);
const bytes=(start,n)=>Array.from(data.subarray(start,start+n));
const {roster}=JSON.parse(read(__dirname+'/collectors.html').split('const {roster,icons,tiles,circuit,captains}=')[1].split(';\n')[0]);
const cs=JSON.parse(read('data/json/creatures.json'));
const first=[...roster].sort((a,b)=>a.key<b.key?-1:1);
const opponents=first.concat(first.filter(r=>r.rematch));
assert.equal(opponents.length,104);
opponents.forEach((r,i)=>{
 const re=i>=97,team=re?r.rematch:r.team,kits=re?r.rematchKits:r.kits;
 const expected=team.flatMap(([n,l],j)=>[cs.find(c=>c.name===n).id,l,kits[j].reduce((m,t)=>m|1<<['spirit','water','earth','fire','plant'].indexOf(t),0)]);
 while(expected.length<9)expected.push(0);
 assert.deepEqual(bytes(at(i?'opponent_seed_'+i:'opponent_seeds'),9),expected,r.key+' row '+i);
 const ai=['random','reader','frequency'].indexOf((re?r.rematchProfile:r).persona);
 assert.equal(data[at('duelTrainerPersona')+i],ai,r.key);
 assert.equal(data[at('duelTrainerRate')+i],[0,25,50][ai],r.key);
});
const {wild,shop}=require('./world-plan.json');
let count=0;
for(const w of wild.filter(t=>t.alias===null))for(const id of w.chunks){
 assert.deepEqual(bytes(at('encounter_rows')+id*16,14),[...w.ids,...w.levels,0,1],'chunk '+id);
 count++;
}
assert.equal(count,496);
const shops=header.split('namespace Shops')[1];
assert.equal(data[at('count',shops)],7);
assert.deepEqual(bytes(at('rows',shops),28),Object.values(shop).flatMap((price,i)=>[0,+(i>2),[0,1,2,2,5,8,11][i],price]));
assert.deepEqual(bytes(at('scripts')+2049*128,2),[13,0]);
const boxScripts=JSON.parse(read('maps/world_map.json')).scripts.filter(s=>/station [0-6];/.test(s.script));
assert.equal(boxScripts.length,7);
const timed=boxScripts.filter(s=>s.script.includes(' busy ')).length;
assert(timed===0||timed===7);
assert.equal(fs.readFileSync('fxdata/generated/text.bin').readUInt16LE(),timed?579:578);
const vm=read('src/vm/ScriptVM.cpp');
const masks=Array.from(vm.matchAll(/gameState.flags\[0\] & (0x\w+)\) == (0x\w+) &&\s+\(gameState.flags\[1\] & (0x\w+)\) == (0x\w+)/g),m=>m.slice(1).map(Number));
if(vm.includes('bool allCaptainsCleared()')){
 assert.equal(masks.length,1);
 for(const op of ['IfAllCaptains','IfAllCaptainsNotDefeated']){
  const body=vm.split('case EventOpcode::'+op+':')[1].split('break;')[0];
  assert.match(body,/passes = allCaptainsCleared\(\)/);
 }
}else assert.equal(masks.length,2); // Original sizing trial inlined both checks.
const bits=first.filter(r=>r.rematch).map(r=>{
 const t=JSON.parse(read('maps/world_map.json')).trainers.find(t=>t.key===r.key);
 const flag=t.stages.find(s=>s.key==='first').battle.win.set[0];
 return Number(read('src/flags/flags.hpp').split(' '+flag+' = ')[1].split(';')[0]);
});
for(let flags=0;flags<65536;flags++)for(const [a,b,c,d] of masks)
 assert.equal((flags&a)===b&&((flags>>8)&c)===d,bits.every(i=>!!(flags&(1<<i))));
console.log('Verified 104 teams and AI profiles, 496 encounter chunks, 7 prices, XP-only wild_win and both seven-captain masks over 65,536 flag states');
const pages=fs.readFileSync('fxdata/generated/text.bin');
const liveTrainers=JSON.parse(read('maps/world_map.json')).trainers;
const refusalIndex=new Set();
let gates=0;
for(const [id,r] of opponents.entries()){
 if(id<97&&r.role!=='Master')continue;
 const {x,y}=liveTrainers.find(t=>t.key===r.key);
 const offset=at('scripts')+((y>>2)*32+(x>>3))*128;
 const chunk=data.subarray(offset,offset+128);
 const i=chunk.indexOf(Buffer.from([2,x,y]));
 assert(i>=0,r.key);
 const body=chunk.subarray(i+4,i+4+chunk[i+3]);
 const a=body.indexOf(Buffer.from([29,2,8,id]));
 const b=body.indexOf(Buffer.from([31,id,2,8,id]));
 assert(a>=0||b>=0,r.key);
 if(r.role==='Master'){
  assert(a>=0);
  assert.deepEqual([...body.subarray(a+4,a+6)],[1,1]);
  refusalIndex.add(body.readUInt16BE(a+6));
 }
 gates++;
}
assert.equal(gates,15);
assert.equal(refusalIndex.size,1);
const page=2+2*pages.readUInt16LE()+pages.readUInt16LE(2+2*[...refusalIndex][0]);
assert.equal(pages.subarray(page+2,page+38).toString().trim().replace(/ +/g,' '),'Beat all seven captains first!');
console.log('All 15 Expert battle entry points have a packed guard. All eight masters share one refusal.');
