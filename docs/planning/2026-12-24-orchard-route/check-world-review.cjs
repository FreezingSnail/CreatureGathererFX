const fs=require('fs'),vm=require('vm'),assert=require('node:assert/strict');
process.chdir(__dirname);
const html=fs.readFileSync('world-review.html','utf8');
const items={},get=id=>items[id]??={value:'',selectedIndex:0,innerHTML:'',className:''};
const context={document:{getElementById:get,querySelector:get},location:{hash:''},assert};
vm.runInNewContext(html.split('<script>')[1].split('</script>')[0]+`
for(const k of Object.keys(tabs)){
 location.hash='#'+k;switchTab();assert(!$(k).hidden);
 assert.equal(Object.keys(tabs).filter(t=>!$(t).hidden).length,1);
}
assert.equal(($('teams').innerHTML.match(/<article>/g)||[]).length,21);
$('dungeon').selectedIndex=3;$('dungeon').value='Reliquary';$('role').selectedIndex=1;$('role').value='Route';teams();
assert.equal(($('teams').innerHTML.match(/<article>/g)||[]).length,3);
assert.equal($('matches').textContent,'27 / 27 habitats');
for(const n of ['SugarGlass','Carillon','BuoyBud','LilyStar']){$('find').value=n;habitats();assert.equal($('matches').textContent,'0 / 27 habitats')}
$('find').value='Huskfield';habitats();assert($('habitats').innerHTML.includes('GranaryWeevil'));
$('goods').onclick({target:{dataset:{buy:'Elixir'}}});assert.equal($('balance').textContent,'0 coins left');
$('payout').selectedIndex=2;$('payout').onchange();assert.equal($('balance').textContent,'110 coins left');
$('prices').selectedIndex=1;$('prices').onchange();
for(let i=0;i<3;i++)$('goods').onclick({target:{dataset:{buy:'Elixir'}}});
assert.equal($('balance').textContent,'5 coins left');
assert.equal(($('journal').innerHTML.match(/<details>/g)||[]).length,38);
$('kind').selectedIndex=1;$('kind').value='Companions';journal();assert.equal(($('journal').innerHTML.match(/<details>/g)||[]).length,4);
for(const k of ['teams','journal','habitats','shop','budget'])assert(!$(k).innerHTML.includes('undefined'),k);
`,context);
const p=require('./world-plan.json');
assert.deepEqual(p.wildWin,{script:'on wild_win; xp;',items:[],coins:0});
for(const [x,y] of [[75,76],[34,75],[22,26],[72,27]])assert(p.rests.some(([a,b])=>a===x&&b===y));
assert.equal(p.wild.length,55);
assert.deepEqual(p.stage.map(a=>a.length),[5,6,7,9,10,12,14]);
assert.equal(new Set(Object.values(p.ids)).size,114);
for(const q of p.quests){
 const active=q.steps.map(s=>s.key);
 assert.equal(new Set(active).size,active.length);
 for(const k of q.requires)assert(p.quests.some(t=>t.code===k&&t.kind==='Story'));
}
console.log('Five views, 21 guardians, all encounter rows, purchases, 38 quest records and 114 bit assignments passed');
