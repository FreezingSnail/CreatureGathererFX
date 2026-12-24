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
    return {site:i<28?Math.floor(i/4):cart[at('lureSites')+i-28],ids:[a,b,c],
      input:i<28?i%4:i-24,next:cursor===255?null:item-8}
  })
  const roots=names.map((_,i)=>i).filter(id=>!Object.values(edges).some(e=>e.to===id))
  const station=new Set(routes.flatMap(r=>r.ids))
  const fields=[1,1,6,6].map((site,i)=>{
    const p=at('fieldSourceDefs')+i*4
    const [kind,first,count]=cart.subarray(p,p+3)
    const base=at('fieldSourceTables')+12*(first+count-1)
    const slots=[...cart.subarray(base,base+10)]
    const targets=[...new Set(slots)].filter(id=>roots.includes(id)&&!station.has(id))
    if(!kind){
      for(let tier=0;tier<count-1;tier++){
        const offset=at('fieldSourceTables')+12*(first+tier)
        assert.ok(targets.every(id=>!cart.subarray(offset,offset+10).includes(id)))
      }
    }
    return {site,fish:kind===0,slots,targets,level:cart[base+11]}
  })
  const targets=fields.flatMap(f=>f.targets)
  assert.equal(new Set(targets).size,targets.length)
  assert.ok(roots.every(id=>station.has(id)||targets.includes(id)))
  const ordinary=roots.filter(id=>routes.slice(0,28).some(r=>r.ids.includes(id)))
  const secrets=routes.slice(-3).flatMap(r=>r.ids)
  assert.deepEqual([...ordinary,...targets,...secrets].sort((a,b)=>a-b),roots)
  const campaign=campaignData()
  const ready=Array.from({length:7},(_,i)=>cart[at('ready')+i])
  const gather=Array.from({length:4},(_,type)=>Math.max(...campaign.legs[0].wild.map(({id})=>{
    const start=at('drawPair')+id*2
    return cart[start]===type*3+2?cart[start+1]:0
  })))
  return {names,edges,level,starter,roots,fields,ordinary,secrets,routes,ready,gather,
    band:campaign.bands[campaign.legs.at(-1).base]}
}

// Same nonzero 16-bit state and multiply-high slot roll as src/lib/random.cpp.
export function slotRng(seed){
  let state=seed||1
  return ()=>{
    state^=(state<<7)&65535
    state^=state>>>9
    state^=(state<<8)&65535
    return ((state>>>8)*10)>>>8
  }
}

// Free one non-party duplicate immediately before each acquisition at capacity.
// Keep one record per distinct form until training. Acquiring an unseen form
// can never require a release from a full set of 128 distinct species.
export const releases=records=>Math.max(0,records-128)

// Stop each field once all mandatory roots appear.
export function sample(data,seed){
  const roll=slotRng(seed), caught=new Set(), attempts=[]
  let accepted=0,sponges=0,declined=0
  for(const {slots,targets,fish} of data.fields){
    let count=0, left=targets.length
    while(left){
      const id=slots[roll()]
      // Pair the same rolls across policies. Selective play accepts only
      // each field-exclusive root's first appearance. B costs no lure.
      if(!caught.has(id)&&targets.includes(id)){
        left--
        accepted++
        if(fish)sponges++
      }else declined++
      caught.add(id)
      count++
    }
    attempts.push(count)
  }
  const overlap=data.ordinary.filter(id=>id!==data.starter[0]&&caught.has(id)).length
  const early=data.ordinary.length-1+data.secrets.length
  const records=1+early+sum(attempts)
  const fishing=sum(attempts.filter((_,i)=>data.fields[i].fish))
  return {attempts,records,fieldFirst:records-overlap,fishing,
    selective:1+early+accepted,sponges,declined,
    visits:early+3*data.secrets.length-overlap,overlap}
}

// Follow the first outgoing common branch for each final trio. Visits are
// independent, so a player can also stack three of each intermediate lure.
export function chains(data){
  return data.routes.slice(-3).map(last=>{
    const path=[last]
    while(path[0].input>=4){
      const previous=data.routes.find(r=>r.next===path[0].input)
      assert.ok(previous&&!path.includes(previous))
      path.unshift(previous)
    }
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

export function study(data,runs=65535){
  const rows=Array.from({length:runs},(_,i)=>sample(data,i+1))
  const range=fn=>{
    const arr=rows.map(fn).sort((a,b)=>a-b)
    return [.5,.9].map(p=>arr[Math.ceil(p*runs)-1])
  }
  const success=field=>100*rows.filter(r=>r[field]<=128).length/runs
  return {stationReleases:range(r=>releases(r.records)),fieldReleases:range(r=>releases(r.fieldFirst)),
    selective:range(r=>r.selective),selectiveReleases:range(r=>releases(r.selective)),
    selectiveRate:success('selective'),sponges:range(r=>r.sponges),declined:range(r=>r.declined),
    attempts:data.fields.map((_,i)=>range(r=>r.attempts[i])),
    fishing:range(r=>r.fishing),fossil:range(r=>sum(r.attempts)-r.fishing),
    common:range(r=>r.visits-3*data.secrets.length+r.fishing),
    visits:range(r=>r.visits),records:range(r=>r.records),fieldFirst:range(r=>r.fieldFirst),
    earlyRate:success('records'),lateRate:success('fieldFirst')}
}

export function report(d=effortData()){
  const s=study(d),paths=chains(d)
  const travel=key=>crossings(paths.flatMap(p=>p[key]))
  const pair=values=>values.join(' / ')
  const trainingPair=training(d)
  const stationKeeps=d.ordinary.length-1+d.secrets.length
  const exchanges=sum(paths.map(p=>p.batched.length-p.ids.length))
  const pct=n=>n.toFixed(2)+'%'
  assert.ok(d.ready.every(n=>n===12)&&d.gather.every(n=>n===75))
  return [
    '# Collection effort for all 128 species','',
    'The target is **128 species ever owned**. Evolution preserves the earlier ownership mark. Holding all 128 at once would require every slot to contain a different species.','',
    '## How many creatures need releasing?','',
    'All '+d.names.length+' species are reachable on paper. There are '+d.roots.length+' starting forms and '+Object.keys(d.edges).length+' evolution targets. The starter covers one of '+d.ordinary.length+' starting forms available at common stations. Nine more require secret lures and 23 require fishing or fossils.','',
    'At the [fishing or fossil preview](../src/engine/world/FieldSource.cpp), press A to keep the roll or B to decline. **Declining spends no Sponge and takes no storage slot.** To minimize field spending, accept each species in the table below once and decline the rest. Get the other starting forms from stations.','',
    'Strategy | Acquisitions, median / p90 | Releases, median / p90 | No releases needed',
    '--- | ---: | ---: | ---:',
    'Keep only required field species | '+pair(s.selective)+' | '+pair(s.selectiveReleases)+' | '+pct(s.selectiveRate),
    'Stations first, accept every roll | '+pair(s.records)+' | '+pair(s.stationReleases)+' | '+pct(s.earlyRate),
    'Fields first, accept every roll and skip redundant station choices | '+pair(s.fieldFirst)+' | '+pair(s.fieldReleases)+' | '+pct(s.lateRate),'',
    'In **Collection**, select a spare outside the party with A. Press Down past party slot 3, check the selected name, then press A to release or B to cancel. Release removes that individual and preserves its Compendium history. Keep a copy of any form you still need to evolve. If SAVE NEEDED appears, save and try again.','',
    'At 128 occupied slots, [release](../src/engine/menu/CollectionMenu.cpp) one spare before the next acquisition. The model counts one release for each acquisition above 128, assuming access to a non-party duplicate and no premature releases. Each evolution reuses its slot. No extra roll is charged for making space.','',
    '## Random field costs','',
    'Source | Required species | Rolls, median / p90',
    '--- | --- | ---:',
    ...d.fields.map((f,i)=>regions[f.site]+' '+(f.fish?'fishing':'fossils')+' | '+f.targets.map(id=>d.names[id].replace(/^./,c=>c.toUpperCase())).join(', ')+' | '+pair(s.attempts[i])),'',
    'All three strategies take '+pair(s.fishing)+' fishing rolls and '+pair(s.fossil)+' fossil rolls (median / p90). Selective play declines '+pair(s.declined)+' finds across both activities and spends only '+s.sponges[0]+' Pure Sponges on fishing. Accepting every fish spends '+pair(s.fishing)+'. Only Pure rows contain the eight required fish. Keep a spendable Pure Sponge on hand for each preview. Fossils are free.','',
    '## Repeat visits and travel','',
    'Each trio needs three complete runs. Each run starts with a common lure and takes three DRAW exchanges followed by one KEEP. Together these cost '+sum(paths.map(p=>p.batched.length))+' visits and '+sum(paths.map(p=>p.batched.length))*12+' manual station steps.','',
    ...paths.map((p,i)=>'- '+['Bell','Dandelion','Sponge'][i]+' — '+p.sites.map(site=>regions[site]).join(' → ')),'',
    'The Acorn branch also leads to Moonbloom. Following the three listed routes in order from Grotto and returning there takes '+travel('unbatched')+' adjacent region crossings if each run finishes before the next starts. Stocking three copies and doing each stop three times cuts this to '+travel('batched')+'. This counts distance along the seven-region progression line for secrets alone. It excludes local paths, shortcuts and gathering detours.','',
    'Collecting station species first requires '+stationKeeps+' KEEP visits after the starter and '+exchanges+' DRAWs, or '+(stationKeeps+exchanges)*12+' station steps. Selective play uses '+(stationKeeps+s.sponges[0])+' common lures including fishing, about '+Math.round((stationKeeps+s.sponges[0])/.75)+' expected GATHER turns against the 75% Pure sources at Trail, excluding time to find the right foe. Taking every field roll first requires '+pair(s.visits)+' station visits and '+pair(s.common)+' common lures including fishing.','',
    '## Evolution and assumptions','',
    'A separate training estimate starts after the captains with a fully evolved level-20 SquibbleSnail line. Train the remaining '+trainingPair.trainees+' evolving lines from their base forms, even when a later form was also caught. Two surviving trainees beside the lead require '+trainingPair.wins+' Grotto wins for '+trainingPair.evolved+' evolutions. One trainee takes '+training(d,1).wins+'. This uses cubic thresholds, scaled XP, clamped average foe levels '+d.band.join('–')+', one evolution check per win, level '+d.level+' station choices and upper field levels. Higher first thresholds train first, with no KOs. Campaign XP and overlapping GATHER wins can reduce extra battles.','',
    'The storage sweep uses all 65,535 nonzero game RNG states and consecutive field rolls in table order, stopping each site once every required root appears. All three strategies see the same preview rolls. These are scenario frequencies, not player success predictions. The sweep assumes frequent saves, no checkpoint rerolls, no other recruits and no interleaved RNG calls. It ignores incidental play, optional routes and free chest lures. Percentiles are computed separately.','',
    'Regenerate with `node tools/balance/collection-effort.mjs > docs/collection-effort.md` after packing the cart.',''
  ].join('\n')
}

if(process.argv[1]&&import.meta.url===pathToFileURL(process.argv[1]).href)process.stdout.write(report())
