// From the FX project root, run after make gen.
import {readFileSync as read,writeFileSync} from 'node:fs'
import {lurePlan} from './lure-plan.mjs'
import {effortData} from './collection-effort.mjs'
const {fields,edges}=effortData()
const {regions,routes,wild,lures:keys}=lurePlan()
// The seven mainland contracts share one coordinate system. Exclude interior maps.
const boxes=['beta-area','areas/shellstone-bay','areas/huskfield-village','areas/dewcap-grove',
 'areas/market-city','areas/crystal-cavern','areas/fossil-grotto'].map((slug,i)=>{
 const src=read('data/'+slug+'.toml','utf8')
 const [x,y,right,bottom]=['min_x','min_y','max_x','max_y'].map(k=>Number(src.match(new RegExp('^'+k+' *= *(\\d+)','m'))[1]))
 return {name:regions[i],x,y,right,bottom}
})
const raw=read('fxdata/generated/raw_map.bin')
const tile=(x,y)=>raw.readUInt16LE(2*(256*y+x))
const left=Math.min(...boxes.map(b=>b.x)),top=Math.min(...boxes.map(b=>b.y))
const width=Math.max(...boxes.map(b=>b.right))-left+1,height=Math.max(...boxes.map(b=>b.bottom))-top+1
function terrain(w,h){
 return Array.from({length:h},(_,j)=>Array.from({length:w},(_,i)=>{
  const x=left+Math.floor((i+.5)*width/w),y=top+Math.floor((j+.5)*height/h)
  const region=boxes.findIndex(b=>x>=b.x&&x<=b.right&&y>=b.y&&y<=b.bottom)
  if(region<0)return 0
  // Broaden narrow paths slightly so they survive the habitat map.
  for(let dy=-2;dy<=2;dy++)for(let dx=-2;dx<=2;dx++){
   if(dx*dx+dy*dy<=5&&(tile(x+dx,y+dy)&1024))return region+1
  }
  return 0
 }))
}
const atlas={regions,large:terrain(90,40)}
const header=read('src/fxdata.h','utf8'), cart=read('dist/fxdata-data.bin')
const at=k=>Number(header.match(new RegExp(k+' = (0x[0-9A-Fa-f]+)'))[1])
// Building study uses existing world art without changing any terrain or door scripts.
const townArt={}
for(const gid of [779,780,781,782,783,784,785,786,787,793,799,805,807,825,826,830,832,838,839,845]){
 const offset=at('tiles')+32*(gid-1)
 townArt[gid]=cart.subarray(offset,offset+32).toString('base64')
}
townArt.player=cart.subarray(at('worldPlayerSprites')+4,at('worldPlayerSprites')+68).toString('base64')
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
// One row per consumable. Icons are 16x16, MSB at the left edge.
const art={
 tonic:[0,0x07e0,0x05a0,0x0ff0,0x0810,0x0420,0x0810,0x13c8,0x27e4,0x6ff6,0x4e72,0x5c3a,0x2e74,0x17e8,0x0810,0x07e0],
 salve:[0,0,0,0x1ff8,0x6006,0x5ffa,0x7ffe,0x5556,0x7ffe,0x2004,0x2184,0x27e4,0x2184,0x2004,0x1ff8,0],
 elixir:[0,0x03c0,0x0240,0x07e0,0x0240,0x0240,0x1240,0x2424,0x0810,0x13c8,0x2424,0x4fb2,0x5dfa,0x7ffe,0x4002,0x3ffc],
 remedy:[0,0x07e0,0x05a0,0x07e0,0x0240,0x0ff0,0x1008,0x17e8,0x17e8,0x1188,0x17e8,0x1188,0x1008,0x17e8,0x1008,0x0ff0],
 herb:[0,0x000c,0x003e,0x007e,0x08ee,0x1cda,0x1cb4,0x1d68,0x0dc0,0x0b3c,0x0678,0x05f0,0x0bc0,0x1c00,0x3000,0],
 nectar:[0,0x0080,0x01c0,0x0240,0x0420,0x0420,0x0810,0x0910,0x1288,0x1508,0x2bf4,0x2ff4,0x27f4,0x13e8,0x0810,0x07e0],
 essence:[0,0x0180,0x43c0,0x27e4,0x0180,0x03c0,0x07e0,0x0810,0x13c8,0x26e4,0x2db4,0x2ff4,0x2424,0x13c8,0x0810,0x07e0],
 crystal:[0,0x0180,0x03c0,0x07e0,0x0db0,0x1998,0x37ec,0x366c,0x366c,0x366c,0x366c,0x1db8,0x0bd0,0x05a0,0x0240,0x0180]
}
const strings=read('data/text/strings.txt','utf8')
const supplyNotes=notes('consumable')
const supplies=read('data/consumables.csv','utf8').trim().split(/\r?\n/).slice(2).map(row=>{
 const [id,kind,arg]=row.split(',')
 const key=strings.match(new RegExp('consumable'+id+'\\s*=\\s*"([^"]+)"'))[1]
 const icon=art[key]
 if(icon?.length!==16)throw Error('Missing bag art for '+key)
 // Round outside corners on the large portrait, retaining the exact 16px thumbnail.
 const dot=(x,y)=>x>=0&&x<16&&!!(icon[y]&(0x8000>>x))
 const pic=picture((x,y)=>{
  const u=Math.floor(x/3),v=Math.floor(y/3),dx=x%3-1,dy=y%3-1
  if(dx&&dy){
   const a=dot(u+dx,v),b=dot(u,v+dy)
   if(a===b&&a!==dot(u-dx,v)&&b!==dot(u,v-dy))return a
  }
  return dot(u,v)
 })
 const entry=supplyNotes[id]
 if(entry?.name.toLowerCase()!==key||!entry.note)throw Error('Missing bag note for '+key)
 return {name:entry.name,note:entry.note,kind,arg:Number(arg),pic}
})
const out='docs/compendium-mock.html', base=read(out,'utf8')
const html=base.replace(/<script id="cart" type="application\/json">.*?<\/script>/,()=>'<script id="cart" type="application/json">'+JSON.stringify({font,creatures,lures,atlas,townArt,supplies})+'</script>')
if(process.argv.includes('--check')){if(base!==html)throw Error('Refresh '+out)}
else writeFileSync(out,html)
