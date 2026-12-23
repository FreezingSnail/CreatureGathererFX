// Offline only. The Huskfield lineup cannot affect its own entry state,
// so replay the same pre-captain snapshots for every candidate.
import {pathToFileURL} from 'node:url'
import {proposed} from './captain-study.mjs'
import {regionalOffers} from './regional-offers.mjs'
import {arrange} from './regional-study.mjs'
import {simulate} from './campaign.mjs'
import {campaignDuel} from './team-engine.mjs'
import {hp} from './sweep.mjs'

const data=proposed()
const leg=data.legs[2]
export const original=leg.captain.map(m=>({...data.roster[m.id],...m}))
const offers=regionalOffers(data)[1]
const borer=offers.find(o=>o.id===89)
const names=['Spirit','Water','Earth','Fire','Plant']
const label=team=>team.map(m=>m.name+' L'+m.level+' '+m.moves.map(t=>names[t]).join('/')).join(' · ')
const mean=xs=>xs.reduce((s,x)=>s+x,0)/xs.length

export function candidates(substitute=false){
  const result=[]
  for(const slot of substitute?[0,1]:[-1]){
    for(const id of substitute?leg.wild.map(m=>m.id):[null]){
      if(original.some(m=>m.id===id))continue
      const kits=original.map((m,i)=>{
        const species=i===slot?id:m.id
        const row=data.roster[species]
        return Array.from({length:(1<<row.moves.length)-1},(_,mask)=>({
          ...row,id:species,level:m.level,moves:row.moves.filter((_,j)=>(1<<j)&(mask+1))
        }))
      })
      for(const a of kits[0])for(const b of kits[1])for(const c of kits[2])result.push([a,b,c])
    }
  }
  return result
}

export function snapshots(runs,offset,offer='keep',reserve=false,rested=false,policyA='reader'){
  const rows=[]
  let complete=false
  simulate({...data,legs:data.legs.slice(0,3)},runs,{
    offset,policyA,gather:true,items:!rested,oneItem:true,interval:rested?1:3,
    onLeg(i,players){
      if(i!==2)return
      complete=players.length===3
      if(!complete||offer==='keep')return
      arrange(players,offer,1,reserve)
      return reserve?2:0
    },
    onCaptain(i,team,captain,options){
      if(i===2&&complete)rows.push({team:team.map(m=>({...m})),options})
    }
  })
  return rows
}
function results(rows,foes){
  return rows.map(({team,options})=>{
    const r=campaignDuel(team,foes,data.rule,options)
    if(r.winner===-2)throw Error('Round limit')
    return Number(r.winner===0)
  })
}
function score(rows,foes){return 100*mean(results(rows,foes))}
function changes(team){
  return team.filter((m,i)=>m.id!==original[i].id||m.moves.join()!==original[i].moves.join()).length
}
export function coverage(){
  const rows=[]
  for(const slot of [0,1]){
    for(const moves of [[1],[1,2],[1,4],[1,2,4]]){
      if(!slot&&moves.includes(4))continue
      for(const team of candidates()){
        if(team[slot].moves.join()!=='2')continue
        rows.push(team.map((m,i)=>i===slot?{...m,moves}:m))
      }
    }
  }
  return rows
}
export function screen(runs=1000,offset=110000,teams=[...candidates(),...candidates(true)]){
  const samples=['keep',borer].map(o=>snapshots(runs,offset,o))
  samples.push(snapshots(runs,offset,borer,true))
  return teams.map(team=>{
    const [keep,lead,reserve]=samples.map(rows=>score(rows,team))
    const gap=lead-keep
    const penalty=Math.max(0,75-keep,keep-85)+Math.max(0,5-gap,gap-15)+Math.max(0,lead-95)+Math.max(0,reserve-95)
    return {team,keep,lead,reserve,gap,penalty,changes:changes(team)}
  }).sort((a,b)=>a.penalty-b.penalty||a.changes-b.changes)
}
// Follow-up grid. Change one partner’s level or reverse the two positions.
export function variants(){
  const out=[]
  for(const t of coverage()){
    for(const level of [4,6,8,10,12]){
      const slot=t[0].moves.includes(1)?0:1
      if(level!==t[slot].level)out.push(t.map((m,i)=>i===slot?{...m,level}:m))
    }
    out.push([t[1],t[0],t[2]])
  }
  for(const t of candidates())out.push([t[1],t[0],t[2]])
  return out
}

// Favor gentler Water exposure after the first partner.
export function followup(){
  const rows=[]
  for(const id of [12,32,33,34])for(const level of [4,6,8,10]){
    for(const moves of [[1],[1,2],[1,4]]){
      for(const ace of [[2,3],[3]]){
        rows.push([{...data.roster[id],id,level:12,moves:[4]},
          {...original[0],level,moves},{...original[2],moves:ace}])
      }
    }
  }
  return rows
}

export function singleSlot(){
  const rows=[]
  for(const slot of [0,1])for(let bits=2;bits<32;bits++){
    const moves=[0,1,2,3,4].filter(t=>bits&(1<<t))
    if(!moves.includes(1)||moves.length>4)continue
    for(const level of [4,6,8,original[slot].level])
      rows.push(original.map((m,i)=>i===slot?{...m,level,moves}:m))
  }
  return rows
}

// Freeze these before the independent validation campaigns.
function exception(level){
  return [{...original[1],moves:[4]},{...original[0],level,moves:[1]},{...original[2],moves:[3]}]
}
export const checks=[
  ['Proposed',original],
  ['Native replacement',[original[0],{...data.roster[3],id:3,level:12},{...original[2],moves:[2]}]],
  ['One slot',[original[0],{...original[1],level:4,moves:[1,4]},original[2]]],
  ['Water L10',exception(10)],
  ['Water L8',exception(8)]
]
const show=x=>x.toFixed(1)
const delta=(x,y)=>(x>y?'+':'')+show(x-y)
function table(head,rows){
  console.log('| '+head.join(' | ')+' |')
  console.log('|'+head.map(()=>'---').join('|')+'|')
  for(const row of rows)console.log('| '+row.join(' | ')+' |')
  console.log()
}
function validate(runs,offset){
  const sample=(offer,reserve=false,rested=false,policy='reader')=>snapshots(runs,offset,offer,reserve,rested,policy)
  const rows=[sample('keep'),sample(null),sample(borer),sample(null,true),sample(borer,true)]
  const extra=[sample('keep',false,true),sample(borer,false,true),sample('keep',false,false,'tier'),sample(borer,false,false,'tier')]
  const carry=[],sensitivity=[]
  for(const [key,team] of checks){
    const [keep,control,lead,bench,trained]=rows.map(r=>score(r,team))
    carry.push([key,...[keep,control,lead].map(show),delta(lead,keep),delta(lead,control),show(bench),show(trained),delta(trained,keep),delta(trained,bench)])
    sensitivity.push([key,...extra.map(r=>show(score(r,team)))])
  }
  console.log('Eligible carry and rested parties per arm',rows[0].length,'and',extra[0].length,'respectively.\n')
  table(['Lineup','Keep','Reorder','Lead','vs keep','vs reorder','Reserve control','Reserve','vs keep','vs reserve control'],carry)
  table(['Lineup','Rested keep','Rested lead','Tier keep','Tier lead'],sensitivity)
  console.log('## Reserve diagnosis for Water L8\n')
  table(['Training','BorerBit level','HP','KO %','Allies level','Allies total HP','Ally KO %','Refill allies','Refill BorerBit','Refill all'],[rows[2],rows[4]].map((group,k)=>{
    const avg=fn=>show(mean(group.map(({team})=>fn(...team))))
    const refill=mode=>show(score(group.map(({team,options})=>({options,
      team:team.map((m,i)=>mode==='all'||(mode==='lead')===(i===0)?{...m,hp:hp(m.seed,m.level)}:m)
    })),exception(8)))
    return [k?'Reserve':'Lead',avg(a=>a.level),avg(a=>a.hp),avg(a=>a.hp?0:100),
      avg((a,b,c)=>(b.level+c.level)/2),avg((a,b,c)=>b.hp+c.hp),avg((a,b,c)=>b.hp&&c.hp?0:100),
      refill('allies'),refill('lead'),refill('all')]
  }))
  console.log('Ally KO counts parties with at least one veteran down. Refills replay the same captain snapshot with only the indicated HP restored, preserving levels, kits, inventory and battle seed.\n')
  console.log('## Alternate station recruits trained in front\n')
  const counters=offers.map(o=>{
    const group=o.id===89?rows[2]:sample(o)
    return [data.roster[o.id].name+' #'+o.id,...[original,exception(8)].map(t=>show(score(group,t)))]
  })
  table(['Shellstone recruit','Proposed','Water L8'],counters)
}

function report(){
  console.log('# Huskfield and BorerBit\n')
  console.log('The native kits leave BorerBit almost certain to win. The most useful experiment for a player training it in front is Water L8. It preserves the ordinary carry target while cutting the advantage to about ten points. It requires an off-kit Water attack for rock, reversing the two partners, lowering rock two levels and narrowing the ace to Fire. This is a conditional option. It makes rested parties very strong and penalizes reserve training. No game data changed.\n')
  table(['Lineup','Opponent order and attacks'],checks.map(([key,team])=>[key,label(team)]))
  console.log('## Why Earth stalls\n')
  console.log('BorerBit attacks only with Earth. Its Water/Earth defense resists Earth and Fire. In an Earth trade it takes 3 HP and deals 6 to rock or ScatterCrab and 9 to hedge. If ScatterCrab picks Fire, Earth wins 14 to 1. The 14 HP seed also gives BorerBit '+hp(14,10)+' HP at level 10. The rest of its party can finish the fight.\n')
  console.log('Plant hits Water for a bonus, but loses the attack contest to Earth. A Plant hedge takes 21 and deals 3. Water on rock actually beats Earth, exploiting the Earth half of BorerBit for 21 damage and taking 2. Existing defenses never change. The ace remains ScatterCrab L12.\n')
  console.log('## Screen and verification\n')
  console.log('The screen used runs 110000–110999. Nine native move subsets and 216 single regional partner replacements at the original levels and positions never dropped BorerBit below 98.8%. The one-slot Water screen also missed the ordinary 75–85% target. Follow-up checks varied partner order and levels. The Water L8 screen gave 77.7% ordinary and 88.2% BorerBit. The five lineups above were locked before testing IDs 120000–122999. Use the --screen flag to reproduce the exploratory grids.\n')
  console.log('Rows are first-attempt player win percentages. Differences are percentage points. Keep uses the ordinary gathered party. Lead replaces the lowest-XP member with a level-3 Shellstone recruit trained in front. Reserve trains it third. Both put it first at the captain. Reorder and reserve control give the incumbent those jobs. Carry rests every third wild fight and allows one available heal per battle. Rested heals each fight without items. Tier changes the player policy throughout the carry route. All other rows use reader. All use tactical switches, the same routes and battle seeds, scaled XP for survivors, and the proposed earlier captain teams. Only full parties at leg entry are included. Lure acquisition costs are excluded. Draws are failures.\n')
  validate(3000,120000)
  console.log('BorerBit reaches the same mean level in front or in reserve. The players who train it in reserve have much more damage on their other members. Restoring those allies alone recovers most of the deficit. The alternate recruit results show that Water coverage still leaves other strong counters. These are modeled outcomes, with sampling uncertainty up to about ±1.8 points per 3,000-run rate.\n')
}

if(process.argv[1]&&pathToFileURL(process.argv[1]).href===import.meta.url){
  if(process.argv.includes('--screen')){
    for(const group of [candidates,candidates.bind(null,true),coverage,variants,followup,singleSlot]){
      const rows=screen(1000,110000,group())
      table(['Lineup','Keep','Lead','Reserve','Lead gain'],rows.map(r=>[label(r.team),...[r.keep,r.lead,r.reserve,r.gap].map(show)]))
    }
  }else report()
}
