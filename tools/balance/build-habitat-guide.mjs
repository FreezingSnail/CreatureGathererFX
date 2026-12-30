// Run after make gen. Keep the lookup, guide coordinates, and handheld images
// together so a regenerated game cannot silently leave an old map in the guide.
import {readFileSync, writeFileSync} from 'node:fs'
import assert from 'node:assert/strict'
import {encodePng} from '../creature-sprite-export.mjs'
import {readRecruits} from './recruits.mjs'
import {habitatCards} from './habitat-cards.mjs'

const file=path=>new URL('../../'+path,import.meta.url)
const read=path=>readFileSync(file(path),'utf8')
const guide='docs/playtest-guide.html', html=read(guide)
const book=JSON.parse(html.split('const bookPages=')[1].split(';\nconst optionalWalks=')[0])
const regions=JSON.parse(read('data/world-regions.json'))
const index=readFileSync(file('fxdata/generated/atlasIndex.bin'))
const {names,edges}=readRecruits()
const lures=[...read('data/text/lure-flavor.md').matchAll(/^## \d+ (.+)$/gm)].map(m=>m[1].trim())
assert.equal(names.length,128)
assert.equal(lures.length,14)
const roster=names.concat(lures)
const growth=Object.fromEntries(Object.entries(edges).map(([from,g])=>[g.to,[+from,g.level]]))
const sites=habitatCards({locations:true})
const count=sites.flat().length
const cols=16,width=128*cols,height=64*Math.ceil(count/cols)
const pixels=Buffer.alloc(width*height*4)
const places={}
let image=0
// Choose the first stop in the same actual map crop. A walkthrough can
// cover more than one room and its overview may include unrelated areas.
function place(id){
  const [name,...bounds]=regions[id]
  for(let i=0;i<book.length;i++){
    const j=book[i].stops.findIndex(({x,y})=>index[5*(256*y+x)]===id)
    if(j>=0)return {name,bounds:bounds.slice(0,4),chapter:i,stop:j}
  }
  throw Error('No guide stop on '+name)
}
const entries=sites.map((list,id)=>({
  name:roster[id],from:growth[id],
  sites:list.map(({frames,page,method,tiles})=>{
    places[page]??=place(page)
    const panel=Buffer.from(frames[1],'base64'),n=image++
    for(let y=0;y<64;y++)for(let x=0;x<128;x++){
      const on=panel[(y>>3)*128+x]&(1<<(y&7))
      const offset=4*((Math.floor(n/cols)*64+y)*width+(n%cols)*128+x)
      pixels.writeUInt32BE(on?0xffffffff:0x000000ff,offset)
    }
    return {page,method,image:n,tiles}
  })
}))
const start='<script type="application/json" id="habitatData">',end='</script>'
const offset=html.indexOf(start),after=html.indexOf(end,offset)
assert.ok(offset>=0&&after>offset,'Missing habitat data block')
const data=JSON.stringify({entries,places,cols}).replaceAll('<','\\u003c')
const updated=html.slice(0,offset+start.length)+data+html.slice(after)
const asset='docs/assets/guidebook/habitats.png'
const png=encodePng({width,height,pixels})
if(process.argv.includes('--check')){
  assert.ok(html===updated&&png.equals(readFileSync(file(asset))),'Run node tools/balance/build-habitat-guide.mjs')
}else{
  writeFileSync(file(asset),png)
  writeFileSync(file(guide),updated)
}
console.log(entries.length+' entries, '+count+' sites on '+Object.keys(places).length+' maps')
