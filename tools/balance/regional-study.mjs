// Offline experiments on the proposed captain trios. No game data writes.
import {pathToFileURL} from 'node:url'
import {regionalOffers} from './regional-offers.mjs'
import {proposed} from './captain-study.mjs'
import {simulate,award} from './campaign.mjs'
import {campaignDuel} from './team-engine.mjs'
import {hp} from './sweep.mjs'

const data=proposed()
const name=id=>data.roster[id].name
const pct=x=>(100*x).toFixed(1)+'%'
const pp=x=>(x>0?'+':'')+(100*x).toFixed(1)
const mean=xs=>xs.reduce((a,b)=>a+b,0)/xs.length
const carry={gather:true,interval:3,items:true,oneItem:true}
const max=m=>hp(m.seed,m.level)
function win(team,captain,options){
  const r=campaignDuel(team,captain,data.rule,options)
  if(r.winner===-2)throw Error('Round limit')
  return Number(r.winner===0)
}

function recruit({id,level},origin){
  const m={...data.roster[id],id,original:id,origin,slot:0,level,xp:level**3}
  m.hp=max(m)
  return m
}

// Reuse the same evolution and learn path, forcing one threshold per step.
// This is a matched-level sensitivity check, never part of route training.
export function matched(offer,incumbent,origin){
  const m=recruit(offer,origin)
  if(incumbent.level>24)throw Error('Level exceeds campaign cap')
  if(m.level>incumbent.level)throw Error('Recruit exceeds matched level')
  while(m.level<incumbent.level){
    m.xp=(m.level+1)**3-1
    award(m,24,24,data)
  }
  const hp=Math.min(incumbent.hp,max(m))
  return [{...incumbent,hp},{...m,hp}]
}

// The two unchanged members keep their relative slot order. On ties
// replace the highest slot, preserving the original starter when possible.
export function arrange(players,offer,origin,reserve=false){
  const order=players.slice().sort((a,b)=>a.slot-b.slot)
  const weakest=order.reduce((a,b)=>a.xp<b.xp?a:b)
  const lead=offer?recruit(offer,origin):weakest
  const next=order.filter(m=>m!==weakest)
  if(reserve)next.push(lead)
  else next.unshift(lead)
  next.forEach((m,i)=>m.slot=i)
  players.splice(0,players.length,...next)
}

// 'keep' preserves campaign ordering. null moves the incumbent to the
// front. A recruit object replaces it. Compare only already full parties.
export function routes(plan,runs,offset,reserve=false){
  const records=data.legs.map(()=>[])
  const last=Math.max(...Object.keys(plan).map(Number))
  let eligible=false,owned
  simulate({...data,legs:data.legs.slice(0,last+1)},runs,{...carry,offset,
    onLeg(i,players){
      owned=false
      eligible=players.length===3
      if(!(i in plan)||!eligible||plan[i]==='keep')return
      owned=plan[i] && players.some(m=>m.id===plan[i].id || m.original===plan[i].id)
      arrange(players,plan[i],i-1,reserve)
      return reserve?2:0
    },
    onCaptain(i,team,captain,options){
      if(!(i in plan))return
      const copy=team.map(m=>({...m}))
      records[i].push({eligible,owned,team:copy,captain,options,won:win(copy,captain,options)})
    }
  })
  return records
}

function paired(a,b){
  const diff=a.map((x,i)=>x-b[i])
  const delta=mean(diff)
  const error=Math.sqrt(mean(diff.map(x=>(x-delta)**2))/(diff.length-1))
  return {rate:mean(a),base:mean(b),delta,margin:1.96*error}
}

export function compare(i,offers,runs,offset,reserve=false){
  const control=routes({[i]:null},runs,offset,reserve)[i]
  const keep=routes({[i]:'keep'},runs,offset)[i]
  const indices=control.flatMap((r,k)=>r.eligible?[k]:[])
  if(indices.length<2)throw Error('Too few complete parties')
  const policy=indices.map(k=>keep[k].won)
  const baseline=indices.map(k=>control[k].won)
  const results=offers.map(offer=>{
    const trial=routes({[i]:offer},runs,offset,reserve)[i]
    const trained=[],incumbents=[],actual=[],levels=[],forms=new Map()
    for(const k of indices){
      const {team,captain,options}=control[k]
      const [old,next]=matched(offer,team[0],i-1)
      incumbents.push(win([old,...team.slice(1)],captain,options))
      trained.push(win([next,...team.slice(1)],captain,options))
      const lead=trial[k].team[0]
      levels.push(lead.level)
      forms.set(lead.id,(forms.get(lead.id)??0)+1)
      actual.push(trial[k].won)
    }
    const fresh=indices.filter(k=>!trial[k].owned)
    const novel=fresh.length>1?paired(fresh.map(k=>trial[k].won),fresh.map(k=>control[k].won)):null
    return {offer,n:indices.length,owned:1-fresh.length/indices.length,novel,forms,level:mean(levels),
      actual:paired(actual,baseline),policy:paired(actual,policy),trained:paired(trained,incumbents)}
  })
  return results.sort((a,b)=>b.actual.delta-a.actual.delta||b.trained.delta-a.trained.delta||a.offer.id-b.offer.id)
}

const transition=i=>[i-1,i].map(k=>data.legs[k].name.replace(' Captain','')).join(' → ')
function table(labels,rows){
  console.log('| '+labels.join(' | ')+' |')
  console.log('|'+labels.map(()=>'---').join('|')+'|')
  for(const row of rows)console.log('| '+row.join(' | ')+' |')
  console.log()
}
const effect=r=>r?pp(r.delta)+' ± '+(r.margin*100).toFixed(1):'—'
const form=r=>[...r.forms].sort((a,b)=>b[1]-a[1]).map(([id,n])=>name(id)+' '+pct(n/r.n)).join(', ')
const species=r=>name(r.offer.id)+' (#'+r.offer.id+')'
function source(offer,region){
  return offer.stationSources.map(s=>'Type '+s.lureType+' from '+s.foes.map(f=>
    name(f.id)+' '+data.draw(f.id,region).chance+'%').join(', ')).join(' / ')
}
function repeated(plan,runs,offset){
  const ids=Object.keys(plan).map(Number)
  const policy=option=>Object.fromEntries(ids.map(i=>[i,option]))
  const keep=routes(policy('keep'),runs,offset)
  const order=routes(policy(null),runs,offset)
  const trial=routes({0:'keep',...plan},runs,offset)
  const examples=trial.map((rows,i)=>{
    const counts=new Map()
    for(const {team} of rows){
      const key=team.map(m=>m.id).join(',')
      counts.set(key,(counts.get(key)??0)+1)
    }
    const [key,n]=[...counts].sort((a,b)=>b[1]-a[1])[0]
    return [data.legs[i].name,key.split(',').map(name).join(' / '),n,pct(n/runs)]
  })
  const rates=ids.map(i=>{
    const wins=rs=>rs[i].map(r=>r.won)
    const a=paired(wins(trial),wins(order)),b=paired(wins(trial),wins(keep))
    return [transition(i),pct(b.base),pct(a.base),pct(a.rate),effect(a),effect(b)]
  })
  return {rates,examples}
}

export function report(offers){
  const screenRuns=500,runs=3000,offset=70000
  const plan={},screens=[],leads=[],reserves=[]
  for(let i=1;i<data.legs.length;i++){
    const rows=compare(i,offers[i-1],screenRuns,60000)
    if(!rows.length)throw Error('No station candidates for '+transition(i))
    const offer=plan[i]=rows[0].offer
    screens.push(...rows.map(r=>[transition(i),species(r),pp(r.actual.delta),pp(r.trained.delta)]))
    leads.push(compare(i,[offer],runs,offset)[0])
    reserves.push(compare(i,[offer],runs,offset,true)[0])
  }
  console.log('# Recruiting for the next captain\n')
  console.log('Each row starts from an ordinary gathered party entering the next area. The station recruit replaces the lowest-XP member and leads both wild and captain battles. Keep uses the unchanged campaign order. Control gives the same lead role to that incumbent. All effects are paired changes in first-attempt player wins in percentage points, with approximate 95% margins. Species IDs start at zero.\n')
  table(['Transition','Level 3 station pick','Local lure foes and draw rates','Full parties','Keep','Control','Recruit','vs control','vs keep'],
    leads.map((r,k)=>[transition(k+1),species(r),source(r.offer,k),r.n,pct(r.policy.base),pct(r.actual.base),pct(r.actual.rate),effect(r.actual),effect(r.policy)]))
  console.log('All six selected recruits improved wins against both comparison groups in this model. The smallest improvement was cloud against Shellstone, where the usual party already won over nine times in ten. The largest lead-training gains against unchanged play came from BorerBit and flickerfly. The high win rates suggest little challenge remains in some matchups.\n')
  console.log('## Training and ownership\n')
  console.log('The form breakdown and mean level include fainted members. Already present counts an exact species match or a member originally recruited as that species in the starting party. New only excludes those parties and reports the change against the aligned control. Reserve trains in slot three and leads at the captain, compared to the incumbent following the same schedule.\n')
  table(['Destination','Lead form at captain','Mean level','Already present','New only','Reserve form','Reserve level','Reserve control','Reserve win','vs reserve control','vs keep'],
    leads.map((r,k)=>{
      const s=reserves[k]
      return [data.legs[k+1].name,form(r),r.level.toFixed(1),pct(r.owned),effect(r.novel),form(s),s.level.toFixed(1),pct(s.actual.base),pct(s.actual.rate),effect(s.actual),effect(s.policy)]
    }))
  console.log('The gains persist under both training orders, although their size changes. Reserve training helps cuircuit and billow in particular. Syrupip wins less often after reserve training despite reaching a higher level. Training order changes party attrition, enemy levels, evolution and item spending together.\n')
  console.log('## Equal training and HP\n')
  console.log('Replay the control captain fight with a replacement advanced through the normal evolution and learn thresholds to the incumbent’s level. Give both the lower of the incumbent’s current HP and the recruit’s maximum. A KO stays down. Both use the same allies, bag and seed. This isolates the matchup from most training and attrition effects. It does not estimate the time needed to reach that level.\n')
  table(['Destination','Control','Matched recruit','Effect'],leads.map((r,k)=>[data.legs[k+1].name,pct(r.trained.base),pct(r.trained.rate),effect(r.trained)]))
  console.log('## Rotate after every region\n')
  console.log('Carry the entire changed party, XP and bag forward, replacing the current weakest after every checkpoint with a full party. Incomplete parties keep gathering. These cumulative outcomes include all 3,000 runs.\n')
  const rotation=repeated(plan,runs,offset)
  table(['Transition','Keep','Reorder each leg','Rotate','vs reorder','vs keep'],rotation.rates)
  console.log('Most common ordered party at each captain, counting current forms before automatic promotion of a fainted lead. Each row is a separate mode. They need not occur on a single route.\n')
  table(['Captain','Party in slot order','Runs','Share'],rotation.examples)
  console.log('The most common parties often retain two familiar members. Replacing the lowest-XP slot can repeatedly cycle out the previous recruit. These are situational counter picks and do not establish that switching the whole party is useful.\n')
  console.log('## Scope and selection\n')
  console.log('Run `node tools/balance/regional-study.mjs` from the FX root. The study uses proposed captain trios, gathering to three, rest every third fight, one available item per battle, reader attacks and tactical switches. Rest at each checkpoint, including after a failed first attempt. Ties replace the highest slot. Other members retain their relative wild order and sort by XP behind the nominated captain lead. A fainted lead is skipped. Draws count as failed attempts.\n')
  console.log('Training uses the same routes, encounter species and initial battle seeds in each arm. Foe levels can change with the party. Only survivors of wild wins earn scaled XP. The simulation carries item costs and handles evolution and learned moves. A candidate is assumed acquired at the prior station, without charging lure collection, station trips or extra training. This measures value once acquired. The study permits duplicates and does not track storage.\n')
  console.log('All eligible station picks were screened on run IDs 60000–60499. Rank by the level-3 lead effect against the aligned control, then the matched effect, then lower ID. Only the first pick per transition advances to validation on 70000–72999. Intervals use the standard error of within-run win differences, without multiple-comparison correction. The screening table below is exploratory.\n')
  table(['Transition','Candidate','Lead effect','Matched effect'],screens)
}

if(process.argv[1] && pathToFileURL(process.argv[1]).href===import.meta.url){
  report(regionalOffers(data))
}
