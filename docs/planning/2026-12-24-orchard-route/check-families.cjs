const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync(__dirname+'/families.html','utf8');
const els={},document={getElementById:k=>els[k]??={value:k==='view'?'focus':''},querySelectorAll:()=>[],createElement:()=>({click(){}})};
let output;
vm.runInNewContext(html.split('<script>')[1].split('</script>')[0]+`
function count(n){assert.equal(($('main').innerHTML.match(/<article/g)||[]).length,n)}
count(3);
assert.equal(evo.filter(e=>changed(e.b)).length,4);
assert.equal(evo.length,49);
for(const [v,n] of [['all',38],['draw',6],['routes',23]]){
 $('view').value=v;$('view').onchange();count(n);
 assert(!$('main').innerHTML.includes('undefined'))
}
$('view').value='all';$('search').value='ReefReaper';render();count(1);
$('main').oninput({target:{dataset:{key:'c45'},value:'raise'}});
assert($('stats').textContent.includes('26 evolution-only'));
assert($('stats').textContent.includes('Reassign DRAW for ReefReaper'));
$('save').onclick()
`,{document,assert,Blob,URL:{createObjectURL:b=>{output=b},revokeObjectURL(){}},setTimeout:fn=>fn()});
output.text().then(text=>{
 const review=JSON.parse(text);
 assert.equal(review.forms.length,49);
 assert.equal(review.forms.find(e=>e.speciesId===45).preference,'raise');
 console.log('Family filters, route counts, search, preferences, DRAW warning and export passed')
});

// Detect drift between regenerated tables and the signed-off planning snapshot.
const baseline=require('./accepted-families.json');
const model=JSON.parse(html.split('const {nodes,art,visits,pools,metrics,families,evo,starters}=')[1].split(';\n')[0]);
const name=k=>k?model.nodes[k].name:null;
assert.deepStrictEqual(model.evo.map(e=>({source:name(e.a),target:name(e.b),level:Number(e.how.split(' ').at(-1)),evolutionOnly:model.metrics.after.exclusive.includes(e.b)})),baseline.evolutions);
assert.deepStrictEqual(model.visits.map(r=>({region:name(r.s),lure:name(r.l),visitors:r.after.map(name),draw:name(r.draw),reward:name(r.reward)})),baseline.stations);
assert.deepStrictEqual(Object.fromEntries(model.pools.map(p=>[name(p.a),p.after.map(name)])),baseline.fieldMembership);
console.log('Accepted evolution, station and field rosters match');
