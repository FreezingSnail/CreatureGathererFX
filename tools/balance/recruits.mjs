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
  // KEEP uses the final route trios, including substitutions and special lures.
  const sites=Array.from({length:7},()=>new Set())
  for(let route=0;route<38;route++){
    const site=route<28?Math.floor(route/4):cart[addr.lureSites+route-28]
    const base=addr.lureRoutes+5*route
    for(const id of cart.subarray(base,base+3))sites[site].add(id)
  }
  const offers=sites.map(ids=>Array.from(ids,id=>({id,lo:level,hi:level,source:'Station'})))
  // Use the exact list that the picker displays, including its level bounds.
  const fields=[1,1,6,6].map((region,site)=>{
    const kind=cart[addr.fieldSourceDefs+site*4]?'Fossil':'Fishing'
    const base=addr.fieldChoices+33*site
    const [count,lo,hi]=cart.subarray(base+30,base+33)
    assert.ok(count>0&&count<=30&&lo<=hi)
    const ids=[...cart.subarray(base,base+count)]
    for(const id of ids)offers[region].push({id,lo,hi,source:kind})
    return {region,kind,ids,lo,hi}
  })
  const ids=new Set(offers.flat().map(o=>o.id))
  assert.equal(ids.size,100,'Regenerate the cart and review the recruit tables')
  for(const id of ids)if(edges[id])ids.add(edges[id].to)
  assert.equal(ids.size,128)
  return {offers,fields,starter,level,edges,names}
}
