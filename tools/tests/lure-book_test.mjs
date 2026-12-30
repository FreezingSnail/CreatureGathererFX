import assert from 'node:assert/strict'
import test from 'node:test'
import {readFileSync} from 'node:fs'
import {runInNewContext} from 'node:vm'
import {decodePng} from '../creature-sprite-export.mjs'
import {lurePlan} from '../balance/lure-plan.mjs'

const read=path=>readFileSync(new URL('../../'+path,import.meta.url))
const header=read('src/fxdata.h').toString()
const cart=read('dist/fxdata-data.bin')
const at=name=>Number(header.match(new RegExp(name+' = (0x[0-9a-f]+)','i'))[1])
const nav=cart.subarray(at('lureNav'),at('atlasIndex'))
const frames=cart.subarray(at('lurePages'),at('lureItemLabels'))
const page=i=>frames.subarray(i*1024,i*1024+1024)
const sites=Array.from({length:Math.floor(nav.length/12)},(_,i)=>{
  const offset=i*12
  return [0,2,4,6].map(n=>nav.readUInt16LE(offset+n))
})
const extraPages=sites.flatMap(([a,b])=>[a,b]).filter(i=>i>=990).sort((a,b)=>a-b)
const plan=lurePlan()

test('offline lure book follows the cartridge for both phases and linked tabs at all 38 boxes',()=>{
  const html=read('docs/lure-book.html').toString()
  const data=html.split('id="cart" type="application/json">')[1].split('</script>')[0]
  const screen=Buffer.alloc(1024)
  const ctx={fillRect(x,y,w,h){
    if(this.fillStyle==='black')screen.fill(0)
    else screen[x+128*(y>>3)]|=1<<(y%8)
  }}
  const element=()=>({setAttribute(){},append(){},getContext:()=>ctx})
  const elements={'#cart':{textContent:data},'#save':{selectedIndex:2}}
  const document={querySelector:id=>elements[id]??=element(),createElement:element,
    querySelectorAll:()=>[],addEventListener(){}}
  let tick
  const window={matchMedia:()=>({matches:false}),setInterval(fn){tick=fn}}
  const env={document,window,atob}
  runInNewContext(html.split('<script>')[1].split('</script>')[0]+
    '\nthis.book={select,input,hint}',env)
  const {select,input,hint}=env.book
  let count=0
  for(let i=0;i<14;i++){
    select(i);input('b');input('a');input('ArrowRight')
    const start=128+i
    let site=start
    do{
      const [first,second,,next]=sites[site]
      assert.deepEqual(screen,page(second),hint())
      tick();assert.deepEqual(screen,page(first),hint());tick()
      for(const offset of [8,10]){
        input('ArrowRight')
        assert.deepEqual(screen,page(nav.readUInt16LE(12*site+offset)),hint())
      }
      input('ArrowDown');input('ArrowLeft');input('ArrowLeft')
      site=next
      assert.ok(++count<=38)
    }while(site!==start)
    assert.deepEqual(screen,page(sites[start][1]),'wrap back to the first site')
  }
  assert.equal(count,38)
})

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
  assert.equal(nav.length,sites.length*12)
  assert.equal(frames.length,990*1024+extraPages.length*1024)
  for(let i=0;i<142;i++){
    const row=bank=>frames.subarray(706*1024+(bank*142+i)*256,706*1024+(bank*142+i+1)*256)
    assert.ok(row(0).every((b,x)=>x%128<22||x%128>=44||!b))
    assert.notDeepEqual(row(0),row(2))
    if(i<128)assert.notDeepEqual(row(1),row(2))
    for(let bank=0;bank<4;bank++)assert.ok(page(9+bank*142+i).some(Boolean))
  }
})

test('each Compendium entry owns a complete non-overlapping lure-site loop',()=>{
  assert.equal(nav.length%12,0)
  assert.ok(sites.length>=142)
  const claimed=new Set()
  const walk=(start,link)=>{
    const seen=new Set(),order=[]
    let current=start
    while(!seen.has(current)){
      assert.ok(current<sites.length,'site link stays in the directory')
      seen.add(current)
      order.push(current)
      current=sites[current][link]
    }
    assert.equal(current,start,'site loop returns to its entry')
    return order
  }
  for(let id=0;id<142;id++){
    assert.equal(sites[id][0],151+id,`entry ${id} starts with its original phase`)
    const forward=walk(id,3),backward=walk(id,2)
    assert.deepEqual([...backward].sort((a,b)=>a-b),[...forward].sort((a,b)=>a-b),`entry ${id} loops both ways`)
    for(const [i,site] of forward.entries()){
      const shared=id>=128&&id<132&&i>0
      const third=shared?868+(i-1)*8+id-128:293+id
      assert.equal(nav.readUInt16LE(site*12+8),third,`site ${site} third tab stays on station`)
      assert.equal(nav.readUInt16LE(site*12+10),third+(shared?4:142),`site ${site} fourth tab`)
      assert.ok(!claimed.has(site),`site ${site} belongs to only one entry`)
      claimed.add(site)
      assert.equal(sites[sites[site][3]][2],site,`entry ${id} next link reverses`)
      assert.equal(sites[sites[site][2]][3],site,`entry ${id} previous link reverses`)
    }
  }
  assert.equal(claimed.size,sites.length,'all directory sites belong to an entry loop')
})

test('site phase frames are distinct, contiguous, and preserve their shared chrome',()=>{
  assert.ok(extraPages.every((id,i)=>id===990+i),'new frame ids have no holes')
  assert.equal(new Set(extraPages).size,extraPages.length,'new frame ids are unique')
  for(let site=0;site<sites.length;site++){
    const [first,second]=sites[site]
    for(const id of [first,second])assert.ok(id<980||id>=990,`site ${site} references a full frame`)
    const a=page(first),b=page(second)
    assert.equal(a.length,1024,`site ${site} first image is a full frame`)
    assert.equal(b.length,1024,`site ${site} second image is a full frame`)
    assert.deepEqual(a.subarray(0,128),b.subarray(0,128),`site ${site} header is unchanged`)
    assert.notDeepEqual(a.subarray(128,896),b.subarray(128,896),`site ${site} map body differs`)
    assert.deepEqual(a.subarray(896),b.subarray(896),`site ${site} footer is unchanged`)
  }
})

test('the guide thanks collectors below the intact lure gauge on both selections',()=>{
  const strip=frames.subarray(857*1024,857*1024+128)
  const {width,pixels}=decodePng(read('images/ArduFont_5x6.png'))
  const text='All 128! Thanks! - Guide'
  for(const index of [4,5,858]){
    const expected=Buffer.from(page(index).subarray(896))
    assert.ok(expected.every(b=>b<=1),'footer is clear for the completion note')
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
    for(const [x,y,w,h] of [[0,0,128,16],[37,31,12,5]]){
      for(let i=0;i<w;i++)for(let j=0;j<h;j++)assert.equal(pixel(x+i,y+j),0)
    }
  }
  for(let id=0;id<128;id++){
    const header=bank=>frames.subarray(916*1024+bank*32768+id*256,916*1024+bank*32768+id*256+256)
    const assign=header(0),release=header(1)
    assert.deepEqual(assign.subarray(0,128),release.subarray(0,128))
    assert.ok(assign.subarray(0,69).some(Boolean))
    assert.ok(assign.subarray(79,87).every(b=>!b))
    assert.ok(assign.subarray(128+15,128+27).every(b=>!b))
    assert.equal(assign.subarray(128+60,128+105).some(Boolean),![67,91,104,116].includes(id))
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
      if(i%128<66 || i<7*128)assert.equal(on[i],off[i])
    }
  }
})

test('regional visitor and wild tabs are distinct and masks include a living reserve action',()=>{
  for(let region=1;region<7;region++)for(let design=0;design<4;design++){
    const index=860+region*8+design
    assert.ok(page(index).some(Boolean))
    assert.notDeepEqual(page(index),page(index+4))
    assert.notDeepEqual(page(index),page(9+142*2+128+design))
  }
  const moves=frames.subarray(980*1024,980*1024+64*152)
  assert.equal(moves.length,64*152)
  for(let mask=0;mask<32;mask++){
    const offset=mask*152
    const lead=moves.subarray(offset,offset+152)
    const reserve=moves.subarray(offset+32*152,offset+33*152)
    assert.deepEqual(lead.subarray(0,76),reserve.subarray(0,76))
    assert.ok(lead.subarray(76).every(b=>!b))
    assert.ok(reserve.subarray(76).some(Boolean))
  }
})
