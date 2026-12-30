import assert from 'node:assert/strict'
import test from 'node:test'
import {readFileSync} from 'node:fs'

const read=path=>readFileSync(new URL('../../'+path,import.meta.url))
const header=read('src/fxdata.h').toString()
const cart=read('dist/fxdata-data.bin')
const at=name=>Number(header.match(new RegExp(name+' = (0x[0-9a-f]+)','i'))[1])
const regions=JSON.parse(read('data/world-regions.json'))
const index=cart.subarray(at('atlasIndex'),at('atlasPages'))
const pages=cart.subarray(at('atlasPages'),at('atlasPins'))
const pins=cart.subarray(at('atlasPins'),at('worldTracks'))
const project=(x,y)=>[6+Math.floor((x-16)*51/143),20+Math.floor((y-16)*30/67)]

function localPoint(x,y,r){
  function projectAxis(n,steps,span,limit,mid){
    const width=Math.min(span,steps*limit)
    return mid-Math.floor(width/2)+Math.round(n*width/Math.max(1,steps))
  }
  if(r[4]>33){
    const top=r[2]+Math.max(0,r[4]-46)
    return [projectAxis(x-r[1],r[3]-1,38,5,103),projectAxis(Math.max(0,y-top),Math.min(46,r[4])-1,45,4,31)]
  }
  return [projectAxis(x-r[1],r[3]-1,54,5,95),projectAxis(y-r[2],r[4]-1,32,4,35)]
}

function record(x,y){
  const offset=5*(y*256+x)
  return [...index.subarray(offset,offset+5)]
}

function pixels(frame){
  const out=Array.from({length:16},()=>Array(11).fill(null))
  for(let page=0;page<2;page++)for(let x=0;x<11;x++){
    const offset=page*22+x*2, ink=frame[offset], mask=frame[offset+1]
    for(let bit=0;bit<8;bit++)if(mask&(1<<bit))out[page*8+bit][x]=Number(Boolean(ink&(1<<bit)))
  }
  return out
}

test('atlas index packs all 65,536 five-byte world records',()=>{
  assert.equal(regions.length,89)
  assert.equal(index.length,65536*5)
})

test('every crop uses first-match page order, local inset projection, and correct world anchor',()=>{
  const seen=Array(regions.length).fill(0),roomPins=new Map()
  for(let y=0;y<256;y++)for(let x=0;x<256;x++){
    const id=regions.findIndex(r=>x>=r[1]&&x<r[1]+r[3]&&y>=r[2]&&y<r[2]+r[4])
    if(id<0)continue
    const r=regions[id],actual=record(x,y)
    assert.equal(actual[0],id,`${r[0]} at ${x},${y}: first matching crop`)
    assert.deepEqual(actual.slice(1,3),localPoint(x,y,r),`${r[0]} local projection at ${x},${y}`)
    seen[id]++
    if(id===r[7]) assert.deepEqual(actual.slice(3,5),project(x,y),`${r[0]} surface projection at ${x},${y}`)
    else {
      const point=actual.slice(3,5).join(',')
      if(roomPins.has(id))assert.equal(point,roomPins.get(id),`${r[0]} keeps one world pin`)
      else roomPins.set(id,point)
    }
  }
  assert.ok(seen.every(n=>n>0),'every declared crop is addressable in its declared order')

  const east=regions.findIndex(r=>r[0]==='East house')
  const eastLanding=regions[east]
  assert.deepEqual(record(eastLanding[5],eastLanding[6]).slice(3,5),project(83,72),'Starter East house pins to its outside door')
  const lobby=regions.findIndex(r=>r[0]==='Trail Club lobby')
  const trial=regions.findIndex(r=>r[0]==='Trail trial')
  for(const id of [lobby,trial]){
    const r=regions[id]
    assert.deepEqual(record(r[5],r[6]).slice(3,5),project(44,73),`${r[0]} pins through the Trail lobby entrance`)
  }
  assert.equal(pages.length,regions.length*1024)
})

test('eight interleaved PLUSMASK pin frames keep a white tip and animate three poses per direction',()=>{
  assert.equal(pins.length,8*44)
  const frames=Array.from({length:8},(_,i)=>pixels(pins.subarray(i*44,(i+1)*44)))
  for(let frame=0;frame<8;frame++){
    const tipY=frame<4?14:1,grid=frames[frame]
    assert.equal(grid[tipY][5],1,`frame ${frame} keeps its white tip`)
    for(let dy=-1;dy<=1;dy++)for(let dx=-1;dx<=1;dx++){
      if(dx||dy)assert.equal(grid[tipY+dy][5+dx],0,`frame ${frame} keeps a dark neighbor`)
    }
  }
  assert.deepEqual(frames[1],frames[3])
  assert.deepEqual(frames[5],frames[7])
  assert.notDeepEqual(frames[0],frames[1])
  assert.notDeepEqual(frames[1],frames[2])
  assert.notDeepEqual(frames[4],frames[5])
  assert.notDeepEqual(frames[5],frames[6])
})

test('every walkable tile in the tall Spore Galleries has its own dot clear of the caption and legend',()=>{
  const map=read('fxdata/generated/raw_map.bin')
  const id=regions.findIndex(r=>r[0]==='Rootheart · Spore Galleries')
  const [,l,t,w,h]=regions[id],dots=new Set(),rows=new Set()
  for(let y=t;y<t+h;y++)for(let x=l;x<l+w;x++){
    if(!(map[2*(256*y+x)+1]&4))continue
    const [page,u,v]=record(x,y)
    assert.equal(page,id)
    assert.ok(v>=9&&v<=54,'the pin stays between the title and legend')
    assert.ok(v>=15||u>=95,'the caption stays visible')
    assert.ok(!dots.has(v*128+u),'duplicate local dot for '+[x,y])
    dots.add(v*128+u)
    rows.add(v)
  }
  assert.equal(rows.size,46)
})
