import assert from 'node:assert/strict'
import test from 'node:test'
import {readFileSync} from 'node:fs'
import {decodePng} from '../creature-sprite-export.mjs'
import {readRecruits} from '../balance/recruits.mjs'
import {habitatCards} from '../balance/habitat-cards.mjs'

const read=path=>readFileSync(new URL('../../'+path,import.meta.url))
const header=read('src/fxdata.h').toString()
const cart=read('dist/fxdata-data.bin')
const at=name=>Number(header.match(new RegExp(name+' = (0x[0-9a-f]+)','i'))[1])
const regions=JSON.parse(read('data/world-regions.json'))
const rawMap=read('fxdata/generated/raw_map.bin')
const nav=cart.subarray(at('lureNav'),at('atlasIndex'))
const atlasIndex=cart.subarray(at('atlasIndex'),at('atlasPages'))
const pages=cart.subarray(at('lurePages'),at('lureItemLabels'))
const siteRecords=Array.from({length:Math.floor(nav.length/12)},(_,i)=>{
  const offset=i*12
  return [0,2,4,6,8,10].map(n=>nav.readUInt16LE(offset+n))
})
const page=i=>pages.subarray(i*1024,i*1024+1024)
const font=decodePng(read('images/ArduFont_5x6.png'))
const source=read('fxdata/data/encounters.txt').toString()

function sourceArray(name){
  const match=source.match(new RegExp(`${name}\\[\\]\\s*=\\s*\\{([\\s\\S]*?)\\};`))
  assert.ok(match,`Missing game encounter array ${name}`)
  return [...match[1].replace(/\/\/.*$/gm,'').matchAll(/\d+/g)].map(([value])=>Number(value))
}

const zoneDefs=sourceArray('zoneDefs')
const tables=sourceArray('tables')
const zoneTables=new Map()
assert.equal(zoneDefs.length%10,0)
assert.equal(tables.length%12,0)
for(let i=0;i<zoneDefs.length;i+=10){
  const chunk=zoneDefs[i]|(zoneDefs[i+1]<<8)
  if(chunk===0xffff)break
  const table=zoneDefs[i+2]*12
  zoneTables.set(chunk,tables.slice(table,table+10))
}

function wildPatches(){
  assert.equal(rawMap.length,256*256*2)
  assert.equal(atlasIndex.length,256*256*5)
  const out=Array.from({length:128},()=>new Map())
  for(let y=0;y<256;y++)for(let x=0;x<256;x++){
    const cell=y*256+x
    if(cell>=256*256-2)continue
    const word=rawMap.readUInt16LE(cell*2)
    const props=word>>>10
    if(!(word&0x03ff)||(props&0x11)!==0x11)continue
    const chunk=(y>>2)*32+(x>>3),slots=zoneTables.get(chunk)
    if(!slots)continue
    const offset=cell*5,pageId=atlasIndex[offset]
    for(const species of new Set(slots)){
      assert.ok(species<128,`Game wild table species ${species} is not a creature id`)
      const sites=out[species]
      if(!sites.has(pageId))sites.set(pageId,[])
      sites.get(pageId).push({x,y,px:atlasIndex[offset+1],py:atlasIndex[offset+2]})
    }
  }
  return out
}

function loop(entry){
  const seen=new Set(),ids=[]
  let site=entry
  while(!seen.has(site)){
    assert.ok(site<siteRecords.length,'habitat link is in the nav directory')
    seen.add(site)
    ids.push(site)
    site=siteRecords[site][3]
  }
  assert.equal(site,entry,'habitat next links return to their entry')
  return ids
}

function textBits(target,x,y,value,invert=false){
  for(const [i,ch] of [...value].entries())for(let col=0;col<5;col++)for(let row=0;row<6;row++){
    const gx=ch.charCodeAt(0)
    const pixel=font.pixels[4*(row*font.width+gx*5+col)]>=128
    if(pixel){
      const bit=1<<(y+row)
      if(invert)target[x+i*5+col]&=~bit
      else target[x+i*5+col]|=bit
    }
  }
}

function headerFrame(title){
  const out=Buffer.alloc(128,0xff)
  textBits(out,0,1,title,true)
  textBits(out,91,1,'<2/4> B',true)
  return out
}

const labels={
  'Huskfield Village':'Huskfield',
  'Sunken Works · Intake':'Sunken Intake',
  'Sunken Works · Sluices':'Sunken Sluices',
  'Sunken Works · Bell chamber':'Sunken Bell',
  'Sunken Works · Pump Room':'Sunken Pump Room',
  'Rootheart · Grove':'Rootheart Grove',
  'Rootheart · Heartwood':'Heartwood',
  'Rootheart · Taproot Fork':'Taproot Fork',
  'Rootheart · Spore Galleries':'Spore Galleries',
  'Reliquary · Hall of Ribs':'Hall of Ribs',
  'Reliquary · Split Vault':'Split Vault',
  'Reliquary · Orrery':'Orrery',
  'B1 · The Cuttings':'B1 The Cuttings',
  'B2 · The Spillway':'B2 The Spillway',
  'B3 · Crystal Hall':'B3 Crystal Hall',
  'B4 · Crystal Beds':'B4 Crystal Beds',
}

function footerFrame(pageId,position,count){
  const out=Buffer.alloc(128)
  const writeText=(x,y,value)=>textBits(out,x,y-56,value)
  const mark=(x,y,rows)=>rows.forEach((bits,j)=>{
    for(let i=0;i<8;i++)if(bits&(128>>i))out[x+i]|=1<<(y+j-56)
  })
  writeText(1,57,labels[regions[pageId][0]]||regions[pageId][0])
  if(count>1){
    const value=`${position+1}/${count}`,x=128-5*value.length
    writeText(x,57,value)
    mark(x-19,56,[0x10,0x38,0x7c,0x10,0x10,0x10,0x10,0])
    mark(x-11,56,[0x10,0x10,0x10,0x10,0x7c,0x38,0x10,0])
  }
  return out
}

const guide=habitatCards({locations:true})
const patches=wildPatches()
const wildHeaders=new Set(Array.from({length:128},(_,id)=>headerFrame(`#${String(id+1).padStart(3,'0')} WILD`).toString('base64')))

test('WILD site loops match the game encounter tables, in atlas page order, without extras',()=>{
  assert.equal(nav.length%12,0)
  assert.equal(nav.length,siteRecords.length*12)
  assert.equal(regions.length,89)
  assert.ok(siteRecords.length>=142)
  const covered=new Set()
  for(let species=0;species<142;species++){
    const sites=loop(species),eligible=species<128?[...patches[species].keys()].sort((a,b)=>a-b):[]
    assert.ok(sites.length>=eligible.length,`#${String(species+1).padStart(3,'0')} has all eligible sites`)
    for(let i=0;i<eligible.length;i++){
      const siteId=sites[i],pageId=eligible[i],tiles=patches[species].get(pageId)
      assert.ok(!covered.has(siteId),'one nav site cannot serve two creatures')
      covered.add(siteId)
      const [phase0,phase1]=siteRecords[siteId]
      const title=`#${String(species+1).padStart(3,'0')} WILD`
      assert.equal(guide[species][i].page,pageId)
      assert.deepEqual(guide[species][i].tiles,tiles.map(({x,y})=>[x,y]),`${title} exact map feedback coordinates`)
      for(const phase of [phase0,phase1]){
        const frame=page(phase)
        assert.equal(frame.length,1024,`${title} phase ${phase} is a whole frame`)
        assert.deepEqual(frame.subarray(0,128),headerFrame(title),`${title} header at x0,y1 is reversed`)
        assert.deepEqual(frame.subarray(896),footerFrame(pageId,i,sites.length),`${title} region label stays left`)
        for(const {px,py}of tiles){
          const byte=frame[(py>>3)*128+px]
          assert.ok(byte&(1<<(py&7)),`${title} tile centre ${px},${py} is lit in phase ${phase}`)
        }
      }
    }
    for(const siteId of sites.slice(eligible.length)){
      for(const phase of siteRecords[siteId].slice(0,2))
        assert.ok(!wildHeaders.has(page(phase).subarray(0,128).toString('base64')),
          `#${String(species+1).padStart(3,'0')} has no spurious WILD site`)
      covered.add(siteId)
    }
  }
  assert.equal(covered.size,siteRecords.length,'every nav site is accounted for')
})

test('#002 WILD retains its first real encounter patch and both lit phases',()=>{
  const species=1,sites=loop(species),eligible=[...patches[species].keys()].sort((a,b)=>a-b)
  assert.ok(eligible.length>0,'#002 has a real wild table location')
  const [pageId]=eligible,tiles=patches[species].get(pageId),[phase0,phase1]=siteRecords[sites[0]]
  for(const phase of [phase0,phase1]){
    const frame=page(phase)
    assert.deepEqual(frame.subarray(0,128),headerFrame('#002 WILD'))
    for(const {px,py}of tiles){
      const byte=frame[(py>>3)*128+px]
      assert.ok(byte&(1<<(py&7)),`#002 tile centre ${px},${py} is lit in phase ${phase}`)
    }
  }
})

test('all other destinations use the real interaction tile, lure, tools and quest reward',()=>{
  const world=JSON.parse(read('maps/world_map.json'))
  const events=[...world.scripts,...world.npcs]
  const find=op=>{
    const rows=events.filter(e=>e.script.split(';').some(line=>line.trim().endsWith(op)))
    assert.equal(rows.length,1,'unique encounter interaction for '+op)
    return rows[0]
  }
  const {fields,starter,companions}=readRecruits()
  const lures=[...read('data/text/lure-flavor.md').toString().matchAll(/^## \d+ (.+)$/gm)].map(m=>m[1].trim())
  const expected=Array.from({length:142},()=>[])
  function add(id,{x,y},method){expected[id].push({method,x,y})}
  for(let route=0;route<38;route++){
    const area=route<28?Math.floor(route/4):cart[at('lureSites')+route-28]
    const design=route<28?route%4:route-24
    const event=find('station '+area),start=at('lureRoutes')+5*route
    for(const id of [128+design,...cart.subarray(start,start+3)])
      add(id,event,'BOX '+lures[design])
  }
  for(const {site,bait,ids} of fields){
    const event=find('field '+site),s=event.script
    const action=s.includes('!flag_zzz_tools_brush stop')?'BRUSH':
      s.includes('!flag_zzz_tools_hook stop')?'HOOK':'ROD'
    if(action!=='BRUSH')assert.ok(s.includes('!flag_zzz_tools_rod stop'),'casts require the rod')
    for(const id of new Set(ids))add(id,event,action+' '+lures[bait<12?Math.floor(bait/3):bait-8])
  }
  const gifts=['Beacon','Caramel','Dawn','Chime']
  for(const [i,id] of companions.entries()){
    const event=find('grant_companion '+id)
    assert.ok(event.script.toLowerCase().includes(gifts[i].toLowerCase()))
    add(id,event,'QUEST '+gifts[i])
  }
  for(const id of starter)add(id,find('picker starter'),'FIRST BOX')
  const ordered=sites=>sites.map(s=>JSON.stringify(s)).sort()
  for(const [id,list] of guide.entries()){
    const actual=[]
    for(const [position,site] of list.entries()){
      if(site.method==='WILD')continue
      assert.equal(site.tiles.length,1,'single interaction tile')
      const [[x,y]]=site.tiles,offset=(256*y+x)*5
      const [area,u,v,a,b]=atlasIndex.subarray(offset,offset+5)
      assert.equal(area,site.page)
      actual.push({method:site.method,x,y})
      const title=(id<128?'#'+String(id+1).padStart(3,'0')+' ':'')+site.method
      for(const encoded of site.frames){
        const frame=Buffer.from(encoded,'base64')
        assert.deepEqual(frame.subarray(0,128),headerFrame(title))
        assert.deepEqual(frame.subarray(896),footerFrame(area,position,list.length))
        for(const [px,py] of [[u,v],[a,b]]){
          const lit=(x,y)=>!!(frame[x+128*(y>>3)]&(1<<(y%8)))
          assert.ok(lit(px,py)&&!lit(px-1,py)&&!lit(px+1,py),title+' fixed target')
        }
      }
    }
    assert.deepEqual(ordered(actual),ordered(expected[id]),'entry '+id+' sites')
  }
})
