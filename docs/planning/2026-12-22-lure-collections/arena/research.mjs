// Offline study. Use the same battle resolver and HP rounding as the playable arena.
import {survival} from './survival.mjs';
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {input,studyRules} from './inputs.mjs';
import {charts,roster} from '../../../../tools/balance/run.mjs';
import {duel} from '../../../../tools/balance/team-engine.mjs';
const here=new URL('.',import.meta.url);
const pool=roster(input).filter(c=>c.final).sort((a,b)=>a.book-b.book);
assert.equal(pool.length,78);
const gameRules=charts()[0],rules=studyRules(gameRules);
const src=['../../../../tools/balance/sweep.mjs','../../../../tools/balance/team-engine.mjs','arena.js']
 .map(p=>fs.readFileSync(new URL(p,here),'utf8').replace(/^import .*$/gm,'').replace(/^export /gm,'')).join('\n');
const {battle,random32,randomParty,maxHP,attackHit,simulate}=new Function(src+'\nreturn {battle,random32,randomParty,maxHP,attackHit,simulate}')();
const fixed=x=>Number(x.toFixed(2));
const avg=a=>a.reduce((x,y)=>x+y,0)/a.length;
const pct=a=>fixed(100*avg(a));
const quant=(a,q)=>a.toSorted((x,y)=>x-y)[Math.ceil(q*a.length)-1];
const output={};
function save(name,rows){
 output[name]=rows;
 const quote=x=>'"'+String(x).replaceAll('"','""')+'"';
 const csv=[Object.keys(rows[0]),...rows.map(Object.values)].map(a=>a.map(quote).join(',')).join('\n');
 fs.writeFileSync(new URL(name+'.csv',here),csv+'\n');
}
function samples(seed,n){
 const rng={value:seed};
 return Array.from({length:n},()=>[randomParty(pool,rng),randomParty(pool,rng),random32(rng)]);
}
const target={curve:'half',chip:'half',levelA:24,levelB:24,policy:'reader'};
const bonus=(a,b)=>a.moves.some(m=>rules.hits[b.mask][m][m]===9);
// A player who knows the visible species' full move pool, but never its next pick.
// Rank moves by average net damage against all legal replies, weighted equally.
const plans=new Map();
function plan(a,b){
 if(!plans.has(a))plans.set(a,new Map());
 const cache=plans.get(a);
 if(!cache.has(b)){
  const moves=a.moves.map(move=>({move,value:avg(b.moves.map(reply=>
    attackHit(rules,'half',move,reply,b.mask,a.mask)-attackHit(rules,'half',reply,move,a.mask,b.mask)))}));
  cache.set(b,moves.sort((x,y)=>y.value-x.value)[0]);
 }
 return cache.get(b);
}
function decide(g,i,settings){
 const action=g.ai(i),s=g.sides[i],other=g.sides[1-i],foe=other.team[other.active];
 const forecast=i?settings.foePlan:settings.plan;
 const swap=i?'normal':settings.swap;
 if(!forecast&&(!swap||swap==='normal'))return action;
 const best=plan(s.team[s.active],foe);
 if(swap==='early'&&best.value<0&&s.used!==other.seq){
  let slot=-1,threshold=best.value+6;
  for(let j=0;j<s.team.length;j++)if(j!==s.active&&s.health[j]>9){
   const v=plan(s.team[j],foe).value;
   if(v>threshold){slot=j;threshold=v}
  }
  if(slot>=0)return {swap:slot};
 }
 if(swap!=='off'&&action.swap!==undefined)return action;
 if(forecast)return {move:best.move};
 return action;
}
let battles=0;
function play([a,b,seed],settings=target){
 const g=battle([a,b],{...settings,seed},rules);
 while(g.winner===null){
  const x=decide(g,0,settings),y=decide(g,1,settings);
  g.resolve(x,y);
 }
 assert.notEqual(g.winner,-2);
 battles++;
 const s=g.sides[g.winner===1?1:0];
 return {score:g.winner===-1?.5:1-g.winner,rounds:g.round,swaps:g.sides[0].swaps,
   sweep:g.winner>=0&&!s.swaps&&s.active===0,left:s.health[0]/s.max[0]};
}
for(const row of samples(305,300)){
 const [a,b,seed]=row;
 const g=play(row);
 const ref=duel(a,b,gameRules,{level:24,seed,swapA:true,swapB:true});
 assert.deepEqual([g.rounds,g.score,g.swaps],[ref.rounds,ref.winner===-1?.5:1-ref.winner,ref.switches[0]]);
}
const batch=samples(6047,6000);
const pairs=[];
for(const a of pool)for(const b of pool)if(a!==b&&bonus(a,b))pairs.push([a,b]);
const rng={value:904};
const favorable=pairs.filter(([a,b])=>!bonus(b,a)).flatMap(([a,b])=>Array.from({length:16},()=>[[a],[b],random32(rng)]));
const mutual=pairs.filter(([a,b])=>bonus(b,a));
const trades=batch.map(()=>{const [a,b]=mutual[random32(rng)%mutual.length];return [[a],[b],random32(rng)]});
const low=games=>pct(games.map(g=>g.left<=.25));
const configs=[];
for(const [cap,curve] of [[16,'half'],[20,'current'],[24,'current'],[24,'half'],[27,'half'],[31,'half'],[31,'third'],[31,'current']]){
 for(const chip of ['current','half']){
  const cfg={...target,curve,chip,levelA:cap,levelB:cap};
  const games=batch.map(row=>play(row,cfg));
  const edge=batch.map((row,i)=>play(row,{...cfg,levelB:cap-3}).score-games[i].score);
  const one=favorable.map(row=>play(row,cfg)).filter(g=>g.score===1);
  const both=trades.map(row=>play(row,cfg)).filter(g=>g.score!==.5);
  const gains=pool.flatMap(c=>Array.from({length:cap-8},(_,i)=>maxHP(c,i+9,curve)-maxHP(c,i+8,curve)));
  configs.push({cap,curve,chip,rounds:fixed(avg(games.map(g=>g.rounds))),p90:quant(games.map(g=>g.rounds),.9),
    zeroGain:pct(gains.map(x=>x===0)),edge3:pct(edge),sweep:pct(games.map(g=>g.sweep)),
    favoredWin:fixed(100*one.length/favorable.length),medianHP:fixed(100*quant(one.map(g=>g.left),.5)),lowHP:low(one),mutualLow:low(both)});
 }
}
save('settings',configs);
console.table(configs);
const trials=samples(78132,10000);
const strategies=[];
for(const policy of ['uniform','tier','reader','forecast']){
 const settings={...target,policy:policy==='forecast'?'reader':policy,foePlan:policy==='forecast'};
 const ref=trials.map(row=>play(row,settings).score);
 for(const [name,plan,swap] of [['Counter',false,'normal'],['Early',false,'early'],['Forecast fixed',true,'off'],['Forecast',true,'normal'],['Forecast early',true,'early']]){
  const cfg={...settings,plan,swap};
  const games=trials.map(row=>play(row,cfg));
  const diff=games.map((g,i)=>g.score-ref[i]);
  const error=196*Math.sqrt(avg(diff.map(x=>x*x))-avg(diff)**2)/Math.sqrt(diff.length-1);
  strategies.push({policy,name,score:pct(games.map(g=>g.score)),delta:pct(diff),margin95:fixed(error),
   switches:fixed(avg(games.map(g=>g.swaps))),rounds:fixed(avg(games.map(g=>g.rounds)))});
 }
}
save('decisions',strategies);
console.table(strategies);
const matrix=new Map(pool.map(c=>[c,new Map()]));
const smart={...target,plan:true,foePlan:true};
const ranks=[];
const bench=samples(733,1800);
for(const c of pool){
 const pairs=matrix.get(c);
 for(const b of pool)if(b!==c){
  const duels=Array.from({length:48},(_,j)=>play([[c],[b],random32(rng)]).score);
  pairs.set(b,avg(duels));
 }
 // Replace one slot in a random party. Balance the slot across trials.
 const games=[],expert=[],sweeps=[];
 for(const [i,[all,b,seed]] of bench.entries()){
  const team=all.filter(a=>a!==c).slice(0,2);
  team.splice(i%3,0,c);
  const row=[team,b,seed],g=play(row);
  games.push(g.score);
  expert.push(play(row,smart).score);
  if(i%3===0)sweeps.push(g.sweep&&g.score===1);
 }
 const same=pool.filter(b=>b!==c&&c.mask===b.mask&&c.moves.join()===b.moves.join());
 const best=[...pairs].sort((a,b)=>b[1]-a[1]);
 ranks.push({book:c.book,name:c.name,hp:maxHP(c,24,'half'),moves:c.moves.length,
  duel:pct([...pairs.values()]),team:pct(games),forecast:pct(expert),sweep:pct(sweeps),
  strong:best.filter(([,score])=>score>=.75).length,weak:best.filter(([,score])=>score<=.25).length,
  sameKit:same.map(b=>b.name).join(' / ')});
}
ranks.sort((a,b)=>b.team-a.team);
save('viability',ranks);
console.table([...ranks.slice(0,5),...ranks.slice(-5)]);
// Shortlist parties by average score and by coverage, then validate using actual 3v3 battles.
const lineups=[];
const values=pool.map(a=>pool.map(b=>matrix.get(a).get(b)??.5));
const means=values.map(avg);
for(let i=0;i<pool.length;i++)for(let j=0;j<i;j++)for(let k=0;k<j;k++){
 let coverage=0;
 for(let b=0;b<pool.length;b++)coverage+=Math.max(values[i][b],values[j][b],values[k][b]);
 lineups.push({party:[pool[i],pool[j],pool[k]],coverage:coverage/pool.length,power:(means[i]+means[j]+means[k])/3});
}
assert.equal(lineups.length,76076);
const shortlist=new Set();
for(const key of ['coverage','power'])for(const t of lineups.sort((a,b)=>b[key]-a[key]).slice(0,12))shortlist.add(t);
const orders=[[0,1,2],[1,2,0],[2,0,1],[0,2,1],[1,0,2],[2,1,0]];
const train=samples(1331,300);
const partyScore=(t,rows,cfg)=>pct(rows.map(([,b,seed])=>play([t,b,seed],cfg).score));
const selected=[...shortlist].map(({party})=>orders.map(order=>{
 const t=order.map(i=>party[i]);
 return {t,train:partyScore(t,train,target)};
}).sort((a,b)=>b.train-a.train)[0]).sort((a,b)=>b.train-a.train);
const test=samples(48104,3000);
const names=t=>t.map(c=>c.name).join(' / ');
const elite=selected.map(({t,train})=>{
 const rivals=selected.filter(p=>p.t!==t);
 const field=test.map(([a,,seed],i)=>[a,rivals[i%rivals.length].t,seed]);
 return {party:names(t),train,test:partyScore(t,test,target),forecast:partyScore(t,test,smart),
  peers:partyScore(t,field,target)};
});
console.table(elite.slice(0,4));

// Candidate search. Keep defenses and unique kits. Change one move or adjust the HP seed by up to two.
const types=['Spirit','Water','Earth','Fire','Plant'];
const kit=c=>[c.mask,...c.moves].join('/');
const outline=c=>c.moves.map(m=>types[m]).join(' / ');
const field=samples(894,750);
function scoreSlot(c,rows,cfg){
 return pct(rows.map(([a,b,seed],i)=>{
  const t=a.filter(x=>x.book!==c.book).slice(0,2);
  t.splice(i%3,0,c);
  return play([t,b,seed],cfg).score;
 }));
}
function evaluate(c,rows,goal){
 plans.clear();
 const normal=scoreSlot(c,rows,target),expert=scoreSlot(c,rows,smart);
 return {c,normal,expert,cost:Math.max(Math.abs(normal-goal),Math.abs(expert-goal))};
}
const used=new Set(pool.map(kit));
const proposals=[],edits=new Map();
for(const r of ranks.filter(r=>Math.abs(r.team-50)>=8||Math.abs(r.forecast-50)>=13)){
 const c=pool.find(c=>c.book===r.book);
 const goal=r.team+r.forecast>100?51:49;
 const baseline=evaluate(c,field,goal);
 const hpOnly=[-2,-1,1,2].filter(d=>c.seed+d<=16&&c.seed+d>=3)
  .map(d=>evaluate({...c,seed:c.seed+d},field,goal)).sort((a,b)=>a.cost-b.cost)[0];
 const options=[];
 for(const m of [-1,0,1,2,3,4]){
  if(c.moves.includes(m))continue;
  for(const drop of [-1,...c.moves]){
   const moves=c.moves.filter(x=>x!==drop);
   if(m!==-1)moves.push(m);
   moves.sort();
   const v={...c,moves};
   if(!moves.length||moves.length>4||used.has(kit(v)))continue;
   if(moves.length===1&&!c.moves.includes(moves[0]))continue;
   if(pool.filter(x=>outline(edits.get(x)??x)===outline(v)).length>=5)continue;
   if(c.moves.some(x=>c.mask&(1<<x))&&!moves.some(x=>c.mask&(1<<x)))continue;
   options.push(evaluate(v,field,goal));
  }
 }
 const best=options.sort((a,b)=>a.cost-b.cost)[0];
 const chosen=best&&best.cost+1<hpOnly.cost?best:hpOnly;
 if(chosen.cost+3>=baseline.cost)continue;
 used.add(kit(chosen.c));
 edits.set(c,chosen.c);
 proposals.push({book:c.book,name:c.name,before:outline(c),after:outline(chosen.c),seed:c.seed,newSeed:chosen.c.seed,
  goal,trainGap:fixed(baseline.cost),hpGap:fixed(hpOnly.cost),selectedGap:fixed(chosen.cost)});
}
// Follow up the six outliers found in the exploratory mixed run. Evaluate against
// a frozen trial field. A separate draw below checks the combined result.
const focus=[46,79,96,100,103,121];
const tune=samples(674113,900).map(([a,b,seed])=>[a.map(c=>edits.get(c)??c),b.map(c=>edits.get(c)??c),seed]);
function assess(c){
 const normal=scoreSlot(c,tune,target),expert=scoreSlot(c,tune,smart);
 const mixed=pct(tune.map(([a,b,seed],j)=>{
  const t=a.filter(x=>x.book!==c.book).slice(0,2);
  t.splice(j%3,0,c);
  return play([t,b,seed],{...target,plan:!!(j&1),foePlan:!!(j&2)}).score;
 }));
 return {c,cost:Math.max(Math.abs(normal-50),Math.abs(expert-50),Math.abs(mixed-50))};
}
for(const id of focus){
 const c=pool.find(c=>c.book===id),current=edits.get(c)??c;
 const others=pool.filter(x=>x!==c).map(x=>edits.get(x)??x);
 const baseline=assess(current);
 const hpOnly=[-2,-1,0,1,2].filter(d=>c.seed+d>=3&&c.seed+d<=16)
   .map(d=>assess({...c,seed:c.seed+d})).sort((a,b)=>a.cost-b.cost)[0];
 const options=[hpOnly];
 for(const m of [-1,0,1,2,3,4])for(const drop of [-1,...c.moves]){
  if(c.moves.includes(m))continue;
  const moves=c.moves.filter(x=>x!==drop);
  if(m!==-1)moves.push(m);
  const v={...c,moves:moves.sort()};
  if(moves.length<2||moves.length>4||others.some(x=>kit(x)===kit(v)))continue;
  if(others.filter(x=>outline(x)===outline(v)).length>=5)continue;
  if(!moves.some(x=>c.mask&(1<<x)))continue;
  options.push(assess(v));
 }
 const best=options.sort((a,b)=>a.cost-b.cost)[0];
 if(best.cost+2>=baseline.cost)continue;
 const i=proposals.findIndex(p=>p.book===id);
 if(i>=0)proposals.splice(i,1);
 edits.set(c,best.c);
 if(outline(c)!==outline(best.c)||c.seed!==best.c.seed)
   proposals.push({book:id,name:c.name,before:outline(c),after:outline(best.c),seed:c.seed,newSeed:best.c.seed,
    goal:50,trainGap:fixed(baseline.cost),hpGap:fixed(hpOnly.cost),selectedGap:fixed(best.cost)});
}
save('proposals',proposals);
console.table(proposals);
const revised=pool.map(c=>edits.get(c)??c);
assert.equal(new Set(revised.map(kit)).size,pool.length);
const confirm=samples(324725,3000);
const convert=rows=>rows.map(([a,b,seed])=>[a.map(c=>edits.get(c)??c),b.map(c=>edits.get(c)??c),seed]);
const results=pool.map(c=>({book:c.book,name:c.name}));
for(const [name,list,rows] of [['original',pool,confirm],['trial',revised,convert(confirm)]]){
 plans.clear();
 for(const [i,c] of list.entries()){
  results[i][name]=scoreSlot(c,rows,target);
  results[i][name+'Forecast']=scoreSlot(c,rows,smart);
 }
 for(const [i,{t}] of selected.entries()){
  const party=t.map(c=>list.find(b=>b.book===c.book));
  elite[i][name+'Check']=partyScore(party,rows,target);
 }
}
save('parties',elite);
for(const key of ['original','trial','originalForecast','trialForecast']){
 const a=results.map(r=>r[key]);
 console.log(key,Math.min(...a),Math.max(...a),fixed(avg(a.map(v=>Math.abs(v-50)))),a.filter(x=>Math.abs(x-50)>10).length);
}
console.log(battles);
// Repeat the same team search on each roster using fresh opponents for final scoring.
// Screen the top 10 by held-out slot score, try all 720 orders, then test the best five.
const stress=[];
for(const [key,list,sub] of [['original',pool,x=>x],['trial',revised,convert]]){
 const qualify=sub(samples(35918,120)),finals=sub(samples(234748,5000));
 for(const [suffix,cfg] of [['',target],['Forecast',smart]]){
  const col=key+suffix;
  const top=results.toSorted((a,b)=>b[col]-a[col]).slice(0,10).map(r=>list.find(c=>c.book===r.book));
  const candidates=[];
  for(const a of top)for(const b of top)for(const c of top)if(a!==b&&b!==c&&a!==c){
   const t=[a,b,c];
   candidates.push({t,train:partyScore(t,qualify,cfg)});
  }
  assert.equal(candidates.length,720);
  for(const {t,train} of candidates.sort((a,b)=>b.train-a.train).slice(0,5)){
   stress.push({roster:key,policy:suffix||'Counter',party:names(t),train,test:partyScore(t,finals,cfg)});
  }
 }
}
save('stress',stress);
console.table(stress);
// Test an independent random mixture of the two player models, including mixed pairings.
const mix=samples(96133,1800);
for(const [name,list,rows] of [['original',pool,mix],['trial',revised,convert(mix)]]){
 for(const [i,c] of list.entries()){
  results[i][name+'Mixed']=pct(rows.map(([a,b,seed],j)=>{
   const t=a.filter(x=>x.book!==c.book).slice(0,2);
   t.splice(j%3,0,c);
   return play([t,b,seed],{...target,plan:!!(j&1),foePlan:!!(j&2)}).score;
  }));
 }
}
save('validation',results);
const check=[];
for(const [key,sub] of [['original',x=>x],['trial',convert]]){
 for(const level of [8,16,24]){
  const rows=sub(samples(353215,6000));
  const cfg={...target,levelA:level,levelB:level};
  const games=rows.map(row=>play(row,cfg));
  const alternate=rows.map(row=>play(row,{...cfg,plan:true,swap:'early'}));
  check.push({roster:key,level,mean:fixed(avg(games.map(x=>x.rounds))),p90:quant(games.map(x=>x.rounds),.9),
   sweep:pct(games.map(x=>x.sweep)),score:pct(games.map(x=>x.score)),forecastEarly:pct(alternate.map(x=>x.score))});
 }
}
save('checks',check);
console.table(check);
// Counterplay test. Find three disjoint answers to each high scoring lineup.
// The search uses one sample. Rematches use fresh seeds and both attack styles.
const answers=[];
for(const [key,list,sub] of [['original',pool,x=>x],['trial',revised,convert]]){
 const randoms=sub(samples(21591,1500));
 const tests=sub(samples(857928,3000));
 for(const policy of ['Counter','Forecast']){
  const best=stress.filter(r=>r.roster===key&&r.policy===policy).sort((a,b)=>b.test-a.test)[0];
  const foe=best.party.split(' / ').map(name=>list.find(c=>c.name===name));
  const scoreAgainst=(t,rows)=>pct(rows.map(([a,,seed],j)=>play([t??a,foe,seed],
   {...target,plan:!!(j&1),foePlan:!!(j&2)}).score));
  const eligible=randoms.filter(([t])=>!t.some(c=>foe.includes(c)));
  const search=eligible.map(([t],i)=>({t,score:scoreAgainst(t,randoms.slice(i%1400,i%1400+16))})).sort((a,b)=>b.score-a.score);
  const used=new Set();
  const randomScore=scoreAgainst(null,tests);
  for(const {t} of search){
   if(t.some(c=>used.has(c)))continue;
   t.forEach(c=>used.add(c));
   const mixed=scoreAgainst(t,tests);
   const counter=pct(tests.map(([,,seed])=>play([t,foe,seed],target).score));
   const forecast=pct(tests.map(([,,seed])=>play([t,foe,seed],smart).score));
   answers.push({roster:key,policy,leader:best.party,randomScore,answer:names(t),mixed,counter,forecast});
   if(used.size===9)break;
  }
  assert.equal(used.size,9);
 }
}
save('answers',answers);
const survivalRows=survival({draft:pool,trial:revised,rules,simulate,random32});
save('survival',survivalRows);
battles+=survivalRows.reduce((n,r)=>n+r.duels,0);
console.log(battles,'total battles');
fs.writeFileSync(new URL('research.json',here),JSON.stringify({battles,...output},null,2)+'\n');
