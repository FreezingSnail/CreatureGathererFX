import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {effortData,training,study,sample,chains,crossings,releases,report,slotRng} from '../balance/collection-effort.mjs'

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

test('declining a field preview takes neither a lure nor a slot',()=>{
  for(const seed of [1,42,100,65535]){
    const r=sample(d,seed)
    assert.equal(r.sponges,8)
    assert.equal(r.selective,78)
    assert.equal(r.declined,r.attempts.reduce((a,b)=>a+b)-23)
    assert.equal(r.records-r.selective,r.declined)
  }
})

test('seed sweep counts duplicates and releases for both orderings',()=>{
  const counts=Array(10).fill(0),roll=slotRng(1)
  for(let n=0;n<65535;n++)counts[roll()]++
  assert.deepEqual(counts,[6655,6656,6400,6656,6400,6656,6656,6400,6656,6400])
  const s=study(d)
  assert.deepEqual(s.selective,[78,78])
  assert.deepEqual(s.sponges,[8,8])
  assert.deepEqual(s.declined,[69,101])
  assert.deepEqual(s.selectiveReleases,[0,0])
  assert.equal(s.selectiveRate,100)
  assert.deepEqual(s.records,[147,179])
  assert.deepEqual(s.fieldFirst,[140,172])
  assert.ok(s.earlyRate<s.lateRate&&s.lateRate<30)
  assert.deepEqual(s.stationReleases,[19,51])
  assert.deepEqual(s.fieldReleases,[12,44])
})

test('published effort report is current',()=>{
  assert.equal(readFileSync(new URL('../../docs/collection-effort.md',import.meta.url),'utf8'),report())
})
