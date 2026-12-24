import assert from 'node:assert/strict'
import test from 'node:test'
import {readFileSync} from 'node:fs'
import {lurePlan} from '../balance/lure-plan.mjs'

const read=path=>readFileSync(new URL('../../'+path,import.meta.url))
const header=read('src/fxdata.h').toString()
const cart=read('dist/fxdata-data.bin')
const at=name=>Number(header.match(new RegExp(name+' = (0x[0-9a-f]+)','i'))[1])
const nav=cart.subarray(at('lureNav'),at('lurePages'))
const frames=cart.subarray(at('lurePages'),at('lureItemLabels'))
const page=i=>frames.subarray(i*1024,i*1024+1024)
const links=i=>nav.subarray(8*i,8*i+8)
const plan=lurePlan()

test('packed station visitors and DRAW rewards exactly match the reachability model',()=>{
  const seen=new Set()
  for(const row of plan.routes){
    const design=plan.lures.indexOf(row.lure)
    const index=design<4?row.region*4+design:24+design
    seen.add(index)
    if(design>=4)assert.equal(cart[at('lureSites')+design-4],row.region)
    const offset=at('lureRoutes')+index*5
    const reward=row.draw?plan.lures.indexOf(row.draw.lure)+8:255
    assert.deepEqual([...cart.subarray(offset,offset+5)],
      [...row.ids,row.draw?row.ids.indexOf(row.draw.id):255,reward])
  }
  assert.equal(seen.size,38)
})

test('every packed source, note, and visitor page is reachable and bounded',()=>{
  const seen=new Set([0,1,2,3,4])
  assert.equal(nav.length*128,frames.length)
  for(let i=0;i<14;i++){
    const list=5+i
    const first=links(list)[2]
    const count=i<4?plan.wild.flat().filter(s=>s.type===i).length:
      plan.routes.filter(r=>r.draw?.lure===plan.lures[i]).length
    seen.add(list)
    assert.equal(links(list)[3],0)
    for(let j=0;j<count;j++){
      const id=first+j
      seen.add(id)
      const [up,down,note,back,gate]=links(id)
      assert.deepEqual([up,down,note,back,gate],[id-(j>0),id+(j+1<count),19+i,list,i])
      assert.ok(page(id).some((b,k)=>k>=256&&k%128<49&&b),'portrait ink')
    }
    const note=19+i
    seen.add(note)
    assert.equal(links(note)[3],list)
    let visit=links(note)[2]
    for(let k=0;k<(i<4?7:1);k++){
      const route=i<4?k*4+i:24+i
      assert.equal(visit,33+route)
      seen.add(visit)
      assert.equal(links(visit)[5],route)
      assert.equal(links(visit)[3],list)
      visit=links(visit)[1]
    }
  }
  assert.equal(seen.size,frames.length/1024)
  for(const id of seen)assert.ok(page(id).some(Boolean))
})

test('wild guide agrees with campaign encounters, tiers and chances',()=>{
  const common=JSON.parse(read('data/lure-sources.toml').toString().split('=')[1].trim().replace(/,\s*\]$/,']'))
  for(const [type,rows] of common.entries()){
    assert.deepEqual(rows,plan.wild.flatMap((list,i)=>list.filter(r=>r.type===type)
      .map(({id,chance,tier})=>[i,id,chance,tier])))
  }
})
