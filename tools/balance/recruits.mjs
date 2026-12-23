// Same packed sources as tools/tests/open-bay-roster_test.mjs.
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'

export function readRecruits(){
  const read=path=>readFileSync(new URL('../../'+path,import.meta.url))
  const cart=read('dist/fxdata-data.bin')
  const addr=Object.fromEntries(Array.from(read('src/fxdata.h').toString().matchAll(
    /constexpr uint24_t (\w+)\s*= (0x[\da-f]+);/gi
  ),([,name,value])=>[name,Number(value)]))
  const level=cart[addr.offerLevel]
  const starter=[...cart.subarray(addr.offerSpecies,addr.offerSpecies+3)]
  const names=JSON.parse(read('data/json/creatures.json')).map(c=>c.name)
  const edges={}
  for(let k=0;k<addr.evolutionTarget-addr.evolutionSource;k++){
    edges[cart[addr.evolutionSource+k]]={to:cart[addr.evolutionTarget+k],level:cart[addr.evolutionLevel+k]}
  }
  const offers=Array.from({length:7},(_,i)=>{
    const base=addr.groupSpecies+12*i
    return Array.from(new Set(cart.subarray(base,base+12)),id=>({id,lo:level,hi:level,source:'Station'}))
  })
  // Bay and Grotto each have fishing (renewable tier 2 lure) and fossils.
  for(const [site,region] of [1,1,6,6].entries()){
    const pos=addr.fieldSourceDefs+site*4
    const [kind,first,count]=cart.subarray(pos,pos+3)
    const base=addr.fieldSourceTables+12*(first+count-1)
    const row=cart.subarray(base,base+12)
    for(const id of new Set(row.subarray(0,10))){
      offers[region].push({id,lo:row[10],hi:row[11],source:kind?'Fossil':'Fishing'})
    }
  }
  const ids=new Set(offers.flat().map(o=>o.id))
  assert.equal(ids.size,102,'Regenerate the cart and review the recruit tables')
  for(const id of ids)if(edges[id])ids.add(edges[id].to)
  assert.equal(ids.size,128)
  return {offers,starter,level,edges,names}
}
