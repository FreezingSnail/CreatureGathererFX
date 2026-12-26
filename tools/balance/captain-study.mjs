// Offline only. Screen ordered pairs of local partners before each authored ace.
import {pathToFileURL} from 'node:url'
import {campaignData} from './campaign-data.mjs'
import {campaignDuel} from './team-engine.mjs'
import {simulate} from './campaign.mjs'

const data=campaignData()
function snapshots(runs,offset,carry,source=data){
  const rows=data.legs.map(()=>[])
  simulate(source,runs,{...scenario(carry,offset),
    onCaptain(i,team,captain,options){
      rows[i].push({team:team.map(m=>({...m})),captain:captain.slice(-1),options})
    }})
  return rows
}
function score(rows,pair){
  let wins=0
  for(const {team,captain,options} of rows){
    const r=campaignDuel(team,[...pair,...captain],data.rule,options)
    if(r.winner===-2)throw Error('Round limit')
    wins+=Number(r.winner===0)
  }
  return 100*wins/rows.length
}
function partner(id,level,move){
  const row=data.roster[id]
  return {...row,id,level,moves:move==null?row.moves:[].concat(move)}
}
function screen(expanded){
  const rested=snapshots(300,0,false),carry=snapshots(300,0,true)
  for(const [i,leg] of data.legs.entries()){
    if(!i && expanded)continue
    const ace=leg.captain.at(-1),pool=leg.wild.filter(w=>w.id!==ace.id)
    const target=(expanded?[90,90,80,80,80,73,73]:[90,86,82,80,78,76,72])[i]
    const candidates=[]
    for(const gap of [0,2,4]){
      const levels=[Math.max(2,ace.level-gap-2),ace.level-gap]
      for(const a of pool)for(const b of pool){
        if(a.id===b.id)continue
        if(expanded && ([9,10].includes(a.id)||[9,10].includes(b.id)||(i===3&&[a.id,b.id].includes(6))))continue
        const kits=id=>expanded || i<2 ? [null,...(data.roster[id].moves.length>1?data.roster[id].moves:[])] : [null]
        for(const x of kits(a.id))for(const y of kits(b.id)){
          const pair=[partner(a.id,levels[0],x),partner(b.id,levels[1],y)]
          const r=score(rested[i],pair),c=score(carry[i],pair)
          const loss=Math.abs(r-target)+Math.abs(c-target)+0.25*Math.abs(r-c)
          candidates.push({loss,r,c,pair:pair.map(m=>[m.id,m.level,m.moves.join('')])})
        }
      }
    }
    candidates.sort((a,b)=>a.loss-b.loss)
    console.log(leg.name,candidates.length)
    for(const {r,c,pair} of candidates.slice(0,expanded?12:6))console.log(r.toFixed(1),c.toFixed(1),JSON.stringify(pair))
  }
}
// Tuples are species ID, level, optional folded attack or attack array.
const preliminary=[
  [[10,4,3],[9,6,0]],
  [[43,8],[41,10,2]],
  [[3,10],[12,12,2]],
  [[6,10],[13,12]],
  [[54,12],[53,14]],
  [[50,16,4],[48,18]],
  [[47,14],[46,16]],
]

const picks=[
  [[10,4,3],[9,6,0]],
  [[43,8],[41,10,2]],
  [[14,10],[12,12,2]],
  [[13,12],[6,14]],
  [[54,12,[2,4]],[53,14,4]],
  [[50,16,4],[48,18]],
  [[58,16],[62,18,4]],
]

export function proposed(plan=picks){
  // Preserve the historical trio proposal independently of the live captain teams.
  return {...data,legs:originalSingleTeams().legs.map((leg,i)=>{
    const pair=plan[i].map(args=>partner(...args))
    const ace={...leg.captain.at(-1)}
    if(i===0)ace.moves=plan===preliminary?[0,4]:[0,2]
    return {...leg,captain:[...pair,ace]}
  })}
}

// Keep the original one-creature fights as an explicit paired baseline (the
// pre-cutover single-creature captains, hardcoded here so they never drift
// with the authored trios in maps/world_map.json).
const originalCaptains=[
  [31,8,[0,2,3,4]],[8,10,[1,3]],[4,12,[2,3]],[29,14,[0,1]],
  [24,16,[0,1,3]],[30,18,[0,2,3]],[5,20,[2,3]],
]
export function originalSingleTeams(source=data){
  return {...source,legs:source.legs.map((leg,i)=>{
    const [id,level,moves]=originalCaptains[i]
    return {...leg,captain:[{...source.roster[id],id,level,moves:moves.slice()}]}
  })}
}

const scenario=(carry,offset)=>({gather:true,interval:carry?3:1,items:carry,oneItem:true,offset})
export function evaluate(runs,offset,source=proposed()){
  return [false,true].map(carry=>simulate(source,runs,scenario(carry,offset)))
}

function shortlist(){
  const source=proposed(preliminary)
  const trials=[false,true].map(c=>snapshots(1500,5000,c,source))
  for(const [i,choices] of [
    [2,[[[33,10,2],[12,12,2]],[[39,10],[12,12,2]],[[14,10],[12,12,2]]]],
    [3,[[[13,10],[60,12,4]],[[13,8],[60,10]],[[36,10,0],[13,12]],[[13,12],[60,14]],[[13,10],[38,12,4]],[[13,12],[36,14,4]],[[13,10],[35,12,4]],[[13,10],[37,12]],[[13,10],[61,12,4]],[[13,12],[6,14]]]],
    [4,[[[54,10],[53,12]],[[54,10],[13,12]],[[55,12,4],[13,14]],[[54,11],[53,13]]]],
    [6,[[[63,14,2],[62,16,4]],[[58,16],[62,18,4]],[[59,14],[62,16,4]],[[47,16],[46,18]],[[47,15],[46,17]],[[45,18,1],[46,20]]]]
  ])for(const pair of [preliminary[i],...choices]){
    console.log(i,JSON.stringify(pair),trials.map(rows=>score(rows[i],pair.map(a=>partner(...a))).toFixed(1)))
  }
}
function refine(){
  const source=proposed(preliminary)
  const trials=[false,true].map(c=>snapshots(600,7000,c,source))
  for(const [i,ids] of [[3,[6,13,35,36,37,38,60,61]],[4,[53,54,55,11,57]],[6,[46,47,58,59,62,63]]]){
    const options=[]
    const kits=id=>{
      const m=data.roster[id].moves
      return Array.from({length:(1<<m.length)-1},(_,i)=>m.filter((_,k)=>(1<<k)&(i+1)))
    }
    const low=i===6?65:75,high=low+(i===6?15:10)
    for(const a of ids)for(const b of ids)if(a!==b)
      for(const x of kits(a))for(const y of kits(b)){
        const peak=data.legs[i].captain.at(-1).level
        const pair=[{...partner(a,peak-4),moves:x},{...partner(b,peak-2),moves:y}]
        const [r,c]=trials.map(rows=>score(rows[i],pair))
        const loss=Math.max(0,r-high,low-r)+Math.max(0,c-high,low-c)+0.1*Math.abs(r-c)
        options.push({loss,r,c,pair:[a,x,b,y]})
      }
    console.log(i,JSON.stringify(options.sort((a,b)=>a.loss-b.loss).slice(0,6)))
  }
}

// Only Dewcap is reopened after the first validation. All options use
// local species absent from the other six trios. Earlier fights are fixed.
function dewcap(){
  const source=proposed()
  const trials=[false,true].map(c=>snapshots(1000,40000,c,source)[3])
  const rows=[]
  for(const [a,b] of [[6,37],[6,13],[13,6],[36,13],[60,13]]){
    for(const level of [8,10,12]){
      const pair=[partner(a,level,[36,60].includes(a)?0:null),partner(b,level+2)]
      const [r,c]=trials.map(rows=>score(rows,pair))
      const loss=100*Math.max(0,75-c,c-85)+10*Math.max(0,r-94)+Math.abs(c-80)+0.5*Math.abs(r-90)
      rows.push({a,b,level,r,c,loss})
    }
  }
  console.table(rows.sort((a,b)=>a.loss-b.loss))
}

function report(){
  const runs=5000,offset=50000
  const [rested,carry]=evaluate(runs,offset)
  const [oldRest,oldCarry]=evaluate(runs,offset,originalSingleTeams())
  const {legs}=proposed()
  const types=['Spirit','Water','Earth','Fire','Plant']
  const describe=m=>data.roster[m.id].name+' (#'+m.id+') L'+m.level+' '+m.moves.map(t=>types[t]).join('/')
  const pct=n=>(100*n/runs).toFixed(1)+'%'
  console.log('# Seven three-member captain teams\n')
  console.log('These historical picks predate the current wild tables and captain teams. All 14 partners are distinct. Species numbers are zero-based IDs. Listed types are attacks. Every creature keeps its native defenses. Each ace retains its original species and level. Only Trail changes the ace kit. Trail keeps the reader persona at 25%. The six other captains retain the default tier preference without reads.\n')
  console.log('| Captain | Lead | Second | Ace |')
  console.log('|---|---|---|---|')
  for(const leg of legs)console.log('| '+[leg.name,...leg.captain.map(describe)].join(' | ')+' |')
  console.log('\n## First-attempt player wins\n')
  console.log('| Captain | Goal | Original rested | Trio rested | Original carry | Trio carry | Trio mean items per leg |')
  console.log('|---|---|---:|---:|---:|---:|---:|')
  for(const [i,leg] of legs.entries()){
    const target=i<2?'85–95%':i<5?'75–85%':'65–80%'
    console.log('| '+[leg.name,target,pct(oldRest[i].captain),pct(rested[i].captain),pct(oldCarry[i].captain),pct(carry[i].captain),(carry[i].used/runs).toFixed(2)].join(' | ')+' |')
  }
  console.log('\nEach case uses 5,000 complete campaigns with the same held-out run IDs 50000–54999. Both gather recruits and use the reader player with tactical switches. Rested heals before each fight and spends no items. Carry rests every third wild fight and may spend at most one available heal per battle. Item counts include wild fights and the captain. Bag depletion carries forward. Checkpoints restore HP and allow later tests after a defeat. Draws count as failures. These are simulated attempts, with sampling uncertainty up to about ±1.4 percentage points at 95% confidence.\n')
  console.log('The earlier validation on IDs 30000–34999 put Dewcap with squid L10 and Sporeling L12 at 87.2% rested and 68.4% carry. Its carry rate was close to the final captain. We reopened only Dewcap. The `--dewcap` pass compared 15 local pairs and level combinations on IDs 40000–40999, prioritizing 75–85% carry and preferring rested below 94%. Cloud L12 and squid L14 scored 91.8% rested and 81.0% carry in selection. This trades an easier rested fight for a more forgiving midgame after several wild encounters. The table uses a fresh validation sample.\n')
  console.log('## Selection and reproduction\n')
  console.log('Run `node tools/balance/captain-study.mjs` from the FX root. Screening uses saved pre-fight states. Verification reruns the campaign with all seven proposed lineups installed in memory. The shortlist balances both cases and favors distinct local species. Targets are design goals. The 50000–54999 validation range was reserved until all seven lineups were fixed.\n')
  console.log('The optional `--screen` repeats the original 300-run ordered-pair screen. `--expanded` also tries single moves beyond Shellstone while reserving Trail partners. `--shortlist` compares selected alternatives on 1,500 runs from ID 5000. `--refine` tests attack subsets for selected Dewcap, Market and Grotto partners on 600 runs from ID 7000. Trail was tuned separately.')
}

if(process.argv[1] && pathToFileURL(process.argv[1]).href===import.meta.url){
  switch(process.argv[2]){
    case '--dewcap': dewcap(); break
    case '--screen': screen(false); break
    case '--expanded': screen(true); break
    case '--shortlist': shortlist(); break
    case '--refine': refine(); break
    case undefined: report(); break
    default: throw Error('Unknown study mode')
  }
}
