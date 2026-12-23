import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {sources,access,coneletTables,catches,fishingTier,walkable} from '../balance/plant-access.mjs'

test('packed wild, finite stock and retired plot slots match the game',()=>{
  const {draws,plots,shop,prizes,gifts,chests}=sources()
  assert.deepEqual(plots.map(p=>p.item),Array(8).fill(255))
  assert.deepEqual(plots.map(p=>p.active),Array(8).fill(false))
  assert.equal(draws.length,77)
  assert.deepEqual([2,5,8,11].map(id=>draws.filter(r=>r.item===id).length),[15,17,25,19])
  assert.deepEqual(shop.map(r=>[r.item,r.price]),[[0,10],[1,25],[2,50],[6,10],[7,25]])
  assert.deepEqual(prizes,[20,30,60])
  assert.deepEqual(gifts,[{item:1,x:81,y:77}])
  assert.deepEqual(chests.filter(c=>c.item===4).map(c=>[c.x,c.y]),[[18,215],[65,64]])
  assert.deepEqual(Array.from({length:12},(_,i)=>chests.filter(c=>c.item===i).length),
    [2,1,1,3,2,1,1,1,1,2,1,1])
})

test('guide, shop and arena have walkable approaches and matching scripts',()=>{
  const map=JSON.parse(readFileSync(new URL('../../maps/world_map.json',import.meta.url)))
  assert.ok(map.npcs.some(n=>n.x===81&&n.y===77&&n.script.includes('give_lure 1;')))
  assert.ok(walkable(80,77))
  for(const [door,x,command] of [[123,131,'shop 0;'],[130,147,'arena 0;']]){
    assert.ok(walkable(door,27)&&walkable(x,98))
    assert.ok(map.scripts.some(s=>s.x===door&&s.y===26&&s.script.includes('warp '+x+' 98;')))
    assert.ok(map.scripts.some(s=>s.x===x&&s.y===97&&s.script.includes(command)))
  }
})

test('fishing spends highest available Water tier and respects a held unit',()=>{
  const bag={3:1,4:1,5:1}
  assert.equal(fishingTier(bag),2)
  assert.equal(fishingTier(bag,5),1)
  assert.equal(fishingTier({4:2},4),1)
  assert.equal(fishingTier({3:1,4:1},4),0)
  assert.equal(fishingTier({2:1,4:1,11:1},4),null)
})

test('removing plots loses repeatable Fine fishing without losing any species or station route',()=>{
  assert.equal(catches.length,8)
  for(const proposed of [false,true]){
    const before=access({proposed,plants:true,pureConelet:true}),after=access({proposed,pureConelet:true})
    assert.deepEqual(before.items,[1,2,4,5,7,8,10,11])
    assert.deepEqual(after.items,[2,5,8,11])
    assert.equal(before.groups.length,proposed?38:28)
    assert.deepEqual(after.groups,before.groups)
    assert.deepEqual(after.species,Array.from({length:128},(_,i)=>i))
    assert.deepEqual(before.species,after.species)
    assert.equal(before.fish.length,4)
    assert.equal(after.fish.length,2)
    const fine=new Set(before.fish.flatMap(r=>r.ids)),pure=new Set(after.fish.flatMap(r=>r.ids))
    assert.equal(fine.size,22)
    assert.equal(pure.size,18)
    const lost=[...fine].filter(id=>!pure.has(id))
    assert.deepEqual(lost,[6,40,17,42])
    for(const id of lost)assert.ok(after.groups.some(r=>r.region===1&&r.ids.includes(id)))
  }
})

test('Fine Water from Conelet restores both fishing pools and leaves local Pure draws',()=>{
  const conelet=sources().draws.find(r=>r.id===40)
  assert.deepEqual(conelet,{id:40,item:4,chance:75})
  assert.deepEqual(coneletTables(),[
    {table:5,fine:2,pure:5},{table:35,fine:1,pure:5},{table:36,fine:1,pure:5}
  ])
  for(const proposed of [false,true]){
    const trial=access({proposed})
    const current=access({proposed,plants:true,pureConelet:true})
    assert.deepEqual(trial.fish,current.fish)
    assert.deepEqual(trial.groups,current.groups)
    assert.deepEqual(trial.species,current.species)
  }
})

test('steady local farming and route traversal use different encounter mixes',async()=>{
  const {plantEffort}=await import('../balance/plant-effort.mjs')
  const effort=plantEffort()
  assert.deepEqual(effort.map(r=>Math.round(r.targetRate*1000)),[125,500,225,75,175,225,150])
  assert.deepEqual(effort.map(r=>Math.round(r.routeTargetChance*1000)),[96,555,221,184,132,0,257])
  for(const r of effort)assert.ok(Math.abs(r.expectedEncounterTileStepsToTarget*r.targetRate-10)<1e-8)
})

test('targeted sourcing uses one common input per proposed secret and chooses Wind over Earth',async()=>{
  const {secretEffort}=await import('../balance/plant-effort.mjs')
  const {chains,local,best}=secretEffort()
  assert.deepEqual(chains.map(c=>c.source),['Crystal','Shellstone','Dewcap','Grotto'])
  assert.equal(local.toFixed(1),'72.0')
  assert.equal(best.toFixed(1),'21.1')
})
