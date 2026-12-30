import assert from 'node:assert/strict'
import test from 'node:test'
import {readFileSync} from 'node:fs'
import {decodePng} from '../creature-sprite-export.mjs'
import {lurePlan} from '../balance/lure-plan.mjs'

const read=path=>readFileSync(new URL('../../'+path,import.meta.url))
const header=read('src/fxdata.h').toString()
const cart=read('dist/fxdata-data.bin')
const at=name=>Number(header.match(new RegExp(name+' = (0x[0-9a-f]+)','i'))[1])
const nav=cart.subarray(at('lureNav'),at('atlasIndex'))
const frames=cart.subarray(at('lurePages'),at('lureItemLabels'))
const page=i=>frames.subarray(i*1024,i*1024+1024)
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

test('packed guide rows conceal undiscovered entries and every detail fits',()=>{
  assert.equal(nav.length,142)
  assert.equal(frames.length,857*1024+128)
  for(let i=0;i<142;i++){
    assert.ok(nav[i]>0 && nav[i]<128)
    const row=bank=>frames.subarray(706*1024+(bank*142+i)*256,706*1024+(bank*142+i+1)*256)
    assert.ok(row(0).every((b,x)=>x%128<22||!b))
    assert.notDeepEqual(row(0),row(2))
    if(i<128)assert.notDeepEqual(row(1),row(2))
    for(let bank=0;bank<4;bank++)assert.ok(page(9+bank*142+i).some(Boolean))
  }
})

test('the guide thanks collectors below the intact lure gauge on both selections',()=>{
  const strip=frames.subarray(857*1024)
  const {width,pixels}=decodePng(read('images/ArduFont_5x6.png'))
  const text='All 128! Thanks! - Guide'
  for(const index of [4,5]){
    const expected=Buffer.from(page(index).subarray(896))
    assert.ok(expected.every(b=>b<=1),'only row 56 contains gauge pixels')
    for(let i=0;i<text.length;i++)for(let x=0;x<5;x++)for(let y=0;y<6;y++){
      const offset=4*(y*width+text.charCodeAt(i)*5+x)
      if(pixels[offset]>=128 && pixels[offset+3]>=128)expected[4+i*5+x]|=1<<(y+2)
    }
    assert.deepEqual(strip,expected)
  }
})

test('release opens on Cancel and leaves live name, level, HP and slot clear',()=>{
  for(const index of [855,856]){
    const frame=page(index)
    const pixel=(x,y)=>(frame[x+128*(y>>3)]>>(y&7))&1
    assert.equal(pixel(29,54),Number(index===855),'Cancel outline')
    assert.equal(pixel(29,43),Number(index===856),'Release outline')
    for(const [x,y,w,h] of [[32,4,80,8],[114,5,12,5],[24,33,12,5],[88,33,12,5]]){
      for(let i=0;i<w;i++)for(let j=0;j<h;j++)assert.equal(pixel(x+i,y+j),0)
    }
  }
})

test('quest cards follow live flag IDs and retain a distinct completion frame',()=>{
  const quests=JSON.parse(read('data/questbook.json'))
  const flags=new Map([...read('src/flags/flags.hpp').toString().matchAll(/uint16_t (flag_\w+) = (\d+);/g)]
    .map(([,key,value])=>[key,Number(value)]))
  const bank=read('fxdata/generated/questPages.bin')
  assert.deepEqual(cart.subarray(at('questPages'),at('questPages')+bank.length),bank)
  assert.equal(quests.length,Number(header.match(/questPagesCount = (\d+);/)[1]))
  let frame=0
  for(const [i,quest] of quests.entries()){
    const ids=quest.steps.map(([key])=>flags.get(key))
    assert.ok(ids.every(id=>id!==undefined))
    const expected=[frame,...ids]
    while(expected.length<8)expected.push(255)
    assert.deepEqual([...bank.subarray(8*i,8*i+8)],expected,quest.title)
    const cards=new Set()
    for(let j=0;j<=ids.length;++j){
      const offset=8*quests.length+frame++*1024
      const page=bank.subarray(offset,offset+1024)
      assert.equal(page.length,1024)
      assert.ok(page.some(Boolean))
      if (j===ids.length && quest.portrait) {
        const {width,height,pixels}=decodePng(read('images/questbook/'+quest.portrait+'.png'))
        assert.deepEqual([width,height],[48,48])
        for(let y=0;y<height;y++)for(let x=0;x<width;x++){
          const i=4*(y*width+x)
          const on=page[((14+y)>>3)*128+79+x] & (1<<((14+y)&7))
          assert.equal(Boolean(on),pixels[i]>=128 && pixels[i+3]>=128,quest.title)
        }
      }
      cards.add(page.toString('base64'))
    }
    assert.equal(cards.size,ids.length+1,quest.title)
  }
  assert.equal(bank.length,8*quests.length+frame*1024)
})

test('wild guide agrees with campaign encounters, canonical items and chances',()=>{
  const common=JSON.parse(read('data/lure-sources.toml').toString().split('=')[1].trim().replace(/,\s*\]$/,']'))
  for(const [type,rows] of common.entries()){
    assert.deepEqual(rows,plan.wild.flatMap((list,i)=>list.filter(r=>r.type===type)
      .map(({id,chance})=>[i,id,chance,2])))
  }
})

test('music toggle preserves every field menu choice including Save',()=>{
  for(let cursor=0;cursor<4;cursor++){
    const on=page(cursor), off=page(851+cursor)
    assert.notDeepEqual(on,off)
    for(let i=0;i<1024;i++){
      if(i%128<80 || i>=4*128)assert.equal(on[i],off[i])
    }
  }
})
