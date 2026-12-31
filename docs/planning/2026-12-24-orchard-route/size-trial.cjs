// Run only in the disposable copy created by size-trial.sh.
const fs=require('fs'),assert=require('assert/strict');
assert(fs.existsSync('../.orchard-trial')&&fs.realpathSync('.')!==fs.realpathSync(__dirname+'/../../..'));
const read=p=>fs.readFileSync(p,'utf8'),write=(p,s)=>fs.writeFileSync(p,s);
const {wild,shop}=require('./world-plan.json');
const {roster,captains}=JSON.parse(read(__dirname+'/collectors.html').split('const {roster,icons,tiles,circuit,captains}=')[1].split(';\n')[0]);
const cs=JSON.parse(read('data/json/creatures.json'));
const map=JSON.parse(read('../world.json'));
const step=Number(process.argv[2]);
if(step>=1){
 const event=map.scripts.find(s=>s.script==='on wild_win; heals; xp;');
 assert(event);
 event.script='on wild_win; xp;';
}
if(step>=2)for(const t of map.trainers){
 const r=roster.find(r=>r.key===t.key);
 for(const s of t.stages)if(s.battle){
  const rematch=s.key==='rematch';
  const kits=rematch?r.rematchKits:r.kits;
  s.battle.persona=(rematch?r.rematchProfile:r).persona;
  s.battle.team=(rematch?r.rematch:r.team).map(([creature,level],i)=>({creature,level,custom:kits[i]}));
 }
}
// Use the compiler's existing compact opcode selector for this size probe only.
// Stage 6 also measures a VM mask fix. Shipping requires the compiler to agree.
if(step>=5){
 const when=map.trainers.find(t=>t.key==='trail').stages.find(s=>s.key==='rematch').when;
 for(const t of map.trainers.filter(t=>roster.find(r=>r.key===t.key).role==='Master')){
  assert.equal(t.stages.length,1);
  t.stages[0].when=when;
  t.stages.push({key:'locked',say:'Beat all seven|captains first!'});
 }
}
const vm=read('../original-vm.cpp');
if(step===6){
 assert.equal((vm.match(/gameState.flags\[0\] & 0xF0/g)||[]).length,2);
 assert.equal((vm.match(/gameState.flags\[1\] & 0x07/g)||[]).length,2);
}
write('src/vm/ScriptVM.cpp',step===6?vm.replaceAll('0xF0','0xF1').replaceAll('0x07','0x03'):vm);
write('maps/world_map.json',JSON.stringify(map));
const regions=['beta-area','areas/shellstone-bay','areas/huskfield-village','areas/dewcap-grove','areas/market-city','areas/crystal-cavern','areas/fossil-grotto'];
regions.forEach((k,i)=>{
 let s=read('../base-data/'+k+'.toml');
 if(step>=2){
  const [ace,level]=roster.find(r=>r.key===captains[i]).team.at(-1);
  s=s.replace(/(\[boss\]\s+species = )\d+(\s+level = )\d+/,(_,a,b)=>a+cs.find(c=>c.name===ace).id+b+level);
 }
 if(step>=3&&i===4){
  const stock=Object.values(shop).map((price,j)=>'[[shop]]\nid = 0\nkind = "'+(j<3?'consumable':'lure')+'"\nitem_id = '+[0,1,2,2,5,8,11][j]+'\nprice = '+price+'\n').join('');
  s=s.slice(0,s.indexOf('[[shop]]'))+stock+s.slice(s.indexOf('[[arena]]'));
 }
 if(step>=4){
  const ids=wild[i*5].ids;
  s=s.replace(/allowed_species = (\[.*\])/,(_,a)=>'allowed_species = '+JSON.stringify([...new Set([...JSON.parse(a),...ids])].sort((a,b)=>a-b)));
  s=s.replace(/(\[\[encounters.table\]\][^[]*species = )\[.*\]/g,(_,a)=>a+JSON.stringify(ids));
 }
 write('data/'+k+'.toml',s);
});
let enc=read('../encounters.txt');
if(step>=4)enc=enc.split('tables[] = {')[0]+'tables[] = {\n'+wild.map(r=>'        '+[...r.ids,...r.levels].join(', ')).join(',\n')+'\n    };'+enc.split('tables[] = {')[1].split('};')[1];
write('fxdata/data/encounters.txt',enc);
