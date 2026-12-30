// Seeded campaign sensitivity study. Run from the FX root after make gen.
import {pathToFileURL} from 'node:url'
import {campaignData} from './campaign-data.mjs'
import {journey,bands} from './campaign-routes.mjs'
import {campaignDuel} from './team-engine.mjs'
import {scaledXP} from './collection.mjs'
import {hp} from './sweep.mjs'

const sum=xs=>xs.reduce((a,b)=>a+b,0)
const maxHP=m=>hp(m.seed,m.level)
const totalHP=team=>sum(team.map(maxHP))
const strongest=(a,b)=>b.xp-a.xp || a.slot-b.slot
const weakest=(a,b)=>a.xp-b.xp || a.slot-b.slot
function stream(seed){
  return ()=>{
    seed=(seed+0x9e3779b9)>>>0
    let z=Math.imul(seed^(seed>>>16),0x21f0aaad)
    z=Math.imul(z^(z>>>15),0x735a2d97)
    return ((z^(z>>>15))>>>0)/4294967296
  }
}
function choose(rows,random){
  let k=random()*sum(rows.map(r=>r.weight??1))
  for(const r of rows)if((k-=r.weight??1)<0)return r
  throw Error('Missing encounter or recruit')
}

export function award(m,foe,mainland,{roster,edges,learn}){
  if(!m.hp)return
  const missing=maxHP(m)-m.hp, before=m.level
  m.xp=Math.min(13824,m.xp+scaledXP(foe,m.level,mainland))
  if(m.xp>=(m.level+1)**3)m.level++
  const edge=edges[m.id]
  if(edge && m.level>=edge.level){
    m.id=edge.target
    Object.assign(m,roster[m.id])
  }else if(m.level===before)return
  for(const [level,mask] of learn[m.id]??[]){
    const move=Math.log2(mask)
    if(level<=m.level && !m.moves.includes(move)){
      m.moves=[...m.moves,move].sort((a,b)=>a-b)
      if(m.moves.length>4)m.moves.splice(m.moves[0]===move?1:0,1)
    }
  }
  m.hp=Math.max(0,maxHP(m)-missing)
}

export const cases=[
  {name:'Rest each fight',probe:true},
  {name:'Route only',extra:0},
  {name:'Gather to three',gather:true},
  {name:'Gather + route only',gather:true,extra:0},
  {name:'Gather + rest every 3 + items',gather:true,interval:3,items:true,lineups:true},
  {name:'Gather + rest every 3 + one item',gather:true,interval:3,items:true,oneItem:true},
  {name:'Solo starter',size:1},
  {name:'Random attacks',policyA:'uniform',swapA:false},
  {name:'Rotate six',rotate:true},
  {name:'Rest every 3',interval:3},
  {name:'Rest every 3, no switch',interval:3,swapA:false},
  {name:'Rest every 3 + items',interval:3,items:true},
  {name:'Rest each leg',interval:Infinity},
  {name:'Rest each leg + items',interval:Infinity,items:true}
]

function counters(){
  return {attempts:0,deep:0,deepWins:0,full:0,fresh:0,wins:0,draws:0,remaining:0,knocked:0,defeats:0,affected:0,
    captain:0,ready:0,level:0,weak:0,used:0,switches:0,changed:0,saved:0,
    wildHP:0,captainHP:0,two:0,three:0,wildSwitch:0,wildChanged:0,wildSaved:0,solo:[0,0,0,0],trio:[0,0,0,0]}
}
const rest=team=>team.forEach(m=>{m.hp=maxHP(m)})
const win=r=>Number(r.winner===0)
function check(r){
  if(r.winner===-2)throw Error('Battle hit round limit')
  return r
}

// offset reserves separate seed ranges for screening and validation.
// onCaptain observes the live party before the first attempt. Retained
// snapshots must copy player records, which keep growing on later legs.
export function simulate(data,runs,scenario){
  const {legs,roster,wildByBase,starter}=data
  const rule=scenario.timing ? {...data.rule,timing:scenario.timing} : data.rule
  const {interval=1,items=false,policyA='reader',swapA=true,probe=false}=scenario
  const totals=legs.map(counters)
  for(let index=0;index<runs;index++){
    const run=index+(scenario.offset??0)
    const players=[],seen=new Set()
    const recruit=stream(run+9001)
    function add({id,level},origin=0){
      const m={...roster[id],id,original:id,origin,level,xp:level**3,slot:players.length}
      m.hp=maxHP(m)
      players.push(m)
      seen.add(id)
    }
    add(choose(starter,recruit))
    let bag=[0,0]
    for(const [i,leg] of legs.entries()){
      const row=totals[i], key=run*100+i
      const route=stream(key+10000001),enemy=stream(key+20000001)
      const count=scenario.size??(scenario.rotate?[3,4,4,5,5,6,6][i]:3)
      while(!scenario.gather && players.length<count){
        const options=leg.offers.filter(o=>!seen.has(o.id))
        if(!options.length)break
        add(choose(options,recruit),i)
      }
      const bases=journey[i].rolls.filter(()=>route()<0.1)
      const extra=scenario.extra??(5+Math.floor(stream(key+30000001)()*6))
      for(let k=0;k<extra;k++)bases.push(leg.base)
      let wiped=false
      // Each leg is a checkpoint. Give every scenario the same chance to
      // reach later tests, even after a failed first captain attempt.
      rest(players)
      // Regional experiments may change the rested lineup and nominate
      // a slot to lead the captain fight. Default ordering stays by XP.
      const leadSlot=scenario.onLeg?.(i,players,run)
      function fight(team,opponents,options){
        const result=check(campaignDuel(team,opponents,rule,{...options,policyA,swapA,bag:items?bag:undefined,oneItem:scenario.oneItem}))
        if(items){
          row.used+=sum(bag)-sum(result.bag)
          bag=result.bag
        }
        return result
      }
      for(const [k,base] of bases.entries()){
        const team=players.slice().sort(scenario.rotate?weakest:(a,b)=>a.slot-b.slot).slice(0,3)
        if(k%interval===0)rest(team)
        if(!team.some(m=>m.hp))rest(team)
        const [lo,hi]=bands[base]
        const level=Math.max(lo,Math.min(hi,Math.floor(sum(team.map(m=>m.level))/team.length)))
        const foeId=choose(wildByBase[base],enemy).id
        const foe=[{...roster[foeId],level}]
        const seed=Math.floor(stream(key*100+k+40000001)()*2**32)
        const draw=scenario.gather && players.length<count ? data.draw(foeId,i) : null
        const result=fight(team,foe,{seed,gatherChance:draw?.chance})
        if(result.gathered){
          // A successful draw survives a KO. Equip the new recruit after
          // resolving this fight, without charging for a trip to the station.
          const choices=draw.offers.filter(o=>!seen.has(o.id))
          add(choose(choices.length?choices:draw.offers,recruit),i)
        }
        if(base>=35){row.deep++;row.deepWins+=win(result)}
        row.attempts++
        if(probe && result.switches[0]){
          const other=check(campaignDuel(team,foe,rule,{seed,policyA,swapA:false}))
          row.wildSwitch++
          row.wildHP+=(sum(result.hpA)-sum(other.hpA))/totalHP(team)
          row.wildChanged+=Number(result.winner!==other.winner)
          row.wildSaved+=win(result)-win(other)
        }
        if(!win(result)){
          row.draws+=Number(result.winner===-1)
          row.defeats++
          wiped=true
          rest(team)
          continue
        }
        row.wins++
        row.remaining+=sum(result.hpA)/totalHP(team)
        row.knocked+=Number(result.hpA.some((v,j)=>!v && team[j].hp>0))
        if(items)bag=bag.map(n=>Math.min(99,n+1))
        team.forEach((m,j)=>{
          m.hp=result.hpA[j]
          award(m,level,leg.mainland,data)
          seen.add(m.id)
        })
      }
      row.affected+=Number(wiped)
      const team=players.slice().sort(strongest).slice(0,3)
      if(bases.length%interval===0 || !team.some(m=>m.hp))rest(team)
      const captain=leg.captain.map(c=>({...roster[c.id],...c}))
      const peak=Math.max(...captain.map(c=>c.level))
      const options={seed:Math.floor(stream(key*100+99+40000001)()*2**32),persona:leg.persona,readRate:leg.readRate,policyA,swapA}
      row.full+=Number(team.length===3)
      row.level+=team[0].level
      row.weak+=team.at(-1).level
      row.ready+=Number(team.length===3 && team.every(m=>m.level>peak && m.level<=peak+2))
      if(leadSlot!=null){
        const pos=team.findIndex(m=>m.slot===leadSlot)
        if(pos>0)team.unshift(...team.splice(pos,1))
      }
      row.fresh+=win(check(campaignDuel(team.map(m=>({...m,hp:maxHP(m)})),captain,rule,options)))
      const beforeFight=items?bag:undefined
      scenario.onCaptain?.(i,team,captain,{...options,bag:beforeFight,oneItem:scenario.oneItem})
      const first=fight(team,captain,options)
      row.captain+=win(first)
      if(!probe && !scenario.lineups)continue
      if(probe){
        const noSwap=check(campaignDuel(team,captain,rule,{...options,swapA:false}))
        row.switches+=Number(first.switches[0]>0)
        row.changed+=Number(first.winner!==noSwap.winner)
        row.saved+=win(first)-win(noSwap)
        row.captainHP+=(sum(first.hpA)-sum(noSwap.hpA))/totalHP(team)
      }
      // A roster-size sensitivity test. Keep the authored ace last.
      const sample=stream(50000001+key)
      const pool=leg.wild.filter(o=>!leg.captain.some(c=>c.id===o.id))
      const extraFoes=[]
      const originalAce=captain.at(-1)
      for(const field of ['two','three']){
        const choice=choose(pool,sample)
        pool.splice(pool.indexOf(choice),1)
        extraFoes.push({...roster[choice.id],level:peak})
        row[field]+=win(check(campaignDuel(team,[...extraFoes,originalAce],rule,{...options,bag:beforeFight})))
      }
      if(!probe)continue
      // Only HP changes. Keep identity, kits, order and initial random seed.
      for(let delta=0;delta<=3;delta++){
        const matched=team.map(m=>({...m,level:peak+delta,hp:hp(m.seed,peak+delta)}))
        row.solo[delta]+=win(check(campaignDuel(matched.slice(0,1),captain,rule,options)))
        row.trio[delta]+=win(check(campaignDuel(matched,captain,rule,options)))
      }
    }
  }
  return totals
}

export function report(runs){
  const data=campaignData()
  const studies=cases.map(s=>simulate(data,runs,s))
  const base=studies[0],n=runs*data.legs.length
  const pct=(x,d=n)=>d?(100*x/d).toFixed(2)+'%':'—'
  const table=(cols,rows)=>{
    const line=xs=>console.log('| '+xs.join(' | ')+' |')
    console.log()
    line(cols)
    line(cols.map(()=>'---'))
    rows.forEach(line)
    console.log()
  }
  const names=data.legs.map(l=>l.name.replace(' Captain',''))
  console.log('# Campaign battle study\n')
  console.log(runs+' seeded runs per case. Seven first attempts per run. See tools/balance/README.md for assumptions. All rates include draws as failures. The final Grotto captain is the Fossil checkpoint.')
  console.log('\n## First-attempt captain wins')
  table(['Scenario',...names,'All','Fresh, no items'],studies.map((rs,i)=>[
    cases[i].name,...rs.map(r=>pct(r.captain,runs)),pct(sum(rs.map(r=>r.captain))),pct(sum(rs.map(r=>r.fresh)))]))
  console.log('## Training and recovery\n')
  console.log('Wild attempts include losses. HP is the fraction of total party HP left before growth on wins. KO indicates at least one new faint on a win. Wipes count failed wild battles, including draws. Affected is the fraction of legs with at least one wipe. Items includes captain fights.')
  table(['Scenario','Attempts','Mainland wins','Dungeon wins','HP','KO','Wipes/run','Affected','Items/run','Trio by Trail','All +1/+2','Final strongest / weakest'],studies.map((rs,i)=>{
    const total=k=>sum(rs.map(r=>r[k]))
    const mean=k=>(total(k)/runs).toFixed(2)
    return [cases[i].name,total('attempts'),pct(total('wins')-total('deepWins'),total('attempts')-total('deep')),
      pct(total('deepWins'),total('deep')),pct(total('remaining'),total('wins')),pct(total('knocked'),total('wins')),
      mean('defeats'),pct(total('affected')),mean('used'),pct(rs[0].full,runs),pct(total('ready')),
      ['level','weak'].map(k=>(rs.at(-1)[k]/runs).toFixed(2)).join(' / ')]
  }))
  console.log('## Level advantage with the same species and moves\n')
  console.log('Rest each fight scenario. Set every player level to the captain level plus each offset. Refill HP and reuse encounter seeds. Solo uses the same lead as the trio. Evolution and kit changes are held fixed.')
  table(['Captain','Solo even','+1','+2','+3','Trio even','+1','+2','+3'],[...base,null].map((r,i)=>[
    names[i]??'All',...['solo','trio'].flatMap(k=>[0,1,2,3].map(d=>r?pct(r[k][d],runs):pct(sum(base.map(t=>t[k][d])))))]))
  console.log('## Captain team size experiment\n')
  console.log('Rest each fight, actual player levels. Sample distinct local wild species at the captain level before the authored ace, keeping the trainer AI. These are experimental lineups.')
  const carry=studies[cases.findIndex(s=>s.lineups)]
  console.log('Carry uses Gather + rest every 3 + items. Replay each lineup with the same pre-fight HP and bag.')
  table(['Captain','Rested','+1 foe','+2 foes','Carry','+1 foe','+2 foes'],base.map((r,i)=>[names[i],...[r,carry[i]].flatMap(t=>['captain','two','three'].map(k=>pct(t[k],runs)))]))
  console.log('## Paired switch replay\n')
  console.log('Rest each fight scenario. Replay the same encounter without voluntary switches, keeping the same initial random seed. Changed includes any win, loss or draw change. Net wins subtract wins without switching.')
  const count=k=>sum(base.map(r=>r[k]))
  table(['Foe','Attempts','Switched','Changed','Net wins','Win rate change (pp)','Party HP change on switch fights (pp)'],[
    ['Wild',count('attempts'),'wildSwitch','wildChanged','wildSaved'],['Captain',n,'switches','changed','saved']
  ].map(([name,total,s,c,w])=>[name,total,pct(count(s),total),pct(count(c),total),count(w),(100*count(w)/total).toFixed(2),count(s)?(100*count(name==='Wild'?'wildHP':'captainHP')/count(s)).toFixed(2):'—']))
}

if(process.argv[1] && pathToFileURL(process.argv[1]).href===import.meta.url){
  const runs=Number(process.argv[2]??5000)
  if(!Number.isSafeInteger(runs) || runs<1)throw Error('Expected a positive run count')
  report(runs)
}
