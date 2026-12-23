// Compare six fixed station hints with unguided rotation on fresh campaigns.
import {pathToFileURL} from 'node:url'
import {proposed} from './captain-study.mjs'
import {regionalOffers} from './regional-offers.mjs'
import {arrange} from './regional-study.mjs'
import {simulate} from './campaign.mjs'

const data=proposed()
const pools=regionalOffers(data)
const hints=[13,89,64,19,11,27]
export const choices=hints.map((id,i)=>{
  const local=pools[i]
  const hint=local.find(o=>o.id===id)
  if(!hint)throw Error('Missing local hint '+id)
  const type=hint.stationSources[0].lureType
  const triple=local.filter(o=>o.stationSources.some(s=>s.lureType===type))
  if(triple.length!==3)throw Error('Expected three offers for the hinted lure')
  return {local,triple,hint}
})

// Separate stream per checkpoint. Changing the station choice must never
// advance the campaign's battle, route or gathering RNG.
function draw(run,region){
  let x=(Math.imul(run,7)+region+0x9e3779b9)>>>0
  x=Math.imul(x^(x>>>16),0x21f0aaad)
  x=Math.imul(x^(x>>>15),0x735a2d97)
  return ((x^(x>>>15))>>>0)/4294967296
}

export function study(runs=3000,offset=140000){
  const result={}
  for(const mode of ['loyal','local','triple','hint']){
    const totals=simulate(data,runs,{
      offset,gather:true,interval:3,items:true,oneItem:true,
      onLeg(i,players,run){
        if(!i||players.length!==3||mode==='loyal')return
        const station=choices[i-1],pool=station[mode]
        const offer=mode==='hint'?station.hint:pool[Math.floor(draw(run,i-1)*pool.length)]
        arrange(players,offer,i-1)
        return 0
      }
    })
    result[mode]=totals.map(row=>row.captain/runs)
  }
  return result
}

const avg=xs=>xs.reduce((a,b)=>a+b,0)/xs.length
const pct=x=>(100*x).toFixed(1)+'%'
const diff=(a,b)=>(a>b?'+':'')+(100*(a-b)).toFixed(1)

function report(){
  const rates=study()
  const row=(label,fn)=>{
    const [loyal,local,triple,hint]=Object.values(rates).map(fn)
    console.log('| '+[label,...[loyal,local,triple,hint].map(pct),diff(local,loyal),diff(hint,local),diff(hint,triple)].join(' | ')+' |')
  }
  console.log('# Do local recruitment hints help?\n')
  console.log('First-attempt player win rates across 3,000 campaigns per policy, paired on IDs 140000–142999. Differences are percentage points. Trail is the shared starting fight. The six later captains measure the effect of repeated recruitment.\n')
  console.log('| Captain | Loyal | Random local | Random hinted lure | Full hint | Local vs loyal | Hint vs local | Hint vs lure |')
  console.log('|---|---:|---:|---:|---:|---:|---:|---:|')
  data.legs.forEach((leg,i)=>row(leg.name,x=>x[i]))
  row('All seven',avg)
  row('After Trail',xs=>avg(xs.slice(1)))
  console.log('\nRandom local rotation trails the loyal team at five of the six later captains. Huskfield is the exception. A lure hint alone nearly matches the loyal team overall, but still falls short at Grotto. Naming the recruit makes the largest difference there. A general instruction to rotate would expose players to a late difficulty spike.\n')
  console.log('## Policies\n')
  console.log('Loyal keeps the first three recruits including the starter, with normal evolution and campaign ordering. The other policies replace the lowest-XP member once per full-party checkpoint. Ties drop the last slot. The level-3 recruit leads the next leg and captain battle when able. Incomplete parties keep gathering. XP, changed lineups and remaining items propagate to later legs.\n')
  console.log('Random local samples uniformly from distinct species reachable by spending a successful local wild draw at the previous station. Random hinted lure samples uniformly from the three choices for the recommended lure. Full hint selects the named species. Random choices use a separate seeded stream and may include repeats.\n')
  console.log('| Station | Accessible species | Hinted lure choices | Full hint |')
  console.log('|---|---:|---|---|')
  choices.forEach(({local,triple,hint},i)=>{
    const name=o=>data.roster[o.id].name
    console.log('| '+[data.legs[i].name.replace(' Captain',''),local.length,triple.map(name).join(', '),name(hint)].join(' | ')+' |')
  })
  console.log('\n## Limits\n')
  console.log('The study uses the original proposed captain trios, including Earth-focused Huskfield. All arms gather to three, use reader attacks and tactical switches, rest every third wild fight and allow one available heal per battle. Checkpoints restore HP and continue after failed attempts. Draws count as failures. Overall rates average captain attempts equally. They do not estimate the chance of clearing every captain without a defeat.\n')
  console.log('The comparison assumes access to the chosen lure without extra fights or travel. Uniform sampling does not model actual lure drop frequencies or player preferences. The result measures team choice under forced rotation. It cannot predict whether players will notice a hint or enjoy collecting. Reproduce with `node tools/balance/rotation-study.mjs`.')
}

if(process.argv[1]&&pathToFileURL(process.argv[1]).href===import.meta.url)report()
