const fs=require('fs'),vm=require('vm'),assert=require('assert/strict');
const html=fs.readFileSync(__dirname+'/collectors.html','utf8');
const els={},document={getElementById:id=>els[id]??={value:'',add(){},getContext(){return {drawImage(){},fillRect(){},strokeRect(){}}}}};
vm.runInNewContext(html.split('<script>')[1].split('</script>')[0]+`
const press=(act,go)=>$('list').onclick({target:{closest:()=>({dataset:{act,go}})}});
assert.equal(new Set(roster.map(r=>r.key)).size,97);
assert.equal(new Set(roster.flatMap(r=>[...r.team,...r.rematch||[]].map(c=>c[0]))).size,128);
assert.equal(roster.filter(r=>r.role==='Guide').length,11);
assert.equal(roster.filter(r=>r.role==='Master').length,8);
const guards=roster.filter(r=>r.role==='Treasure');
assert.equal(guards.length,12);
assert(guards.every(r=>r.reward.startsWith('Optional chest')&&r.team.length>=2&&r.team.length<=3));
assert.equal(byKey('warden-paz').team.length,3);
assert.equal(byKey('guard-rae').team.length,2);
for(const r of roster.filter(r=>r.role!=='Master')){
 assert.equal(r.team.length,r.kits.length);
 r.team.forEach(([name],i)=>assert(r.kits[i].length&&r.kits[i].every(move=>natural.get(name).includes(move))));
}
assert.equal(roster.filter(r=>r.early?.length).length,2);
assert.equal(byKey('shellstone').early.length,3);
assert.equal(byKey('huskfield').early.length,1);
for(const k of captains){
 const r=byKey(k);
 assert(r.theme&&changed(r));
 for(const [team,original] of [[r.team,r.original],[r.rematch,r.originalRematch]]){
  assert.equal(new Set(team.map(c=>c[0])).size,3);
  if(team===r.team)assert.equal(team[2][1],k==='trail'?8:r.playerLevel+2);
 }
}
assert.equal(byKey('trail').rematch[1][0],'Carillon');
assert.equal(byKey('market').rematch[0][0],'SugarGlass');
for(const n of ['Carillon','BuoyBud','SugarGlass','LilyStar']){
 const t=roster.filter(r=>r.team.some(c=>c[0]===n));
 assert.equal(t.length,1);assert.equal(t[0].role,'Master')
}
$('group').value='All collectors';render();
for(const r of roster){
 press(null,r.key);assert($('card').innerHTML.includes(r.name));assert(!$('card').innerHTML.includes('undefined'));drawMap();
 if(r.rematch){
  assert($('card').innerHTML.includes(r.theme));
  assert($('card').innerHTML.includes('Compare existing rematch'));
  assert(firstChanged(r));assert($('card').innerHTML.includes('Expected party'));
 }
 if(r.rematch||r.role==='Master'){
  const kits=r.rematchKits||r.kits;
  assert((r.rematch||r.team).every(([,level])=>level===23||level===24));
  assert.equal(kits.length,3);
  assert.equal([...new Set(kits.flat())].sort().join(','),'earth,fire,plant,spirit,water');
  for(const kit of kits){
   assert(kit.length>=2&&kit.length<=3&&new Set(kit).size===kit.length);
   assert($('card').innerHTML.includes(kit.join(' · ')));
  }
 }
 if(r.role==='Master'){
  assert.equal(r.difficulty,'Expert');assert.equal(r.persona,'frequency');
  assert($('card').innerHTML.includes('Advanced AI · Frequency · LOCKED'));
 }
 if(!r.rematch&&r.role!=='Master'&&r.role!=='Route'){press('win');assert(wins.has(r.key));assert($('card').innerHTML.includes(r.after))}
}
assert($('summary').textContent.includes('Rod acquired'));
for(const c of roster.filter(r=>r.gate)){
 press(null,c.guards[2]);press('win');assert(!wins.has(c.guards[2]));
 if(c.key==='shellstone')press('puzzle');
 press('gate');assert(!flags.has(c.gate));
 for(const k of c.guards){press(null,k);press('win');assert(wins.has(k))}
 if(c.key!=='shellstone'){press('gate');assert(!flags.has(c.gate));press('puzzle')}
 press(null,c.key);press('win');assert(!wins.has(c.key));press('gate');assert(flags.has(c.gate));
}
for(const k of captains.slice(1)){
 press(null,k);
 press('win');assert(wins.has(k));press('again');assert(!wins.has(k+'-rematch'));
}
assert(flags.has('Orrery'));assert(!cleared());for(const k of circuit){
 press(null,k);
 const card=$('card').innerHTML;
 assert(card.includes(refusal)&&card.includes('6/7'));
 assert(!card.includes('data-act=win')&&!card.includes('BEFORE THE DUEL'));
 press('win');assert(!wins.has(k));
}
for(const k of captains){
 press(null,k);assert($('card').innerHTML.includes('Expert · Advanced AI · Frequency · LOCKED'));
 assert(!$('card').innerHTML.includes('data-act=again'));press('again');assert(!wins.has(k+'-rematch'));
}
press(null,'trail');press('win');assert(cleared());
for(const k of captains){press(null,k);assert($('card').innerHTML.includes('Expert · Advanced AI · Frequency · AVAILABLE'));
 press('again');assert(wins.has(k+'-rematch'));assert($('card').innerHTML.includes('Expert · Advanced AI · Frequency · WON'))}
for(const k of circuit){press(null,k);assert(!$('card').innerHTML.includes(refusal));assert($('card').innerHTML.includes('Advanced AI · Frequency · AVAILABLE'));press('win');press('win');assert(wins.has(k))}
assert.equal(wins.size,104);assert($('summary').textContent.includes('Final gathering'));
preset(0);assert.equal(wins.size,0);preset(1);assert.equal(wins.size,16);preset(2);assert.equal(count(circuit),8);
$('q').value='BuoyBud';render();assert.equal(selected.key,'bosun-lee');
console.log('All 97 placements, 104 win states, 128 species, captain gates, master hints, reset and search passed');
`,{natural:new Map(require('../../../data/json/creatures.json').map(c=>[c.name,c.moves])),document,location:{hash:''},Image:class{naturalWidth=256},Option:class{},console,assert});
