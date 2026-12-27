import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {sources,access,coneletTables,catches,walkable} from '../balance/plant-access.mjs'

test('packed wild, finite stock and retired plot slots match the game',()=>{
  const {draws,plots,shop,prizes,gifts,chests}=sources()
  assert.deepEqual(plots.map(p=>p.item),Array(8).fill(255))
  assert.deepEqual(plots.map(p=>p.active),Array(8).fill(false))
  assert.equal(draws.length,76)
  assert.deepEqual([2,5,8,11].map(id=>draws.filter(r=>r.item===id).length),[14,18,25,19])
  assert.deepEqual(shop.map(r=>[r.item,r.price]),[[2,5],[5,5],[8,5],[11,5]])
  assert.deepEqual(prizes,[20,30,60])
  assert.deepEqual(gifts,[
    {item:2,x:81,y:77},
    {item:18,x:19,y:73},
    {item:16,x:48,y:47},
    {item:17,x:76,y:31},
    {item:19,x:57,y:133},
    {item:21,x:72,y:133},
    {item:20,x:156,y:142},
    {item:21,x:149,y:57},
    {item:18,x:52,y:29},
    {item:14,x:66,y:29},
    {item:13,x:136,y:30},
    {item:17,x:148,y:45},
    {item:12,x:21,y:25},
    {item:14,x:125,y:26},
    {item:20,x:27,y:29},
    {item:15,x:48,y:71},
    {item:12,x:29,y:49},
    {item:17,x:153,y:58},
    {item:20,x:123,y:52}
  ])
  assert.deepEqual(chests.filter(c=>c.item===5).map(c=>[c.x,c.y]),[[41,111],[18,215],[140,111],[115,186],[65,64],[103,45]])
  assert.deepEqual(Array.from({length:12},(_,i)=>chests.filter(c=>c.item===i).length),
    [0,0,4,0,0,6,0,0,3,0,0,4])
  assert.deepEqual(chests.slice(-3).map(c=>[c.x,c.y,c.item]),[[43,149,13],[51,149,14],[91,149,21]])
})

test('guide, shop and arena have walkable approaches and matching scripts',()=>{
  const map=JSON.parse(readFileSync(new URL('../../maps/world_map.json',import.meta.url)))
  assert.ok(map.npcs.some(n=>n.x===81&&n.y===77&&n.script.includes('give_lure 2;')))
  assert.ok(walkable(80,77))
  for(const [door,x,command] of [[123,131,'shop 0;'],[130,147,'arena 0;']]){
    assert.ok(walkable(door,27)&&walkable(x,98))
    assert.ok(map.scripts.some(s=>s.x===door&&s.y===26&&s.script.includes('warp '+x+' 98;')))
    assert.ok(map.scripts.some(s=>s.x===x&&s.y===97&&s.script.includes(command)))
  }
})

test('all 16 fishing and dig pools have renewable bait without purchases',()=>{
  const live=access()
  assert.deepEqual(live.items,[2,5,8,11])
  assert.equal(live.groups.length,38)
  assert.deepEqual(live.species,Array.from({length:128},(_,i)=>i).filter(id=>![67,91,104,116].includes(id)))
  assert.deepEqual(live.fields,catches)
  assert.equal(catches.length,16)
  for(const [kind,count] of [['Fishing',20],['Fossil',15]]){
    assert.equal(new Set(catches.filter(r=>r.kind===kind).flatMap(r=>r.ids)).size,count)
  }
  const withoutTooth=access({blocked:'Ancient'})
  assert.ok(!withoutTooth.fields.some(r=>r.lure==='Ancient'))
  assert.ok(!withoutTooth.species.includes(121))
})

test('Conelet and other wild sources give the same Sponge',()=>{
  assert.deepEqual(sources().draws.find(r=>r.id===40),{id:40,item:5,chance:75})
  assert.deepEqual(coneletTables(),[
    {table:5,conelet:2,others:5},{table:35,conelet:1,others:6},{table:36,conelet:1,others:5}
  ])
})

test('steady local farming and route traversal use different encounter mixes',async()=>{
  const {plantEffort}=await import('../balance/plant-effort.mjs')
  const effort=plantEffort()
  // Local odds use encounter-table weights. A journey crosses several
  // tables, including the new approaches to the captain clubs.
  assert.deepEqual(effort.map(r=>Math.round(r.targetRate*1000)),[125,475,150,75,175,250,150])
  assert.deepEqual(effort.map(r=>Math.round(r.routeTargetChance*1000)),[96,604,255,254,403,73,279])
  for(const r of effort)assert.ok(Math.abs(r.expectedEncounterTileStepsToTarget*r.targetRate-10)<1e-8)
})

test('targeted sourcing uses one common input per proposed secret and chooses Wind over Earth',async()=>{
  const {secretEffort}=await import('../balance/plant-effort.mjs')
  const {chains,local,best}=secretEffort()
  assert.deepEqual(chains.map(c=>c.source),['Crystal','Shellstone','Dewcap','Crystal'])
  assert.equal(local.toFixed(1),'84.0')
  assert.equal(best.toFixed(1),'23.0')
})
