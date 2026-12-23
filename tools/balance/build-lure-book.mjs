// Refresh only the offline data block in the editable browser mock.
import {readFileSync, writeFileSync} from 'node:fs'
import {lurePlan} from './lure-plan.mjs'

const {regions,lures,names,wild,routes}=lurePlan()
const sources=lures.map((name,i)=>i<4
  ? wild.flatMap((rows,region)=>rows.filter(row=>row.type===i).map(row=>({...row,region})))
  : routes.filter(r=>r.draw?.lure===name).map(r=>({region:r.region,id:r.draw.id,input:r.lure})))
if(sources.some(rows=>!rows.length)) throw Error('Missing lure source')
const portraits=Object.fromEntries(lures.map(name=>{
  const png=readFileSync(`docs/planning/2026-12-23-lure-book/lures/${name}.png`)
  if(png.readUInt32BE(16)!==48||png.readUInt32BE(20)!==48) throw Error('Invalid portrait size: '+name)
  return [name,'data:image/png;base64,'+png.toString('base64')]
}))
const header=readFileSync('src/fxdata.h','utf8')
const address=Number(header.match(/fontTrimmed = (0x[0-9A-Fa-f]+)/)[1])+4
const font=[...readFileSync('dist/fxdata-data.bin').subarray(address,address+75*5)]
const data={regions,lures,names,routes,sources,portraits,font}
const file='docs/lure-book.html'
const original=readFileSync(file,'utf8')
const block=/<script id="cart" type="application\/json">.*?<\/script>/
if(!block.test(original)) throw Error('No cart data block')
const html=original.replace(block,()=>'<script id="cart" type="application/json">'+JSON.stringify(data)+'</script>')
if(process.argv.includes('--check')){
  if(html!==original) throw Error('Run node tools/balance/build-lure-book.mjs')
}else writeFileSync(file,html)
