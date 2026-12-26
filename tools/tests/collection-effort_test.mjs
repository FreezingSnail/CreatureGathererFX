import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {effortData,training,study,chains,crossings,releases,report} from '../balance/collection-effort.mjs'

const d=effortData()
test('collection routes cover every starting form and all descendants',()=>{
  const owned=new Set(d.roots)
  for(const id of owned)if(d.edges[id])owned.add(d.edges[id].to)
  assert.equal(owned.size,128)
  assert.equal(d.roots.length,78)
  assert.deepEqual(d.fields.map(f=>f.targets.length),[4,5,4,10])
  assert.deepEqual(training(d),{wins:221,evolved:48,trainees:37})
  assert.equal(training(d,1).wins,429)
})

test('each secret KEEP repeats all three DRAWs and batching reduces crossings',()=>{
  const paths=chains(d)
  assert.deepEqual(paths.map(p=>p.sites),[[1,5,3,3],[0,2,3,2],[4,6,1,6]])
  for(const p of paths){
    assert.equal(p.batched.length,12)
    assert.deepEqual(p.unbatched.toSorted(),p.batched.toSorted())
  }
  assert.equal(crossings(paths.flatMap(p=>p.unbatched)),88)
  assert.equal(crossings(paths.flatMap(p=>p.batched)),32)
})

test('release only when the next acquisition would exceed capacity',()=>{
  assert.deepEqual([0,127,128,129,160].map(releases),[0,0,0,1,32])
})

test('deterministic field lists preserve all three fishing tiers without extra visits for repeats',()=>{
  assert.deepEqual(d.fields.map(f=>f.rows.length),[3,1,3,1])
  for(const f of d.fields){
    assert.ok(f.rows.every(row=>row.length===10))
    assert.equal(f.slots.length,new Set(f.rows.flat()).size)
    assert.ok(f.targets.every(id=>f.slots.includes(id)))
  }
  const s=study(d)
  assert.equal(s.fieldKeeps,23)
  assert.equal(s.records,78)
  assert.equal(s.releases,0)
  assert.equal(s.sponges,13)
  assert.equal(s.teeth,10)
})

test('each Grotto dig adds two DRAWs and consumes the resulting Tooth once',()=>{
  const s=study(d)
  assert.deepEqual(s.toothPath.map(r=>[r.site,r.visitor,r.next]),[[4,11,8],[6,63,10]])
  assert.equal(s.fieldDraws,20)
  assert.equal(s.secretDraws,27)
  assert.equal(s.stationKeeps,54)
  assert.equal(s.visits,101)
  assert.equal(s.common,77)
})

test('published effort report is current',()=>{
  assert.equal(readFileSync(new URL('../../docs/collection-effort.md',import.meta.url),'utf8'),report())
})
