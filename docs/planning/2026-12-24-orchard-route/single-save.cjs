// Run from any directory with node single-save.cjs [--trace]. Read-only study.
const fs=require('node:fs'), assert=require('node:assert/strict');
const src=file=>fs.readFileSync(__dirname+'/../../../'+file,'utf8');
const {stations,evolutions}=require('./accepted-families.json');
const plan=require('./world-plan.json');
const species=require('../../../data/json/creatures.json').map(c=>c.name);
const capacity=Number(src('src/save/StoreRecord.hpp').match(/STORE_CAPACITY = (\d+)/)[1]);
const choices=Number(src('src/engine/world/LureZone.hpp').match(/BOX_OFFER_CHOICES = (\d+)/)[1]);
const defaults=src('fxdata/generated/rewards.txt').match(/offerSpecies\[\] = \{ ([^}]+)/)[1];
const starters=defaults.split(',').slice(0,3).map(n=>species[Number(n)]);
const commons=new Map(plan.guide['Starter Town'].filter(([n,,chance])=>chance>0&&plan.wild[0].slots.includes(n)).map(([n,l])=>[l,n]));
const quests=plan.quests.filter(q=>q.kind==='Companions');
const outgoing=new Map(evolutions.map(e=>[e.source,e]));
const parent=new Map(evolutions.map(e=>[e.target,e.source]));
const sites=[...stations,...plan.fields];
assert.equal(commons.size,4);
assert.equal(quests.length,4);
assert.equal(outgoing.size,evolutions.length);
assert.equal(parent.size,evolutions.length);
assert(stations.every(s=>s.visitors.length<=choices));
function closure(limit){
 const found=new Set(sites.flatMap(s=>s.visitors.slice(0,limit)));
 for(const s of found)if(outgoing.has(s))found.add(outgoing.get(s).target);
 for(const q of quests){assert(!found.has(q.reward));found.add(q.reward)}
 return species.filter(s=>!found.has(s));
}
assert.deepEqual(closure(Infinity),[]);
console.log('Missing with a fixed three-entry field menu:',closure(choices).join(', '));
const inventoryPath=new Map();
for(const [lure,wild] of commons)inventoryPath.set(lure,['GATHER '+wild+' in Starter Town → '+lure]);
for(let i=0;i<stations.length;i++)for(const s of stations){
 if(!s.draw||!inventoryPath.has(s.lure))continue;
 assert(s.visitors.includes(s.draw));
 const path=[...inventoryPath.get(s.lure),'DRAW '+s.draw+' at '+s.region+' with '+s.lure+' → '+s.reward];
 if(path.length<(inventoryPath.get(s.reward)?.length??Infinity))inventoryPath.set(s.reward,path);
}
assert.equal(inventoryPath.size,14);
const tools=s=>s.region?[]:s.site.includes(' · ')?['r3']:s.site==='Sheltered Inlet'?['rod','r4']:['rod'];
const routes=new Map();
for(const s of sites){
 assert(inventoryPath.has(s.lure));
 for(const n of s.visitors){
  assert(species.includes(n));
  if(!routes.has(n)||inventoryPath.get(routes.get(n).lure).length>inventoryPath.get(s.lure).length)routes.set(n,s);
 }
}
for(const e of evolutions){
 assert.equal(routes.has(e.target),!e.evolutionOnly);
 assert(e.level<=24);
}
assert.equal(routes.size,99);
function run(starter){
 const owned=new Set(),store=[],events=new Set(),claimed=new Set(),trace=[];
 let draws=0,gathers=0,steps=0;
 function keep(n){
  const s=routes.get(n);
  assert(s,n);
  assert(store.length<capacity);
  for(const key of tools(s))assert(events.has(key),key);
  const path=inventoryPath.get(s.lure);
  // Each independent path starts empty, exchanges one unit for one unit,
  // and spends the last unit on KEEP. No shop, chest lures or stockpile.
  gathers++;draws+=path.length-1;
  trace.push(...path,'KEEP '+n+' at '+(s.region||s.site)+' with '+s.lure);
  store.push(n);owned.add(n);
  return store.length-1;
 }
 function evolve(index,target){
  const e=outgoing.get(store[index]);
  assert.equal(e.target,target);
  steps++;store[index]=target;owned.add(target);
  trace.push('RAISE '+e.source+' → '+target+' at Lv '+e.level);
 }
 store.push(starter);owned.add(starter);trace.push('Choose '+starter);
 for(const n of starters)if(n!==starter)keep(n);
 assert(starters.every(n=>store.includes(n)));
 // Three occupied slots, all from Starter Town. Frontier slots are the
 // highest local wild levels. Train the trio before reserving the bench.
 for(const [i,cap] of [9,11,13,15,17,19,21].entries()){
  assert(cap<=plan.wild[i*5].levels[1]+6);
  for(let j=0;j<3;j++)while(outgoing.get(store[j])?.level<=cap)evolve(j,outgoing.get(store[j]).target);
 }
 trace.push('Assume campaign traversal and victories. Revisit all stations after the seventh win.');
 // Verify permanent tool sources and the exclusive claim prerequisites.
 assert(plan.rooms[3].includes('Brush')&&plan.rooms[4].includes('Hook'));
 assert.equal(plan.chests.r3,31);assert.equal(plan.chests.r4,32);
 const collectors=JSON.parse(fs.readFileSync(__dirname+'/collectors.html','utf8').split('const {roster,icons,tiles,circuit,captains}=')[1].split(';\n')[0]);
 assert.match(collectors.roster.find(r=>r.key==='angler-kit').reward,/Rod/i);
 const milestones=['rod','r3','r4','r5','sprouts','presses','flag_signal_bell','flag_heartseed','voice_p17','echo_pearl','b2'];
 for(const k of milestones){events.add(k);trace.push('Credit '+k)}
 for(const s of sites)assert(tools(s).every(k=>events.has(k)));
 const chain=n=>{
  if(routes.has(n))return [n];
  assert(parent.has(n),n);
  return [...chain(parent.get(n)),n];
 };
 function collect(n,finish){
  const [direct,...rest]=chain(n);
  const index=keep(direct);
  for(const to of rest)evolve(index,to);
  if(finish)while(outgoing.get(store[index])?.evolutionOnly)evolve(index,outgoing.get(store[index]).target);
 }
 // Fill history first. Each mandatory trained family uses one stable slot.
 for(const n of routes.keys())if(!owned.has(n))collect(n,true);
 assert.equal(owned.size,124);
 for(const q of quests){
  const keys=q.steps.map(s=>s.key),issue=keys.at(-2),claim=keys.at(-1);
  assert(q.requires.every(k=>plan.quests.some(t=>t.code===k&&t.kind==='Story')));
  assert(keys.slice(0,-2).every(k=>events.has(k)));
  assert(issue in plan.ids&&claim in plan.ids);
  events.add(issue);
  function offer(site,space,writable){
   if(!events.has(issue)||claimed.has(claim)||site!==q.code||!space||!writable)return false;
   assert(store.length<capacity);store.push(q.reward);owned.add(q.reward);claimed.add(claim);
   return true;
  }
  const before=store.length;
  for(const args of [['wrong',true,true],[q.code,false,true],[q.code,true,false]])assert(!offer(...args));
  assert.equal(store.length,before);
  assert(offer(q.code,true,true));assert(!offer(q.code,true,true));
  trace.push(q.steps.at(-1).label);
 }
 assert.equal(owned.size,species.length);
 const history={slots:store.length,gathers,draws,evolutions:steps};
 // Rebuild consumed earlier forms in reverse depth and bench immediately.
 for(const n of species.slice().sort((a,b)=>chainDepth(b)-chainDepth(a)))if(!store.includes(n))collect(n,false);
 function chainDepth(n){return parent.has(n)?1+chainDepth(parent.get(n)):0}
 assert.equal(store.length,capacity);assert.deepEqual(new Set(store),new Set(species));
 console.log(starter,{history,simultaneous:{slots:store.length,gathers,draws,evolutions:steps}});
 if(process.argv.includes('--trace')&&starter===starters[0])console.log(trace.join('\n'));
}
for(const starter of starters)run(starter);
