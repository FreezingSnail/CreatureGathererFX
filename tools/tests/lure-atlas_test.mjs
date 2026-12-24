import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {execFileSync} from 'node:child_process'

const root=new URL('../../',import.meta.url)
const read=path=>readFileSync(new URL(path,root))
const html=read('docs/lure-atlas.html').toString()
const atlas=JSON.parse(html.match(/^const D=(.*)$/m)[1])

test('all three guides are current and use the 14 inventory designs',()=>{
  execFileSync(process.execPath,['tools/balance/build-lure-atlas.mjs','--check'],{cwd:root})
  const svg=read('docs/lure-map.svg').toString()
  const md=read('docs/lure-routes.md').toString()
  assert.doesNotMatch(html.split("<script>")[0]+svg+md,/\bproposal\b|\bproposed\b|\bundefined\b/i)
  assert.deepEqual(atlas.lures,['Bell','Sponge','Dandelion','Acorn','Sap','Pearl','Honeycomb',
    'Mushroom','Battery','Quartz','Tooth','Old Seed','Moonbloom','Scale'])
  atlas.lures.forEach((name,i)=>{
    assert.ok(svg.includes('>'+name+'</text>'),name)
    assert.ok(md.includes(' | '+name+' | '),name)
    assert.ok(svg.includes(atlas.portraits[i]),name)
    assert.equal(atlas.portraits[i],'data:image/png;base64,'+
      read('images/lures/'+String(i).padStart(2,'0')+'.png').toString('base64'))
  })
})

test('the published atlas matches all packed visits, DRAW cursors and rewards',()=>{
  const cart=read('dist/fxdata-data.bin')
  const header=read('src/fxdata.h').toString()
  const at=name=>Number(header.match(new RegExp(name+' = (0x[0-9a-f]+)','i'))[1])
  const seen=new Set()
  for(const {region,lure,ids,draw} of atlas.routes){
    const type=atlas.lures.indexOf(lure)
    const index=type<4?region*4+type:type+24
    assert.ok(index>=0&&index<38&&!seen.has(index))
    seen.add(index)
    if(type>=4)assert.equal(region,cart[at('lureSites')+type-4])
    const start=at('lureRoutes')+index*5
    assert.deepEqual([...cart.subarray(start,start+5)],
      [...ids,draw?ids.indexOf(draw.id):255,draw?atlas.lures.indexOf(draw.lure)+8:255])
  }
  assert.equal(seen.size,38)
})
