import test from 'node:test'
import assert from 'node:assert/strict'
import {study,choices} from '../balance/rotation-study.mjs'
import {routes} from '../balance/regional-study.mjs'

test('all six hints have three accessible choices for their local lure',()=>{
  assert.deepEqual(choices.map(c=>c.hint.id),[13,89,64,19,11,27])
  for(const {hint,local,triple} of choices){
    assert.equal(hint.level,3)
    assert.equal(new Set(triple.map(m=>m.id)).size,3)
    assert.ok(triple.includes(hint))
    assert.ok(triple.every(o=>local.includes(o)))
  }
})

test('policies share the initial fight and reproduce loyal and hinted routes',()=>{
  const runs=35,offset=150000
  const rates=study(runs,offset)
  assert.deepEqual(study(runs,offset),rates)
  for(const arm of Object.values(rates)){
    assert.equal(arm.length,7)
    assert.equal(arm[0],rates.loyal[0])
    assert.ok(arm.every(x=>x>=0&&x<=1))
  }
  for(const arm of ['loyal','hint']){
    const plan=['keep',...choices.map(o=>arm==='loyal'?'keep':o.hint)]
    const replay=routes(plan,runs,offset)
    assert.deepEqual(rates[arm],replay.map(rows=>rows.filter(r=>r.won).length/runs))
  }
})
