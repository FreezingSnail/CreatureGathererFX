// Node-only model. No saves or cart data are modified.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {pathToFileURL} from 'node:url'
import {scaledXP} from './collection.mjs'
import {readRecruits} from './recruits.mjs'
import {campaignData} from './campaign-data.mjs'

const read=path=>readFileSync(new URL('../../'+path,import.meta.url))
const regions=['Trail','Shellstone','Huskfield','Dewcap','Market','Crystal','Grotto']
const fieldNames=['Shellstone Jetty','Tide Fossil','Underground Lake','Ammonite Bed','Starter Pond',
  'Exposed Roots','Reed Pool','Buried Workshop','Market Canal','Ancient Strata','Sheltered Inlet']
const lures=['Bell','Sponge','Dandelion','Acorn','Sap','Pearl','Honeycomb','Mushroom',
  'Battery','Quartz','Tooth','Old Seed','Moonbloom','Scale']
const design=item=>item<12?Math.floor(item/3):item-8
const sum=xs=>xs.reduce((a,b)=>a+b,0)

export function effortData(){
  const {names,edges,level,starter,companions,fields:sites}=readRecruits()
  const header=read('src/fxdata.h').toString(), cart=read('dist/fxdata-data.bin')
  const at=name=>Number(header.match(new RegExp(name+' = (0x[0-9a-f]+)','i'))[1])
  const routes=Array.from({length:38},(_,i)=>{
    const p=at('lureRoutes')+5*i
    const [a,b,c,cursor,item]=cart.subarray(p,p+5)
    return {visitor:cursor===255?null:[a,b,c][cursor],site:i<28?Math.floor(i/4):cart[at('lureSites')+i-28],ids:[a,b,c],
      input:i<28?i%4:i-24,next:cursor===255?null:item-8}
  })
  const roots=names.map((_,i)=>i).filter(id=>!Object.values(edges).some(e=>e.to===id))
  const station=new Set(routes.flatMap(r=>r.ids))
  // Count a required form only once, preferring fewer DRAWs if pools overlap.
  const fields=sites.map(({region,site,kind,ids:slots,hi,bait})=>({
    region,site,fish:kind==='Fishing',slots,bait,level:hi,targets:[]
  }))
  const needed=new Set(roots.filter(id=>!station.has(id)&&!companions.includes(id)))
  const draws=f=>drawPath({routes},design(f.bait)).length
  for(const f of fields.toSorted((a,b)=>draws(a)-draws(b))){
    f.targets=f.slots.filter(id=>needed.delete(id))
  }
  const targets=fields.flatMap(f=>f.targets)
  assert.equal(new Set(targets).size,targets.length)
  assert.ok(roots.every(id=>station.has(id)||targets.includes(id)||companions.includes(id)))
  const ordinary=roots.filter(id=>routes.slice(0,28).some(r=>r.ids.includes(id)))
  const secrets=routes.slice(-3).flatMap(r=>r.ids).filter(id=>roots.includes(id))
  assert.deepEqual([...ordinary,...targets,...secrets,...companions].sort((a,b)=>a-b),roots)
  const campaign=campaignData()
  const gather=Array.from({length:4},(_,type)=>Math.max(...campaign.legs[0].wild.map(({id})=>{
    const start=at('drawPair')+id*2
    return cart[start]===type*3+2?cart[start+1]:0
  })))
  return {names,edges,level,starter,roots,companions,fields,ordinary,secrets,routes,gather,
    band:campaign.bands[campaign.legs.at(-1).base]}
}

// Every visible row is selectable, so each target needs exactly one KEEP.
export const releases=records=>Math.max(0,records-128)

function drawPath(data,input){
  const path=[]
  while(input>=4){
    const previous=data.routes.find(r=>r.next===input)
    assert.ok(previous&&!path.includes(previous),'missing or cyclic DRAW path')
    path.unshift(previous)
    input=previous.input
  }
  return path
}

// Follow the first outgoing common branch for each final trio. Visits are
// independent, so a player can also stack intermediate lures for the required starting forms.
export function chains(data){
  return data.routes.slice(-3).map(last=>{
    const path=[...drawPath(data,last.input),last]
    const sites=path.map(r=>r.site)
    const ids=last.ids.filter(id=>data.secrets.includes(id))
    return {sites,ids,unbatched:ids.flatMap(()=>sites),
      batched:sites.flatMap(site=>ids.map(()=>site))}
  })
}

export function crossings(sites){
  const walk=[6,...sites,6]
  return sum(walk.slice(1).map((site,i)=>Math.abs(site-walk[i])))
}

// A level-20 starter has already passed both thresholds. Train two reserves
// alongside it. Keep higher targets first and replace completed lines next win.
export function training(data,slots=2){
  const {edges,roots,fields,level,band:[lo,hi]}=data
  const queue=roots.filter(id=>id!==data.starter[0]&&edges[id]).map(id=>{
    const start=fields.find(f=>f.targets.includes(id))?.level??level
    let final=id
    while(edges[final])final=edges[final].to
    return {id,level:start,xp:start**3,final}
  })
  const target=m=>edges[m.id].level
  queue.sort((a,b)=>target(b)-target(a)||a.id-b.id)
  const trainees=queue.length
  let wins=0,evolved=0,lead=20,xp=lead**3
  while(queue.length){
    const active=queue.slice(0,slots)
    const mean=Math.floor((lead+sum(active.map(m=>m.level)))/(1+active.length))
    const foe=Math.max(lo,Math.min(hi,mean))
    xp+=scaledXP(foe,lead)
    if(xp>=(lead+1)**3)lead++
    for(const m of active){
      m.xp+=scaledXP(foe,m.level)
      while(m.xp>=(m.level+1)**3)m.level++
      if(m.level>=target(m)){
        m.id=edges[m.id].to
        evolved++
        if(m.id===m.final)queue.splice(queue.indexOf(m),1)
      }
    }
    assert.ok(++wins<2000,'evolution stalled')
  }
  return {wins,evolved,trainees}
}

export function study(data){
  // One chain per KEEP, even when several pools consume the same special bait.
  const costs=new Map()
  for(const {bait,targets} of data.fields){
    if(targets.length)costs.set(bait,(costs.get(bait)??0)+targets.length)
  }
  const supplies=[...costs].map(([bait,count])=>{
    const input=design(bait)
    const path=drawPath(data,input)
    return {bait,count,path,common:path[0]?.input??input}
  })
  const fieldDraws=sum(supplies.map(s=>s.count*s.path.length))
  const secretDraws=sum(chains(data).map(p=>p.batched.length-p.ids.length))
  const stationKeeps=data.ordinary.length-1+data.secrets.length
  const fieldKeeps=sum(supplies.map(s=>s.count))
  const records=1+stationKeeps+fieldKeeps+data.companions.length
  const common=stationKeeps+fieldKeeps
  const visits=stationKeeps+secretDraws+fieldDraws
  return {supplies,fieldDraws,secretDraws,stationKeeps,fieldKeeps,
    records,common,visits,releases:releases(records)}
}

export function report(d=effortData()){
  const s=study(d),paths=chains(d)
  const travel=key=>crossings(paths.flatMap(p=>p[key]))
  const direct=new Set([...d.routes.flatMap(r=>r.ids),...d.fields.flatMap(f=>f.slots)])
  const trainingPair=training(d)
  const name=id=>d.names[id].replace(/^./,c=>c.toUpperCase())
  assert.ok(d.gather.every(n=>n===75))
  return [
    '# Collection effort for all '+d.names.length+' species','',
    'The goal is **'+d.names.length+' species ever owned**. Stations and fields offer '+direct.size+' species directly. Four companions join through quests. The other '+(d.names.length-direct.size-d.companions.length)+' require evolution. One copy of each of the '+d.roots.length+' starting forms covers all '+Object.keys(d.edges).length+' evolution targets. Keep a copy until it evolves. Evolution preserves its earlier Compendium entry and reuses the same storage slot.','',
    'This route uses **'+s.records+' records and '+s.releases+' releases**. The starter covers one of '+d.ordinary.length+' starting forms at common stations. Another '+d.secrets.length+' need secret lures and '+s.fieldKeeps+' require fishing or excavation. At 128 occupied slots, [release a spare](../src/engine/menu/CollectionMenu.cpp) before recruiting again.','',
    '## The wandering buoy','',
    'Deliver Nellie’s report to Pella. Talk to Keeper Bram at Shellstone and ring the Signal Bell in Sunken Works. Return to Bram for the Beacon, then press A at the lamp south of the fish market to recruit BuoyBud. If storage is full, make room and try again. BuoyBud can join your party but cannot be released.','',
    '## Cider Cellar','',
    'After meeting Keeper Bram and ringing the Signal Bell, visit Gil at Shellstone’s cider mill. Start both presses, collect the Amber Apple and bring it back to Gil. Offer his Caramel at the fir west of the mill to recruit SugarGlass. Like BuoyBud, SugarGlass cannot be released.','',
    '## Moon Garden and the Reliquary','',
    'Wake the High Woods sprouts, recover the Heartseed and defeat all seven captains. Bring Soli the Moon Garden cutting for Dawn. Offer it at the garden shrine for LilyStar. An early cutting still counts.','',
    'Talk to Climber Ada, collect the Echo Pearl and find the hidden stars. Pax at the Grotto ruins gives Chime. Offer it beside the Reliquary west stair to recruit Carillon. BoughBell no longer evolves.','',
    '## Field choices','',
    'Beat Angler Kit for the Fishing Rod and recover the Fossil Brush from the Seed Bank. The Sheltered Inlet also needs the Ancient Hook from Salvage Hold. Choose compatible bait, then select from the [fixed list](../src/engine/world/FieldSource.cpp). A successful KEEP spends one lure. Only pools needed for this route appear below.','',
    'Location | Bait | Required species | KEEP visits',
    '---|---|---|---',
    ...d.fields.filter(f=>f.targets.length).map(f=>fieldNames[f.site]+' | '+lures[design(f.bait)]+' | '+f.targets.map(name).join(', ')+' | '+f.targets.length),'',
    'The '+s.fieldKeeps+' field visits require '+s.fieldDraws+' box DRAWs to supply the bait. Repeat each exchange chain once per KEEP. The counts assume no free rewards or prior stock.','',
    'Bait | Quantity | Starting lure | DRAW visitors in order',
    '---|---|---|---',
    ...s.supplies.map(({bait,count,path,common})=>lures[design(bait)]+' | '+count+' | '+lures[common]+' | '+
      (path.map(r=>name(r.visitor)+' at '+regions[r.site]).join(' → ')||'Use directly')),'',
    '## Repeat visits and travel','',
    'Scale needs three runs. Old Seed and Moonbloom need two each because SporeKeeper and Syrupip evolve into their remaining visitors. Each run starts with a common lure and takes three DRAW exchanges followed by one KEEP. Together these cost '+sum(paths.map(p=>p.batched.length))+' visits. All reveals are immediate.','',
    ...paths.map((p,i)=>'- '+['Bell','Dandelion','Sponge'][i]+' — '+p.sites.map(site=>regions[site]).join(' → ')),'',
    'The Acorn branch also leads to Moonbloom. Starting and ending in Grotto, following the three routes above takes '+travel('unbatched')+' adjacent region crossings. Stocking the lures for each route and repeating each stop before moving on cuts this to '+travel('batched')+'. This comparison covers only secret routes and excludes shortcuts and local travel.','',
    'After the free starter, the route takes '+s.stationKeeps+' box KEEP visits, '+s.secretDraws+' secret DRAWs and '+s.fieldDraws+' DRAWs for field bait. That gives '+s.visits+' box visits plus '+s.fieldKeeps+' field visits. The '+s.common+' common lures needed for these visits take about '+Math.round(s.common/.75)+' expected GATHER turns against the 75% sources at Trail, excluding time to find the right foe, optional catches and free chest lures.','',
    '## Evolution and assumptions','',
    'A separate training estimate starts after the captains with a fully evolved level-20 SquibbleSnail line. Train the remaining '+trainingPair.trainees+' evolving lines from their base forms, even when a later form was also caught. Two surviving trainees beside the lead require '+trainingPair.wins+' Grotto wins for '+trainingPair.evolved+' evolutions. One trainee takes '+training(d,1).wins+'. This uses cubic thresholds, scaled XP, clamped average foe levels '+d.band.join('–')+', one evolution check per win, level '+d.level+' station choices and upper field levels. Higher first thresholds train first, with no KOs. Campaign XP and overlapping GATHER wins can reduce extra battles.','',
    'Regenerate with `node tools/balance/collection-effort.mjs > docs/collection-effort.md` after packing the cart.',''
  ].join('\n')
}

if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href)process.stdout.write(report())
