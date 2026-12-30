// Same packed sources as tools/tests/open-bay-roster_test.mjs.
import {readFileSync} from 'node:fs'
import assert from 'node:assert/strict'

// Read the exact on-face grant from the same slot the player approaches.
// A sighting on an opponent team does not count as a source.
export function beaconGrant(cart,addr){
  return companionGrant(cart,addr,27,77,91,'flag_zz_beacon','flag_zz_buoy','Beacon')
}

export function ciderGrant(cart,addr){
  return companionGrant(cart,addr,22,53,67,'flag_zzz_cider_caramel','flag_zzz_cider_sugar','Caramel')
}

export function moonGrant(cart,addr){
  return companionGrant(cart,addr,152,142,104,'flag_zzzz_moon_dawn','flag_zzzz_moon_lily','Dawn')
}

export function echoGrant(cart,addr){
  return companionGrant(cart,addr,149,165,116,'flag_zzzzz_voice_chime','flag_zzzzz_voice_song','Chime')
}

const flags=Object.fromEntries([...readFileSync(new URL('../../fxdata/generated/flags.hpp',import.meta.url),'utf8')
  .matchAll(/uint16_t (flag_\w+) = (\d+);/g)].map(([,key,value])=>[key,Number(value)]))
function flag(key){
  assert.ok(flags[key]>=0&&flags[key]<240,key)
  return [flags[key]>>3,1<<(flags[key]&7)]
}

function companionGrant(cart,addr,x0,y0,id,required,claimed,label){
  const slot=addr.scripts+((y0>>2)*32+(x0>>3))*128
  const end=slot+128
  assert.ok(end<=cart.length)
  for(let at=slot;at+4<=end&&cart[at];at+=4+cart[at+3]){
    const [tag,x,y,length]=cart.subarray(at,at+4)
    assert.ok(at+4+length<=end)
    if(tag!==2||x!==x0||y!==y0)continue
    const body=cart.subarray(at+4,at+4+length)
    // Skip optional hints and require both stops before the grant.
    let start=0
    if(body[0]===2){
      const discovery=Object.keys(flags).find(key=>key.startsWith('flag_quest_start_') &&
        flag(key)[0]===body[1] && flag(key)[1]===body[2])
      assert.ok(discovery,label+' discovery flag')
      start=3
    }
    for(const guard of [[14,...flag(claimed)],[15,...flag(required)]]){
      if(body[start+4]===1)start+=4+body[start+3]
      assert.deepEqual([...body.subarray(start,start+5)],[...guard,1,4],label+' grant guard')
      start+=5
    }
    assert.deepEqual([...body.subarray(start,start+7)],[32,id,16,3,2,...flag(claimed)],label+' grant and claim')
    return {id:body[start+1],offset:at+4+start}
  }
  assert.fail('missing '+label+' grant')
}

export function readRecruits(){
  const read=path=>readFileSync(new URL('../../'+path,import.meta.url))
  const cart=read('dist/fxdata-data.bin')
  const addr=Object.fromEntries(Array.from(read('src/fxdata.h').toString().matchAll(
    /constexpr uint24_t (\w+)\s*= (0x[\da-f]+);/gi
  ),([,name,value])=>[name,Number(value)]))
  const level=cart[addr.offerLevel]
  const starter=[...cart.subarray(addr.offerSpecies,addr.offerSpecies+3)]
  // The trainer editor stores stable keys. Show the names printed on the device.
  const names=[]
  for (const [,id,label] of read('data/text/strings.txt').toString().matchAll(/^\s*creature(\d+)\s*=\s*"([^"]+)"/gm))
    names[Number(id)]=label
  assert.equal(names.filter(Boolean).length,128,'all Compendium display names')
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
  const fields=[1,1,6,6,0,1,2,4,4,5,1].flatMap((region,site)=>{
    const kind=cart[addr.fieldSourceDefs+site*4]?'Fossil':'Fishing'
    const base=addr.fieldChoices+16*site
    return [0,1].flatMap(i=>{
      const bait=cart[base+i]
      if(bait===255)return []
      const p=base+2+i*7
      const [count,lo,hi]=cart.subarray(p+4,p+7)
      assert.ok(count>0&&count<=4&&lo<=hi)
      const ids=[...cart.subarray(p,p+count)]
      for(const id of ids)offers[region].push({id,lo,hi,source:kind})
      return [{region,site,kind,bait,ids,lo,hi}]
    })
  })
  const ids=new Set(offers.flat().map(o=>o.id))
  assert.equal(ids.size,99,'Regenerate the cart and review the recruit tables')
  for(const id of ids)if(edges[id])ids.add(edges[id].to)
  const companions=[beaconGrant(cart,addr).id,ciderGrant(cart,addr).id,moonGrant(cart,addr).id,echoGrant(cart,addr).id]
  assert.equal(ids.size,124)
  for(const id of companions){
    assert.ok(!ids.has(id),'companion leaked into renewable sources')
    ids.add(id)
  }
  assert.equal(ids.size,128)
  return {offers,fields,starter,level,edges,names,companions}
}
