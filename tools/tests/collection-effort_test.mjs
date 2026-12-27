import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {effortData,training,study,chains,crossings,releases,report} from '../balance/collection-effort.mjs'

const d=effortData()
test('collection routes cover every starting form and all descendants',()=>{
  const owned=new Set(d.roots)
  for(const id of owned)if(d.edges[id])owned.add(d.edges[id].to)
  assert.equal(owned.size,128)
  assert.equal(d.roots.length,79)
  assert.deepEqual(d.fields.map(f=>f.targets.length),[1,1,3,0,2,3,1,3,1,1,3,0,1,3,0,1])
  assert.deepEqual(d.companions,[91,67,104,116])
  assert.deepEqual(training(d),{wins:217,evolved:47,trainees:37})
  assert.equal(training(d,1).wins,419)
})

test('each secret KEEP repeats all three DRAWs and batching reduces crossings',()=>{
  const paths=chains(d)
  assert.deepEqual(paths.map(p=>p.sites),[[1,5,3,3],[0,2,3,2],[4,6,1,6]])
  assert.deepEqual(paths.map(p=>p.ids.length),[2,2,3])
  assert.deepEqual(paths[1].ids,[66,117])
  for(const p of paths){
    assert.equal(p.batched.length,p.ids.length*4)
    assert.deepEqual(p.unbatched.toSorted(),p.batched.toSorted())
  }
  assert.equal(crossings(paths.flatMap(p=>p.unbatched)),74)
  assert.equal(crossings(paths.flatMap(p=>p.batched)),32)
})

test('release only when the next acquisition would exceed capacity',()=>{
  assert.deepEqual([0,127,128,129,160].map(releases),[0,0,0,1,32])
})

test('each field lists every distinct choice once, with one KEEP per required form',()=>{
  assert.deepEqual(d.fields.map(f=>f.slots.length),[4,3,3,3,2,3,4,3,3,2,3,3,2,3,2,1])
  for(const f of d.fields){
    assert.equal(f.slots.length,new Set(f.slots).size)
    assert.ok(f.targets.every(id=>f.slots.includes(id)))
  }
  const s=study(d)
  assert.equal(s.fieldKeeps,24)
  assert.equal(s.records,79)
  assert.equal(s.releases,0)
  assert.equal(new Set(d.fields.flatMap(f=>f.targets)).size,24)
  assert.equal(new Set(d.fields.map(f=>f.site)).size,11)
  assert.deepEqual(Object.fromEntries(s.supplies.map(x=>[x.bait,x.count])),
    {5:6,11:3,12:1,13:1,16:4,17:3,18:4,21:2})
})

test('special bait costs one complete DRAW path per field recruit',()=>{
  const s=study(d)
  assert.deepEqual(s.supplies.find(x=>x.bait===18).path.map(r=>[r.site,r.visitor,r.next]),[[4,11,8],[6,63,10]])
  for(const {bait,path,common} of s.supplies){
    let input=common
    for(const step of path){
      assert.equal(step.input,input)
      input=step.next
    }
    assert.equal(input<4?3*input+2:input+8,bait)
  }
  assert.equal(s.fieldDraws,26)
  assert.equal(s.secretDraws,21)
  assert.equal(s.stationKeeps,50)
  assert.equal(s.visits,97)
  assert.equal(s.common,74)
})

test('published effort report is current',()=>{
  assert.equal(readFileSync(new URL('../../docs/collection-effort.md',import.meta.url),'utf8'),report())
})
