// Node-only model. No saves or cart data are modified.
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {pathToFileURL} from 'node:url'
import {scaledXP} from './collection.mjs'
import {readRecruits} from './recruits.mjs'
import {campaignData} from './campaign-data.mjs'

const read=path=>readFileSync(new URL('../../'+path,import.meta.url))
const regions=['Trail','Shellstone','Huskfield','Dewcap','Market','Crystal','Grotto']
const sum=xs=>xs.reduce((a,b)=>a+b,0)

export function effortData(){
  const {names,edges,level,starter}=readRecruits()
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
  const fields=[1,1,6,6].map((site,i)=>{
    const p=at('fieldSourceDefs')+i*4
    const [kind,first,count]=cart.subarray(p,p+3)
    const rows=Array.from({length:count},(_,tier)=>{
      const offset=at('fieldSourceTables')+12*(first+tier)
      return [...cart.subarray(offset,offset+10)]
    })
    const slots=[...new Set(rows.flat())]
    const targets=slots.filter(id=>roots.includes(id)&&!station.has(id))
    const tooth=kind===1&&site===6
    return {site,fish:kind===0,rows,slots,targets,bait:tooth?'Tooth':'Sponge',
      level:cart[at('fieldSourceTables')+12*first+11]}
  })
  const targets=fields.flatMap(f=>f.targets)
  assert.equal(new Set(targets).size,targets.length)
  assert.ok(roots.every(id=>station.has(id)||targets.includes(id)))
  const ordinary=roots.filter(id=>routes.slice(0,28).some(r=>r.ids.includes(id)))
  const secrets=routes.slice(-3).flatMap(r=>r.ids)
  assert.deepEqual([...ordinary,...targets,...secrets].sort((a,b)=>a-b),roots)
  const campaign=campaignData()
  const gather=Array.from({length:4},(_,type)=>Math.max(...campaign.legs[0].wild.map(({id})=>{
    const start=at('drawPair')+id*2
    return cart[start]===type*3+2?cart[start+1]:0
  })))
  return {names,edges,level,starter,roots,fields,ordinary,secrets,routes,gather,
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
// independent, so a player can also stack three of each intermediate lure.
export function chains(data){
  return data.routes.slice(-3).map(last=>{
    const path=[...drawPath(data,last.input),last]
    const sites=path.map(r=>r.site)
    return {sites,ids:last.ids,unbatched:last.ids.flatMap(()=>sites),
      batched:sites.flatMap(site=>last.ids.map(()=>site))}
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
  const cost=bait=>sum(data.fields.filter(f=>f.bait===bait).map(f=>f.targets.length))
  const sponges=cost('Sponge'),teeth=cost('Tooth')
  // Special item 18 corresponds to route input 10. The last DRAW yields
  // the Tooth itself; the dig replaces the final station KEEP.
  const toothPath=drawPath(data,18-8)
  assert.equal(toothPath[0].input,1,'Tooth production starts with Sponge')
  const fieldDraws=teeth*toothPath.length
  const secretDraws=sum(chains(data).map(p=>p.batched.length-p.ids.length))
  const stationKeeps=data.ordinary.length-1+data.secrets.length
  const fieldKeeps=sponges+teeth
  const records=1+stationKeeps+fieldKeeps
  const common=stationKeeps+fieldKeeps
  const visits=stationKeeps+secretDraws+fieldDraws
  return {sponges,teeth,toothPath,fieldDraws,secretDraws,stationKeeps,fieldKeeps,
    records,common,visits,releases:releases(records)}
}

export function report(d=effortData()){
  const s=study(d),paths=chains(d)
  const travel=key=>crossings(paths.flatMap(p=>p[key]))
  const trainingPair=training(d)
  const name=id=>d.names[id].replace(/^./,c=>c.toUpperCase())
  assert.ok(d.gather.every(n=>n===75))
  assert.ok(d.fields.filter(f=>f.fish).every(f=>f.targets.every(id=>
    f.rows[2].includes(id)&&!f.rows[0].includes(id)&&!f.rows[1].includes(id))))
  return [
    '# Collection effort for all '+d.names.length+' species','',
    'The goal is **'+d.names.length+' species ever owned**. One copy of each of the '+d.roots.length+' starting forms covers all '+Object.keys(d.edges).length+' evolution targets. Keep a copy until it evolves. Evolution preserves its earlier Compendium entry and reuses the same storage slot.','',
    'This route uses **'+s.records+' records and '+s.releases+' releases**. The starter covers one of '+d.ordinary.length+' starting forms at common stations. Another '+d.secrets.length+' need secret lures and '+s.fieldKeeps+' require fishing or excavation. At 128 occupied slots, [release a spare](../src/engine/menu/CollectionMenu.cpp) before recruiting again.','',
    '## Field choices','',
    'Choose a compatible lure and scroll through the [fixed list](../src/engine/world/FieldSource.cpp). Choose each required species once. Cancelling, retrying or finding storage full costs nothing. A successful KEEP spends one lure. The eight required fish appear only on the Pure Sponge lists.','',
    'Source | Required species | Lures spent',
    '--- | --- | ---',
    ...d.fields.map(f=>regions[f.site]+' '+(f.fish?'fishing':'fossils')+' | '+f.targets.map(name).join(', ')+' | '+f.targets.length+' '+(f.fish?'Pure ':'')+f.bait),'',
    'The '+s.fieldKeeps+' field visits cost **'+s.sponges+' Sponges and '+s.teeth+' Teeth**. For each Tooth, start with a Sponge and use DRAW on '+s.toothPath.map(r=>name(r.visitor)+' at '+regions[r.site]).join(', then ')+'. The first exchange gives a Battery and the second gives a Tooth. That adds '+s.fieldDraws+' box visits and brings field spending to '+(s.sponges+s.teeth)+' Sponges including those exchanged.','',
    '## Compared with random previews','',
    'The previous sweep of 65,535 nonzero game RNG states used the same required species and the Pure fishing rows. Keeping only those targets took a median of 39 fishing rolls and 50 fossil rolls, with 69 declined finds across both activities. Median counts were computed independently. Fishing spent eight Pure Sponges and fossils were free. The fixed lists eliminate the need to reroll, while charging a lure for each fossil.','',
    '## Repeat visits and travel','',
    'Each secret trio needs three complete runs. Each run starts with a common lure and takes three DRAW exchanges followed by one KEEP. Together these cost '+sum(paths.map(p=>p.batched.length))+' visits. All reveals are immediate.','',
    ...paths.map((p,i)=>'- '+['Bell','Dandelion','Sponge'][i]+' — '+p.sites.map(site=>regions[site]).join(' → ')),'',
    'The Acorn branch also leads to Moonbloom. Starting and ending in Grotto, following the three routes above takes '+travel('unbatched')+' adjacent region crossings. Stocking three copies and repeating each stop three times cuts this to '+travel('batched')+'. This comparison covers only secret routes and excludes shortcuts and local travel.','',
    'After the free starter, the route takes '+s.stationKeeps+' box KEEP visits, '+s.secretDraws+' secret DRAWs and '+s.fieldDraws+' DRAWs for Teeth. That gives '+s.visits+' box visits plus '+s.fieldKeeps+' field visits. The '+s.common+' common lures needed for these visits take about '+Math.round(s.common/.75)+' expected GATHER turns against the 75% sources at Trail, excluding time to find the right foe, optional catches and free chest lures.','',
    '## Evolution and assumptions','',
    'A separate training estimate starts after the captains with a fully evolved level-20 SquibbleSnail line. Train the remaining '+trainingPair.trainees+' evolving lines from their base forms, even when a later form was also caught. Two surviving trainees beside the lead require '+trainingPair.wins+' Grotto wins for '+trainingPair.evolved+' evolutions. One trainee takes '+training(d,1).wins+'. This uses cubic thresholds, scaled XP, clamped average foe levels '+d.band.join('–')+', one evolution check per win, level '+d.level+' station choices and upper field levels. Higher first thresholds train first, with no KOs. Campaign XP and overlapping GATHER wins can reduce extra battles.','',
    'Regenerate with `node tools/balance/collection-effort.mjs > docs/collection-effort.md` after packing the cart.',''
  ].join('\n')
}

if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href)process.stdout.write(report())
