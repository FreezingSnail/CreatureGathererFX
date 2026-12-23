// Check the original near-KO concern on both rosters at the selected level and growth.
import assert from 'node:assert/strict';
export function survival({draft,trial,rules,simulate,random32}){
const rows=[];
for(const [roster,pool] of Object.entries({draft,trial})){
 const strong=(a,b)=>a.moves.some(m=>rules.hits[b.mask][m][m]===9);
 for(const mutual of [false,true]){
  const pairs=pool.flatMap(a=>pool.filter(b=>b!==a&&strong(a,b)&&strong(b,a)===mutual).map(b=>[[a],[b]]));
  for(const chip of ['current','half']){
   const rng={value:45177},hp=[];
   let wins=0,draws=0,low=0;
   for(const t of pairs)for(let j=0;j<16;j++){
    const g=simulate(t,{levelA:24,levelB:24,chip,curve:'half',policy:'reader',seed:random32(rng)},rules);
    assert.notEqual(g.winner,-2);
    if(g.winner===-1){draws++;continue}
    if(g.winner===0)wins++;
    if(!mutual&&g.winner===1)continue;
    const s=g.sides[g.winner],left=s.health[0]/s.max[0];
    hp.push(left);
    if(left<=.25)low++;
   }
   hp.sort((a,b)=>a-b);
   const pct=x=>Number((100*x).toFixed(2));
   rows.push({roster,mutual,chip,pairs:pairs.length,duels:pairs.length*16,draws,
    favoredWin:mutual?'':pct(wins/(pairs.length*16)),medianLeft:pct(hp[Math.floor(hp.length/2)]),low:pct(low/hp.length)});
  }
 }
}
return rows;
}
