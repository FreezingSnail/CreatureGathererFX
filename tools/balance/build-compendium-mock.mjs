// From the FX project root, run after make gen.
import {readFileSync as read,writeFileSync} from 'node:fs'
import {lurePlan} from './lure-plan.mjs'
import {effortData} from './collection-effort.mjs'
const {fields,edges}=effortData()
const {regions,routes,wild,lures:keys}=lurePlan()
const header=read('src/fxdata.h','utf8'), cart=read('dist/fxdata-data.bin')
const at=k=>Number(header.match(new RegExp(k+' = (0x[0-9A-Fa-f]+)'))[1])
const font=[...cart.subarray(at('fontTrimmed')+4,at('fontTrimmed')+379)]
const creatures=JSON.parse(read('data/json/creatures.json'))
const names=[...read("data/text/strings.txt","utf8").matchAll(/creature(\d+)\s*= "([^"]+)"/g)]
for(const [,i,name] of names)creatures[i].name=name
const notes=k=>read('data/text/'+k+'-flavor.md','utf8').split(/^## \d+ /m).slice(1).map(s=>{
  let [name,...rest]=s.split('\n')
  return {name:name.trim(),note:rest.join(' ').replace(/\s+/g,' ').trim()}
})
const lures=notes('lure'),bios=notes('compendium')
if(lures.length!==14||creatures.length!==128) throw Error('Check roster and notes')
function picture(pixel){
  const b=Buffer.alloc(288)
  for(let y=0;y<48;y++)for(let x=0;x<48;x++) if(pixel(x,y)) b[(y>>3)*48+x]|=1<<(y%8)
  return b.toString('base64')
}
for(const c of creatures){
  const start=at('battleSprites48')+4+c.id*1152
  c.pic=picture((x,y)=>cart[start+2*((y>>3)*48+x)]&(1<<(y%8)))
  c.note=bios[c.id]?.note??""
  const areas=new Set()
  wild.forEach((rows,r)=>{if(rows.some(v=>v.id===c.id))areas.add(r)})
  for(const r of routes) if(r.ids.includes(c.id)) areas.add(r.region)
  for(const f of fields)if(f.slots.includes(c.id))areas.add(f.site)
  c.next=edges[c.id]
  c.areas=[...areas].map(i=>regions[i])
}
for(let stage=0;stage<2;stage++)for(const c of creatures)if(!c.areas.length){
  const parent=creatures.find(p=>p.next?.to===c.id)
  if(parent)c.areas=parent.areas
}
if(creatures.some(c=>!c.areas.length))throw Error('Missing region')
lures.forEach((l,i)=>{
  const page=cart[at('lureNav')+(5+i)*8+2], start=at('lurePages')+page*1024
  l.pic=picture((x,y)=>cart[start+((y+14)>>3)*128+x+1]&(1<<((y+14)%8)))
  l.routes=routes.filter(r=>r.lure===keys[i]).map(r=>({region:regions[r.region],ids:r.ids}))
  l.sources=i<4?wild.flatMap((rows,r)=>rows.filter(v=>v.type===i).map(v=>({region:regions[r],id:v.id}))):
    routes.filter(r=>r.draw?.lure===keys[i]).map(r=>({region:regions[r.region],id:r.draw.id,input:keys.indexOf(r.lure)}))
})
const out='docs/compendium-mock.html', base=read(out,'utf8')
const html=base.replace(/<script id="cart" type="application\/json">.*?<\/script>/,()=>'<script id="cart" type="application/json">'+JSON.stringify({font,creatures,lures})+'</script>')
if(process.argv.includes('--check')){if(base!==html)throw Error('Refresh '+out)}
else writeFileSync(out,html)
