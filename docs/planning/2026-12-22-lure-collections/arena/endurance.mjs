import assert from 'node:assert/strict';
import fs from 'node:fs';
export function study({simulate,randomParty,random32,chipModes,pools,attackHit,rule,here}){
for(const mask of Object.keys(rule.hits))for(let i=0;i<5;i++)for(let j=0;j<5;j++){
 const v=rule.hits[mask][i][j];
 assert.equal(attackHit(rule,'guard',i,j,mask,mask),rule.chart[i][j]===0.5&&rule.hits[mask][j][j]===9?0:v);
 assert.equal(attackHit(rule,'current',i,j,mask,mask),v);
 assert.equal(attackHit(rule,'half',i,j,mask,mask),rule.chart[i][j]===0.5?v/2:v);
 assert.equal(attackHit(rule,'zero',i,j,mask,mask),rule.chart[i][j]===0.5?0:v);
}
const bonus=(a,b)=>a.moves.some(m=>rule.hits[b.mask][m][m]===9);
const rows=[];
for(const level of [8,16,31]){
 const pool=pools.draft.filter(c=>c.final);
 const favorable=pool.flatMap(a=>pool.filter(b=>bonus(a,b)&&!bonus(b,a)).map(b=>[a,b]));
 const rand={value:42};
 const teams=Array.from({length:3000},()=>[randomParty(pool,rand),randomParty(pool,rand),random32(rand)]);
 const mutual=pool.flatMap(a=>pool.filter(b=>a!==b&&bonus(a,b)&&bonus(b,a)).map(b=>[a,b]));
 const trades=teams.map(()=>[...mutual[random32(rand)%mutual.length],random32(rand)]);
 for(const chip of Object.keys(chipModes)){
  const opts={levelA:level,levelB:level,curve:'current',policy:'reader',chip};
  let wins=0,close=0,draws=0,rounds=0,sweeps=0;
  const hp=[];
  for(const [a,b] of favorable)for(let seed=1;seed<=32;seed++){
   const g=simulate([[a],[b]],{...opts,seed:Math.imul(seed,2654435761)>>>0},rule);
   assert.notEqual(g.winner,-2);
   if(g.winner===-1)draws++;
   if(g.winner!==0)continue;
   wins++;
   const left=g.sides[0].health[0]/g.sides[0].max[0];
   hp.push(left);if(left<=.25)close++;
  }
  for(const [a,b,seed] of teams){
   const g=simulate([a,b],{...opts,seed},rule);
   assert.notEqual(g.winner,-2);
   rounds+=g.round;
   if(g.winner>=0){
    const s=g.sides[g.winner];
    if(s.swaps===0&&s.active===0)sweeps++;
   }
  }
  let tradeWins=0,tradeClose=0;
  for(const [a,b,seed] of trades){
    const g=simulate([[a],[b]],{...opts,seed},rule);
    assert.notEqual(g.winner,-2);
    if(g.winner<0)continue;
    const s=g.sides[g.winner];
    tradeWins++;
    if(s.health[0]<=s.max[0]/4)tradeClose++;
  }
  hp.sort((a,b)=>a-b);
  rows.push({level,chip,pairs:favorable.length,duels:favorable.length*32,wins,draws,
   medianLeft:100*hp[Math.floor(hp.length/2)],lowPct:100*close/wins,meanRounds:rounds/teams.length,
   tradeWins,tradeLowPct:100*tradeClose/tradeWins,sweepPct:100*sweeps/teams.length});
 }
}
fs.writeFileSync(new URL('endurance.csv',here),[Object.keys(rows[0]),...rows.map(r=>Object.values(r))].map(a=>a.join(',')).join('\n')+'\n');
console.table(rows);
return rows;
}
