import {input,artwork,studyRules} from './inputs.mjs';
import {study} from './endurance.mjs';
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {charts,roster} from '../../../../tools/balance/run.mjs';
import {duel} from '../../../../tools/balance/team-engine.mjs';
const here=new URL('.',import.meta.url);
const read=p=>fs.readFileSync(new URL(p,here),'utf8');
const write=(p,s)=>fs.writeFileSync(new URL(p,here),s);
const order=['Spirit','Water','Earth','Fire','Plant'];
const gameRules=charts()[0],rule=studyRules(gameRules);
// Round 2 has simple comma-separated columns without escaped values.
const draft=fs.readFileSync(input,'utf8').trim().split(/\r?\n/).slice(1).map(line=>{
  const fields=line.split(',');
  assert.equal(fields.length,6);
  const [book,name,final,seed,defense,moves]=fields;
  function indices(s){
    return s.split(' / ').map(x=>{const i=order.indexOf(x);assert(i>=0);return i});
  }
  return {book:+book,name,final:final==='true',seed:+seed,
    mask:indices(defense).reduce((mask,i)=>mask|(1<<i),0),moves:indices(moves)};
}).sort((a,b)=>a.book-b.book);
const authored=roster();
assert.equal(draft.length,128);
const images=artwork();
for(const c of [...authored,...draft])assert(images[c.book]?.front&&images[c.book]?.back,c.name);
const engine=['sweep.mjs','team-engine.mjs'].map(name=>read('../../../../tools/balance/'+name)
  .replace(/^import .*$/gm,'').replace(/^export /gm,'')).join('\n')+'\n'+read('arena.js');
const {randomParty,simulate,measure,random32,maxHP,battle,chipModes,attackHit}=new Function(engine+'\nreturn {randomParty,simulate,measure,random32,maxHP,battle,chipModes,attackHit}')();
const pools={draft,authored};
const rows=[];
for(const [key,all] of Object.entries(pools)){
 const pool=all.filter(a=>a.final);
 for(const n of [1,2,3]){
   const random={value:42};
   const sample=Array.from({length:1000},()=>({
     teams:[randomParty(pool,random),randomParty(pool,random,n)],seed:random32(random)
   }));
   for(const level of [4,8,12,16,24,31]){
     const ref=[];
     for(const curve of ['current','half','third']){
       let changed=0;
       const games=sample.map(({teams,seed},i)=>{
         const policy=n===1?'tier':'reader';
         const g=simulate(teams,{levelA:level,levelB:level,curve,policy,seed},rule);
         assert.notEqual(g.winner,-2);
         if(curve==='current'){
           ref[i]=g.winner;
           if(n===3){
             const original=duel(...teams,gameRules,{level:Math.min(level,24),seed,swapA:true,swapB:true});
             const live=simulate(teams,{levelA:Math.min(level,24),levelB:Math.min(level,24),curve:'half',chip:'half',policy,seed},rule);
             assert.deepEqual([live.round,live.winner,live.sides.map(s=>s.swaps)],[original.rounds,original.winner,original.switches]);
           }
         }else if(ref[i]!==g.winner)changed++;
         return g;
       });
       const metrics=measure(games);
       if(level<=8)assert.equal(changed,0);
       rows.push({pool:key,foes:n,level,curve,...metrics,changed});
     }
   }
 }
}
for(const c of draft)for(const curve of ['current','half','third'])for(let l=2;l<=31;l++)
 assert(maxHP(c,l,curve)>=maxHP(c,l-1,curve));
const test=battle([draft.slice(0,3),draft.slice(3,4)],{levelA:16,levelB:16,curve:'current',policy:'reader',seed:12},rule);
assert.throws(()=>test.resolve({swap:0},{move:2}));
assert.throws(()=>test.resolve({move:1},{swap:1}));
assert.equal(test.round,0);
const hit=test.resolve({swap:1},{move:2});
assert.equal(hit[0].hit,3);
assert.equal(test.sides[0].active,1);
write('pacing.csv',[Object.keys(rows[0]),...rows.map(Object.values)].map(a=>a.join(',')).join('\n')+'\n');
console.log('108,000 battles, including 12,000 checked against the 3v3 engine');
console.table(rows.filter(r=>r.pool==='draft'&&[16,31].includes(r.level)).map(({foes,level,curve,mean,median,p90,changed})=>({foes,level,curve,mean,median,p90,changed})));
const endurance=study({simulate,randomParty,random32,chipModes,pools,attackHit,rule,here});
if(fs.existsSync(new URL('template.html',here))){
 const studyData=JSON.parse(read('research.json'));
 pools.trial=draft.map(c=>{
   const edit=studyData.proposals.find(e=>e.book===c.book);
   if(!edit)return c;
   assert.equal(edit.name,c.name);
   assert.equal(edit.seed,c.seed);
   assert.equal(edit.before,c.moves.map(m=>order[m]).join(' / '));
   const moves=edit.after.split(' / ').map(m=>order.indexOf(m));
   assert(!moves.includes(-1));
   return {...c,seed:edit.newSeed,moves};
 });
 assert.deepEqual(pools.trial,pools.authored);
 const html=read('template.html').replace('/*ENGINE*/',()=>engine)
  .replace('/*DATA*/',()=>JSON.stringify({order,rule,pools,images,rows,endurance}).replaceAll('<','\\u003c'));
 write('index.html',html);
 const css=read('template.html').split('<style>')[1].split('</style>')[0];
 const data=JSON.stringify({data:studyData,images}).replaceAll('<','\\u003c');
 write('research.html',read('research-template.html').replace('/*STYLE*/',()=>css).replace('/*RESULTS*/',()=>data));
}
