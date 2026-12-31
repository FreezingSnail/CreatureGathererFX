// Orchard study only. Read generated inputs without changing the game or its packer.
const fs=require('fs'),assert=require('node:assert/strict');
process.chdir(__dirname);
const read=p=>fs.readFileSync(p,'utf8'),game='../../../',study=game+'build/orchard-route/study/';
const cs=require('../../../data/json/creatures.json'),families=require('./accepted-families.json'),ledger=require('./quest-flags.json');
const {roster,captains,circuit}=JSON.parse(read('collectors.html').split('const {roster,icons,tiles,circuit,captains}=')[1].split(';\n')[0]);
const byName=new Map(cs.map(c=>[c.name,c.id]));
const species=n=>{assert(byName.has(n),n);return byName.get(n)};
const exclusive=['SugarGlass','BuoyBud','LilyStar','Carillon'];
const source=read(game+'fxdata/data/encounters.txt');
const rows=k=>source.split(k+'[] = {')[1].split('};')[0].trim().split('\n').map(l=>l.trim().replace(/,$/,'').split(',').map(Number));
const tables=rows('tables'),zones=rows('zoneDefs').filter(z=>z[0]+256*z[1]!==65535);
assert.equal(tables.length,55);
const regions=['Starter Town','Shellstone Bay','Huskfield Village','Dewcap Grove','Market City','Crystal Cavern','Fossil Grotto'];
const routes=['Meadow trails','Orchard Hills','River Forks','High Woods','Moss Hollow','Cliff Walk','Grotto approach'];
const mainland=read('encounters.md').split('\n').filter(l=>l.startsWith('| ')&&regions.includes(l.split('|')[1].trim())).map(line=>{
 const [,name,band,common,rare]=line.split('|').map(s=>s.trim());
 const names=s=>s.split(', ').map(n=>cs.find(c=>c.name.toLowerCase()===n.toLowerCase()).name);
 return [...names(common),...names(common),...names(rare)];
});
assert.equal(mainland.length,7);
const other=['Sunken Works','Rootheart','Reliquary'].flatMap(name=>[1,2,3,4].map(i=>name+' · '+i)).concat(['Tideway','Quartz Cut','Windward Shoals','Briar Isle','Gull Island','Crown Reef','Wreck Cove','Starfall Crater']);
const swaps={BuoyBud:'GlassGill',LilyStar:'FernPrint',SugarGlass:'HoneyPot',Carillon:'BoughBell'};
const draw=read(game+'fxdata/generated/rewards.txt').split('drawPair[] = {')[1].split('}')[0].split(',').map(Number);
const common=['Bell','Sponge','Dandelion','Acorn'];
const family=n=>{const i=draw[species(n)*2];return i<12?common[Math.floor(i/3)]:null};
const wild=tables.map((row,id)=>{
 const region=Math.floor(id/5),bias=id%5;
 let slots=id<35?mainland[region].slice():row.slice(0,10).map(i=>swaps[cs[i].name]||cs[i].name);
 // Immediate stations have no walking lure. Alias all four dormant offsets to the base.
 const label=id<35?regions[region]+' · '+routes[region]:other[id-35];
 const chunks=zones.filter(z=>id>=z[2]&&id<z[2]+z[3]).map(z=>z[0]+256*z[1]);
 assert.equal(slots.length,10);assert(slots.every(n=>!exclusive.includes(n)));
 const levels=(id<35?tables[id-bias]:row).slice(-2);
 return {id,label,levels,slots,ids:slots.map(species),chunks,alias:id<35&&bias?id-bias:null};
});
const live=wild.filter(r=>r.alias===null);
assert.equal(new Set(live.flatMap(r=>r.chunks)).size,zones.length);
const fields=read('README.md').split('\n').filter(r=>/^\| (Starter Pond|Shellstone Jetty|Reed Pool|Market Canal|Sheltered Inlet|Underground Lake|.+ · (Tide Fossil|Exposed Roots|Buried Workshop|Ancient Strata|Ammonite Bed)) \|/.test(r)).map(r=>{
 const [,site,lure,names]=r.split('|').map(s=>s.trim());return {site,lure,visitors:names.replaceAll('*','').split(', ')};
});
assert.equal(fields.length,16);
const direct=new Set(),lures=new Set(),stage=[];
const known=new Set(),acquire=(n,via)=>{species(n);assert(!exclusive.includes(n),n);if(via)direct.add(n);known.add(n)};
for(const [i,region] of regions.entries()){
 const w=live[i];
 w.slots.map(family).filter(Boolean).forEach(x=>lures.add(x));
 if(i===0)assert(common.every(k=>lures.has(k)));
 const open=new Set(regions.slice(0,i+1));
 let size;
 do{
  size=known.size+lures.size;
  for(const s of families.stations)if(open.has(s.region)&&lures.has(s.lure)){
   s.visitors.forEach(n=>acquire(n,true));
   if(s.draw){assert(s.visitors.includes(s.draw));lures.add(s.reward)}
  }
  if(i===6)for(const f of fields)if(lures.has(f.lure))f.visitors.forEach(n=>acquire(n,true));
  for(const e of families.evolutions)if(known.has(e.source))acquire(e.target,false);
 }while(known.size+lures.size!==size);
 stage.push([...lures]);
}
assert.equal(lures.size,14);assert.equal(known.size,124);assert.equal(direct.size,99);
for(const e of families.evolutions)if(e.evolutionOnly)assert(!direct.has(e.target));
const claims=ledger.rows.filter(q=>q.kind==='Companions');
assert.deepEqual(claims.map(q=>q.reward).sort(),exclusive.slice().sort());
assert.equal(new Set([...known,...exclusive]).size,128);
const guards=roster.filter(r=>['Route','Treasure'].includes(r.role));
const chestRows={'fitter-ada':0,'mate-lin':2,'deckhand-ari':4,'keeper-len':5,'picker-moss':7,'ranger-gil':8,'forager-nel':9,'ranger-eda':11,'scribe-ren':12,'surveyor-bo':14,'monk-teo':16,'curator-lux':17};
const chestData=[...read(game+'src/engine/world/TreasureData.hpp').matchAll(/\{(\d+), (\d+), (\d+)\}/g)].map(m=>m.slice(1).map(Number));
assert.equal(chestData.length,28);
const scores=require('./guardian-results.json');
assert.equal(guards.length,21);assert.equal(new Set(Object.values(chestRows)).size,12);
for(const r of guards){
 assert(scores[r.key]);
 if(r.role==='Treasure'){
  const row=chestRows[r.key],reward=r.reward.split(' · ')[1];
  assert(chestData[row]&&[...lures,'Tonic','Salve','Elixir'].includes(reward),r.key);
 }
}
// Proposed world-bit allocation. Keep assigned cartridge flags and chest rows separate.
const flags=Object.fromEntries([...read(game+'fxdata/generated/flags.hpp').matchAll(/uint16_t (flag_\w+) = (\d+);/g)].map(m=>[m[1],+m[2]]));
const awards=ledger.rows.filter(r=>r.kind==='Challenges').map(q=>'club_'+q.code)
 .concat(captains.map(k=>'stamp_'+k),circuit.map(k=>'master_claim_'+k),captains.map(k=>'rematch_claim_'+k));
const finds=['compass','feather','petrified_seed','ancient_fang','forgotten_idol','pocketwatch'];
const proposed=ledger.keys.filter(k=>k.type==='New').map(k=>k.key)
 .concat(awards,finds,['rod','ancient_hook','starter_low','starter_high','kept_old_seed','kept_moonbloom','kept_scale']);
const ids=Object.fromEntries(proposed.map((key,i)=>[key,48+i]));
assert.equal(new Set([...Object.values(flags),...Object.values(ids)]).size,Object.keys(flags).length+proposed.length);
assert(Math.max(...Object.values(ids))<256);
const chests=Object.fromEntries(Array.from({length:6},(_,i)=>['r'+i,28+i]));
for(const q of ledger.rows)for(const step of q.steps){
 const bank=step.type==='Saved'?flags:step.type==='Chest'?chests:ids;
 assert(Object.hasOwn(bank,step.key),step.key);
 if(step.type==='Saved')assert.equal(step.id,bank[step.key]);
}
const story=ledger.rows.filter(r=>r.kind==='Story').map(r=>r.code);
const dependencies={bell:['boats'],seed:['roots'],ciderglass:['orchard'],harborlight:['boats'],nightbloom:['roots'],bellsong:['voice']};
const quests=ledger.rows.map(q=>{
 const i=story.indexOf(q.code);
 return {...q,requires:i>0?[story[i-1]]:dependencies[q.code]||[],award:q.kind==='Challenges'?ids['club_'+q.code]:null};
});
const complete=new Set();
for(let pass=0;pass<quests.length;pass++)for(const q of quests)
 if(q.requires.every(k=>complete.has(k)))complete.add(q.code);
assert.equal(complete.size,38);
for(const q of claims){
 assert.equal(q.steps.at(-1).key,q.code+'_claimed');
 assert.equal(q.steps.at(-2).key,q.code+'_lure');
}
const guide=Object.fromEntries(regions.map((r,i)=>[r,live[i].slots.map(n=>[n,family(n),draw[species(n)*2+1]]).filter(a=>a[1])]));
function packed(path,key){
 return read(game+'fxdata/generated/'+path+'.txt').split(key+'[] = {')[1].split('}')[0].split(',').map(Number);
}
const cash=packed('arenaBouts','rows').filter((_,i)=>i%4===1);
assert.deepEqual(cash,[20,30,60]);
assert.deepEqual(packed('rewards','healItem'),[0,1]);
assert.deepEqual(packed('rewards','healCount'),[1,1]);
assert.deepEqual(packed('shops','rows').slice(0,12),[0,0,0,10,0,0,1,20,0,0,2,35]);
const prices=packed('shops','rows'),currentShop={};
for(let i=0;i<prices.length;i+=4){
 const [store,kind,id,price]=prices.slice(i,i+4);
 assert.equal(store,0);
 const name=kind?common[Math.floor(id/3)]+' · '+['Crude','Fine','Pure'][id%3]:['Tonic','Salve','Elixir'][id];
 currentShop[name]=price;
}
assert.deepEqual(read(game+'data/consumables.csv').split('\n').filter(l=>l.includes(',Heal,')).map(l=>+l.split(',')[2]),[16,32,64]);
const bonus=['Pearl','Honeycomb','Quartz','Elixir ×2','Crystal Resonator'];
const supplyRows={1:'Remedy',6:'Herb',10:'Nectar',15:'Crystal',26:'Essence'};
const shop={'Tonic':5,'Salve':10,'Elixir':20,'Bell':5,'Sponge':5,'Dandelion':5,'Acorn':5};
const rooms=['Tonic ×2','Salve','Elixir','Old Seed + Brush','Scale + Hook','Moonbloom'];
const wildWin={script:'on wild_win; xp;',items:[],coins:0};
const rests=require('../../../maps/world_map.json').scripts.filter(r=>r.script.includes('on face; heal;')).map(r=>[r.x,r.y]);
const plan={wildWin,rests,bonus,supplyRows,wild,guide,stage,fields,shop,currentShop,cash,rooms,chestRows,ids,chests,quests};
fs.writeFileSync('world-plan.json',JSON.stringify(plan,null,2)+'\n');
console.log(zones.length,'chunks',live.length,'active tables',known.size,'ordinary species',complete.size,'quests',proposed.length,'proposed bits');
const {icons}=JSON.parse(read('collectors.html').split('const {roster,icons,tiles,circuit,captains}=')[1].split(';\n')[0]);
const html=read('world-template.html').replace('@DATA@',()=>JSON.stringify({wild:live,stage,guide,regions,guards,scores,chestRows,chestData,rooms,shop,currentShop,cash,quests,ids,chests,icons,fields,labels:read('world-notes.html')}));
fs.writeFileSync('world-review.html',html);
if(fs.existsSync(study)){
 fs.writeFileSync(study+'world-review.html',html.replace('href="README.md"','href="index.html#walk"'));
 for(const file of ['questbook.html','quest-flags.html','quest-flags.json']){
  fs.writeFileSync(study+file,read(file).replace('href="README.md"','href="index.html#walk"').replace('href="quests.md"','href="world-review.html#quests"'));
 }
 const map=read(study+'index.html');
 if(!map.includes('href="world-review.html"'))fs.writeFileSync(study+'index.html',map.replace('<a href="collectors.html">','<a href="world-review.html">World review</a><a href="collectors.html">'));
}
