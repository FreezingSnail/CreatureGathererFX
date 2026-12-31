// Browser-only proposal, indexed by packed route row and zero-based species ID.
const fs=require('fs'),assert=require('assert');
const read=f=>fs.readFileSync(__dirname+'/'+f,'utf8');
const {nodes,edges,routes,art,special}=JSON.parse(read('economy.html').split('const {nodes:N,edges:E,routes:R,art,special}=')[1].split(';\n')[0]);
const changes={
 6:[81,84,42],10:[64,16,32],12:[77,37,75],13:[35,77,75],14:[68,19,37],15:[60,20,35],
 17:[22,11,23],18:[53,56,125],19:[54,57,10],21:[49,92,24],23:[51,92,48],
 24:[58,105,63],25:[44,84,42],27:[62,58,31],29:[52,49,108],30:[36,68,75],
 31:[34,39,25],32:[63,105,59],34:[45,89,43],35:[29,107,80],36:[66,65,117]
};
const evo=edges.filter(e=>e.how.startsWith('Evolve')&&!special[e.b]);
const parent=c=>evo.find(e=>e.b===c)?.a;
const root=c=>parent(c)?root(parent(c)):c;
const targets=evo.map(e=>e.b);
const families=[...new Set(evo.map(e=>root(e.a)))].map(first=>{
 const line=[first];let edge;
 while((edge=evo.find(e=>e.a===line.at(-1))))line.push(edge.b);
 return line;
});
const pools=['f0','f1','f2','f3'].map(a=>({a,before:[...new Set(edges.filter(e=>e.a===a&&!special[e.b]).map(e=>e.b))]}));
for(const p of pools)p.after=p.before.filter(c=>!['c7','c8','c45'].includes(c)&&!(p.a==='f0'&&c==='c24'));
const visits=routes.map((r,i)=>({...r,before:r.visitors.filter(c=>!special[c]),after:changes[i]?.map(i=>'c'+i)??r.visitors}));
const starters=edges.filter(e=>e.how==='Choose one').map(e=>e.b);
const metrics={};
for(const mode of ['before','after']){
 const station=visits.flatMap(r=>r[mode]);
 const direct=new Set([...station,...pools.flatMap(p=>p[mode]),...Object.keys(special)]);
 const exclusive=targets.filter(c=>!direct.has(c));
 const clashes=visits.filter(r=>new Set(r[mode].map(root)).size<r[mode].length);
 const lures=new Set(edges.filter(e=>e.how.startsWith('GATHER')).map(e=>e.b));
 for(let pass=0;pass<14;pass++)for(const r of visits)if(lures.has(r.l)&&r.reward&&r[mode].includes(r.draw))lures.add(r.reward);
 assert.equal(lures.size,14);
 const reachable=new Set(direct);
 for(let pass=0;pass<128;pass++)for(const e of evo)if(reachable.has(e.a))reachable.add(e.b);
 assert.equal(reachable.size,128);
 assert.equal(exclusive.length,25);
 if(mode==='after'){
  assert.equal(clashes.length,0);
  for(const r of visits){
   assert.equal(new Set(r.after).size,3);
   assert(r.after.every(c=>nodes[c]&&!special[c]));
   if(r.draw)assert.equal(r.after.indexOf(r.draw),r.visitors.indexOf(r.draw));
  }
  assert(starters.every(k=>families.find(l=>l[0]===k).slice(1).every(c=>exclusive.includes(c))));
  assert(!pools[2].after.some(c=>visits.filter(r=>r.s==='s6').some(r=>r.after.includes(c))));
 }
 metrics[mode]={exclusive,clashes:clashes.length};
}
const model={nodes,art,visits,pools,metrics,families,evo,starters};
fs.writeFileSync(__dirname+'/families.html',read('families-template.html').replace('@MODEL@',()=>JSON.stringify(model)));
console.log(families.length,'families',Object.keys(changes).length,'changed routes',metrics.before.clashes,'conflicts resolved');
