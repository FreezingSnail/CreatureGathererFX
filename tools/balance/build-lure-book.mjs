// Refresh only the offline data block in the editable browser mock.
import {readFileSync, writeFileSync} from 'node:fs'
import {lurePlan,boxAreas} from './lure-plan.mjs'
import {habitatCards} from './habitat-cards.mjs'

const {regions,lures:keys,names,wild,routes:planned}=lurePlan()
const lures=[...readFileSync('data/text/strings.txt','utf8').matchAll(/lureType(\d+) = "([^"]+)"/g)]
  .sort((a,b)=>Number(a[1])-Number(b[1])).map(m=>m[2])
if(lures.length!==14)throw Error('Expected 14 named objects')
const header=readFileSync('src/fxdata.h','utf8')
const cart=readFileSync('dist/fxdata-data.bin')
const address=key=>Number(header.match(new RegExp(key+' = (0x[0-9A-Fa-f]+)'))[1])
const routes=planned.map(({lure,region,ids,draw})=>{
  const i=keys.indexOf(lure)
  const index=i<4?region*4+i:24+i
  const start=address('lureRoutes')+index*5
  const expected=[...ids,draw?ids.indexOf(draw.id):255,draw?keys.indexOf(draw.lure)+8:255]
  if(expected.some((v,k)=>v!==cart[start+k])||(i>=4&&cart[address('lureSites')+i-4]!==region))
    throw Error('Packed lure route differs from plan: '+lure)
  return {lure:lures[i],region,ids,index,draw:draw?{id:draw.id,lure:lures[keys.indexOf(draw.lure)]}:null}
}).sort((a,b)=>a.index-b.index)
const sources=lures.map((name,i)=>i<4
  ? wild.flatMap((rows,region)=>rows.filter(row=>row.type===i).map(row=>({...row,region})))
  : routes.filter(r=>r.draw?.lure===name).map(r=>({region:r.region,id:r.draw.id,input:r.lure})))
if(sources.some(rows=>!rows.length)) throw Error('Missing lure source')
// CollectionMenu::drawGuide uses four detail banks, then portrait and row banks.
// Embed only the lure slices so the offline review does not ship the whole cart.
const journal=cart.subarray(address('lurePages'),address('lureItemLabels'))
const species=128, entries=species+lures.length
const rows=(9+4*entries+species+1)*1024
// The directory links both map phases and the two related tabs by station.
const sites=habitatCards({locations:true,lureTabs:true}).slice(species)
for(const [i,places] of sites.entries()){
  const visits=routes.filter(r=>r.lure===lures[i])
  if(places.length!==visits.length||places.some(p=>p.method!=='BOX '+lures[i]))
    throw Error('Missing station for '+lures[i])
}
const slice=(start,length)=>journal.subarray(start,start+length)
const frames=Buffer.concat([
  slice(7*1024,256),slice(860*1024,256),
  ...[0,2].map(bank=>slice(rows+(bank*entries+species)*256,lures.length*256)),
  slice((9+species)*1024,lures.length*1024),
]).toString('base64')
const data={regions,boxAreas,lures,names,routes,sources,frames,sites}
const file='docs/lure-book.html'
const original=readFileSync(file,'utf8')
const block=/<script id="cart" type="application\/json">.*?<\/script>/
if(!block.test(original)) throw Error('No cart data block')
const html=original.replace(block,()=>'<script id="cart" type="application/json">'+JSON.stringify(data)+'</script>')
if(process.argv.includes('--check')){
  if(html!==original) throw Error('Run node tools/balance/build-lure-book.mjs')
}else writeFileSync(file,html)
