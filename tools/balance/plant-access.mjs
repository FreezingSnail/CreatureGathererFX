// Structural access, not elapsed time. Run against a generated campaign cart.
import {readFileSync} from 'node:fs'
import {pathToFileURL} from 'node:url'
import {rows} from './campaign-routes.mjs'
import {lurePlan} from './lure-plan.mjs'

const read=file=>readFileSync(new URL('../../'+file,import.meta.url))
const cart=read('dist/fxdata-data.bin')
const header=read('src/fxdata.h').toString()
function addresses(namespace){
  const body=namespace?header.split('namespace '+namespace+'\n')[1].split('}')[0]:header
  return Object.fromEntries([...body.matchAll(/constexpr uint24_t (\w+)\s*=\s*(0x[\da-f]+);/gi)]
    .map(([,key,value])=>[key,Number(value)]))
}
const {encounter_rows,map_data}=addresses()
const rewards=addresses('Rewards'),fields=addresses('FieldSources')
const shops=addresses('Shops'),arena=addresses('ArenaBouts')
const map=JSON.parse(read('maps/world_map.json'))
const scripts=[...map.npcs,...map.scripts]
const plan=lurePlan()
const lines=(n,fn)=>Array.from({length:n},(_,i)=>fn(i))
const bytes=(at,n)=>[...cart.subarray(at,at+n)]
const sorted=xs=>[...new Set(xs)].sort((a,b)=>a-b)
const name=id=>plan.names[id]+' #'+id

export function walkable(x,y){
  const chunk=(y>>2)*32+(x>>3)
  return Boolean(cart.readUInt16BE(map_data+chunk*64+((y&3)*8+(x&7))*2)&0x0400)
}

export function sources(){
  const wild=new Set()
  for(let chunk=0;chunk<2048;chunk++){
    const pos=encounter_rows+chunk*16
    if(cart[pos+13]!==1)continue
    for(let cell=0;cell<32;cell++){
      if((cart.readUInt16BE(map_data+chunk*64+cell*2)&0x4400)!==0x4400)continue
      for(const id of bytes(pos,10))wild.add(id)
      break
    }
  }
  const draws=[...wild].map(id=>{
    const [item,chance]=bytes(rewards.drawPair+2*id,2)
    return {id,item,chance}
  }).filter(r=>r.chance&&r.item!==255)
  // Unused reward slots must remain disabled in the cart and on the map.
  const plots=lines(8,i=>({
    item:cart[rewards.plotItem+i],count:cart[rewards.plotCount+i],
    active:scripts.some(s=>s.script.includes('plant '+i+';')&&s.script.includes('harvest '+i+';'))
  }))
  const shop=lines(cart[shops.count],i=>bytes(shops.rows+4*i,4))
    .filter(([site,kind])=>kind===1&&scripts.some(s=>s.script.includes('shop '+site+';')))
    .map(([site,,item,price])=>({site,item,price}))
  const prizes=lines(cart[arena.count],i=>cart[arena.rows+4*i+1])
  const gifts=scripts.flatMap(s=>[...s.script.matchAll(/give_lure (\d+);/g)]
    .map(m=>({item:Number(m[1]),x:s.x,y:s.y})))
  const chests=[...read('src/engine/world/TreasureData.hpp').toString()
    .matchAll(/\{(\d+),\s*(\d+),\s*(\d+)\}/g)]
    .map(([,x,y,item])=>({x:+x,y:+y,item:+item})).filter(r=>!(r.item&128))
  return {draws,plots,shop,prizes,gifts,chests}
}

// FieldSource::action uses highest spendable Water item, subtracting a
// reserved unit if one is held at a station. null means no fishing attempt.
export function fishingTier(inventory,held=null){
  for(let item=5;item>=3;item--)
    if((inventory[item]??0)>Number(held===item))return item-3
  return null
}

export const catches=lines(cart[fields.count],site=>{
  const [kind,start,count]=bytes(fields.fieldSourceDefs+4*site,3)
  return lines(count,tier=>({site,tier:kind?null:tier,ids:bytes(fields.fieldSourceTables+12*(start+tier),10)}))
}).flat()

// Trial a single species override without changing the packed reward table.
export function coneletTables(){
  const {draws}=sources()
  const pure=new Set(draws.filter(r=>r.item===5&&r.id!==40).map(r=>r.id))
  const active=new Set(rows('zoneDefs').map(row=>row[2]))
  return rows('tables').flatMap((row,table)=>{
    const slots=row.slice(0,10)
    const fine=slots.filter(id=>id===40).length
    return fine&&active.has(table)?[{table,fine,pure:slots.filter(id=>pure.has(id)).length}]:[]
  })
}

// Frozen outdoor harvest items from the pre-removal study (bb03c80).
export const formerPlots=[1,4,10,2,7,11,5]

export function access({plants=false,proposed=false,pureConelet=false}={}){
  const {draws}=sources()
  // No finite chests, purchases or gifts count as renewable stock.
  const items=sorted([...draws.map(r=>pureConelet&&r.id===40?5:r.item),...(plants?formerPlots:[])])
  const lures=new Set(items.map(i=>plan.lures[Math.floor(i/3)]))
  const groups=proposed?plan.routes:plan.stations.flatMap((rows,region)=>
    rows.map((ids,i)=>({region,lure:plan.lures[i],ids})))
  const fish=catches.filter(r=>r.tier!==null&&items.includes(3+r.tier))
  const fossils=catches.filter(r=>r.tier===null)
  // Only one starter is granted. Prove access even without crediting that gift.
  const species=new Set([...fish.flatMap(r=>r.ids),...fossils.flatMap(r=>r.ids)])
  let size
  do{
    size=lures.size+species.size
    for(const r of groups)if(lures.has(r.lure)){
      for(const id of r.ids)species.add(id)
      if(r.draw)lures.add(r.draw.lure)
    }
    for(const [id,e] of Object.entries(plan.edges))if(species.has(+id))species.add(e.to)
  }while(size!==species.size+lures.size)
  return {items,fish,groups:groups.filter(r=>lures.has(r.lure)),species:sorted(species)}
}

export function report(){
  const {draws,plots,shop,prizes,gifts,chests}=sources()
  console.log('ID / item / wild species / active plots / shop price / chests / gifts')
  for(let i=0;i<12;i++){
    const count=rows=>rows.filter(r=>r.item===i).length
    console.log(i,['Crude','Fine','Pure'][i%3],plan.lures[Math.floor(i/3)],count(draws),
      count(plots.filter(r=>r.active)),shop.find(r=>r.item===i)?.price??'-',count(chests),count(gifts))
  }
  console.log('First-win coin rewards',prizes,'total',prizes.reduce((a,b)=>a+b,0))
  const scenarios=[
    ['historical plots',{plants:true,pureConelet:true}],
    ['no plots with Pure Conelet',{pureConelet:true}],
    ['live Fine Conelet',{}]
  ]
  for(const proposed of [false,true])for(const [label,scenario] of scenarios){
    const {items,fish,groups,species}=access({proposed,...scenario})
    console.log(proposed?'Proposed':'Current',label,
      'renewable items',items.join(','),'fishing rows',fish.length,
      'distinct fish',sorted(fish.flatMap(r=>r.ids)).length,'station routes',groups.length,'species',species.length)
  }
  console.log('Conelet encounter tables',coneletTables())
  for(const fine of catches.filter(r=>r.tier===1)){
    const pure=catches.find(r=>r.site===fine.site&&r.tier===2)
    console.log(fine.site===0?'Shellstone':'Grotto','Fine Water slots absent from local Pure (zero-based)')
    fine.ids.forEach((id,slot)=>{
      if(pure.ids.includes(id))return
      const alternatives=access({plants:false}).groups.filter(g=>g.ids.includes(id))
      console.log(slot,name(id),alternatives.map(g=>plan.regions[g.region]+' '+g.lure).join(', '))
    })
  }
  console.log('Assumes repeatable wild victories or draws, travel and station access. The one-time guide lure funds the starter. Treasure and first-win arena coins are finite. Fishing spends higher Water tiers first. Plot rewards are historical comparison inputs only.')
}
if(process.argv[1]&&pathToFileURL(process.argv[1]).href===import.meta.url)report()
