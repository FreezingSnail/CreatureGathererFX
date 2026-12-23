import test from 'node:test'
import assert from 'node:assert/strict'
import {arrange,matched,routes,compare} from '../balance/regional-study.mjs'
import {proposed} from '../balance/captain-study.mjs'
import {simulate} from '../balance/campaign.mjs'
const offer={id:0,level:3}

test('replace last weakest and preserve survivor order, including reserve training',()=>{
  const players=[0,1,2].map(slot=>({slot,id:slot+1,xp:100}))
  arrange(players,null,0)
  assert.deepEqual(players.map(m=>m.id),[3,1,2])
  arrange(players,offer,0,true)
  assert.deepEqual(players.map(m=>m.id),[3,1,0])
  assert.deepEqual(players.map(m=>m.slot),[0,1,2])
  assert.equal(players[2].xp,27)
})

test('matched recruits evolve, never heal the injured lead or revive a KO',()=>{
  const incumbent={level:16,hp:8}
  const [old,m]=matched(offer,incumbent,0)
  assert.equal(m.id,2)
  assert.equal(m.level,old.level)
  assert.equal(m.hp,8)
  assert.equal(matched(offer,{...incumbent,hp:0},0)[1].hp,0)
  const pair=matched(offer,{...incumbent,hp:255},0)
  assert.equal(pair[0].hp,pair[1].hp)
  assert.ok(pair[0].hp<255)
})

test('unmodified route matches campaign, reserve training preserves captain lead and seeds',()=>{
  const runs=25,offset=98000
  const keep=routes({1:'keep'},runs,offset)[1]
  const reserve=routes({1:offer},runs,offset,true)[1]
  const rows=simulate(proposed(),runs,{gather:true,interval:3,items:true,oneItem:true,offset})
  assert.equal(keep.reduce((n,r)=>n+r.won,0),rows[1].captain)
  for(const [k,row] of reserve.entries()){
    assert.equal(row.options.seed,keep[k].options.seed)
    if(row.eligible){
      assert.equal(row.team[0].slot,2)
      assert.equal(row.team[0].original,0)
    }
  }
})

test('paired screen is deterministic and excludes incomplete starting teams',()=>{
  const first=compare(1,[offer],40,99000)
  assert.deepEqual(first,compare(1,[offer],40,99000))
  assert.equal(first[0].n,routes({1:null},40,99000)[1].filter(r=>r.eligible).length)
})

test('reserve comparison changes training order without changing the unchanged-party baseline',()=>{
  const [lead]=compare(1,[offer],40,99000)
  const [reserve]=compare(1,[offer],40,99000,true)
  assert.equal(lead.policy.base,reserve.policy.base)
  assert.equal(lead.owned,reserve.owned)
  assert.equal(lead.n,reserve.n)
  assert.ok(lead.owned>0 && lead.owned<1)
})
