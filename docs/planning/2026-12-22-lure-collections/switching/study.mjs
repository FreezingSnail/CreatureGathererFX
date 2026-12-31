// Run from any directory: node study.mjs. Only this study's outputs are written.
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {fileURLToPath} from 'node:url';
import {charts,roster} from '../../../../tools/balance/run.mjs';
import {duel as baseline} from '../../../../tools/balance/team-engine.mjs';
const dir=new URL('.',import.meta.url);
const engine=new URL('../../../../tools/balance/team-engine.mjs',dir);
const rule=charts()[0];
const pool=roster(fileURLToPath(new URL('../round2/roster.csv',dir))).filter(a=>a.final);
assert.equal(pool.length,78);
// Instrument an in-memory copy so the committed simulator and firmware stay unchanged.
let code=fs.readFileSync(engine,'utf8');
function change(from,to){
  assert.equal(code.split(from).length,2,from);
  code=code.replace(from,to);
}
change('./sweep.mjs',new URL('./sweep.mjs',engine).href);
change('const SWITCH_HIT = 6;', 'let SWITCH_HIT = 14, mode, entries, knocks, hpLost;');
change('const level = options.level ?? 16;',`
  const level=options.level;
  SWITCH_HIT=options.base;
  mode=options.mode;
  entries=knocks=hpLost=0;`);
change('return Math.max(1, Math.round(SWITCH_HIT * modifier));',`
  const base=SWITCH_HIT==='guard' ? (modifier===0.5?6:14) : SWITCH_HIT;
  return Math.round(base*modifier);`);
change('if (rules.chart[lastAttack][team[current].moves[i]] !== 2) return -1;',`
    if (mode==='strict' ? rules.chart[lastAttack][team[current].moves[i]] !== 2 :
        ['noCounter','patient','escape','safe'].includes(mode) ? rules.chart[lastAttack][team[current].moves[i]] === 0.5 :
        rules.hits[team[current].mask][lastAttack][lastAttack]!==9) return -1;`);
change('if (!hasCounter || !notWeak) continue;',`
    if (!hasCounter || !notWeak) continue;
    if ((mode==='escape'||mode==='safe') && rules.hits[team[current].mask][lastAttack][lastAttack]!==9) continue;
    if ((mode==='patient'||mode==='safe') && hps[candidate]<=21) continue;
    if ((mode==='resist'||mode==='repeat') && rules.hits[team[candidate].mask][lastAttack][lastAttack]!==3) continue;`);
change('while (rounds < MAX_ROUNDS', 'let priorA=-1,priorB=-1,allowA=true,allowB=true; while (rounds < MAX_ROUNDS');
for(const [side,other] of [['A','B'],['B','A']]){
  change('options.swap'+side+' ?', 'options.swap'+side+' && ((mode!=="patient"&&mode!=="safe") || allow'+side+') && (mode!=="repeat" || prior'+other+'===last'+other+') ?');
  change('last'+side+' = move'+side+';', 'prior'+side+'=last'+side+'; last'+side+' = move'+side+';');
}
change('rounds++;',`
    allowA=targetA<0&&targetB<0&&hpA[activeA]>0&&hpB[activeB]>0;
    allowB=allowA;
    rounds++;`);
change('damageA = incomingDamage(moveB, teamA[activeA], rule);',`
  damageA = incomingDamage(moveB, teamA[activeA], rule);
  entries++; knocks+=damageA>=hpA[activeA]; hpLost+=Math.min(damageA,hpA[activeA]);`);
change('return {winner, rounds, switches, attacks};','return {winner, rounds, switches, attacks,entries,knocks,hpLost};');
const {duel}=await import('data:text/javascript;base64,'+Buffer.from(code).toString('base64'));
function sample(seed,n){
  let x=seed;
  function next(){x^=x<<13;x^=x>>>17;x^=x<<5;return x>>>0}
  function party(){
    const t=[];
    while(t.length<3){const a=pool[next()%pool.length];if(!t.includes(a))t.push(a)}
    return t;
  }
  const pairs=[];
  for(let i=0;i<n;i++){
    const a=party(),b=party(),seed=next();
    pairs.push([a,b,seed],[b,a,seed]);
  }
  return pairs;
}
const value=g=>g.winner===0?1:g.winner===1?0:0.5;
function run(policy,level,seed,n){
  const cases=sample(seed,n).map(([a,b,seed])=>{
    const opts={level,seed,policyA:'reader',policyB:policy};
    const ref=baseline(a,b,rule,opts);
    return {a,b,opts,ref};
  });
  for(const mode of ['strict','noCounter','weak','resist','repeat','patient','escape','safe'])for(const base of [14,10,6,'guard',0]){
    const row={policy,level,seed,mode,base,n:cases.length,used:0,swaps:0,entries:0,knocks:0,hpLost:0,better:0,worse:0,delta:0,sq:0,ref:0,score:0,rounds:0,bothRounds:0,bothSwaps:0,stayRounds:0,timeout:0};
    let paired=0;
    for(const [i,{a,b,opts,ref}] of cases.entries()){
      const solo=duel(a,b,rule,{...opts,mode,base,swapA:true});
      const both=duel(a,b,rule,{...opts,mode,base,swapA:true,swapB:true});
      if(base===6&&mode==='strict'&&i<100){
        for(const [game,swapB] of [[solo,false],[both,true]]){
          const {entries,knocks,hpLost,...actual}=game;
          assert.deepEqual(actual,baseline(a,b,rule,{...opts,swapA:true,swapB}));
        }
      }
      if(!solo.switches[0])assert.equal(ref.winner,solo.winner);
      const diff=value(solo)-value(ref);
      paired+=diff;
      if(i%2){row.sq+=(paired/2)**2;paired=0}
      row.used+=solo.switches[0]>0;
      row.swaps+=solo.switches[0];
      row.entries+=solo.entries;row.knocks+=solo.knocks;row.hpLost+=solo.hpLost;
      row.better+=diff>0;row.worse+=diff<0;
      row.delta+=diff;row.ref+=value(ref);row.score+=value(solo);
      row.rounds+=solo.rounds;row.stayRounds+=ref.rounds;
      row.bothRounds+=both.rounds;row.bothSwaps+=both.switches[0]+both.switches[1];
      row.timeout+=[ref,solo,both].filter(g=>g.winner===-2).length;
    }
    assert.equal(row.timeout,0);
    results.push(row);
  }
}
const results=[];
for(const seed of [42,101,303]){
  for(const level of [8,16,31])run('reader',level,seed,level===16?3000:1000);
  run('tier',16,seed,1000);
  run('uniform',16,seed,1000);
  console.log('Verified seed',seed);
}
fs.writeFileSync(new URL('trials.csv',dir),[Object.keys(results[0]),...results.map(Object.values)].map(r=>r.join(',')).join('\n')+'\n');
