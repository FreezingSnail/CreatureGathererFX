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
const rewards=addresses('Rewards')
const shops=addresses('Shops'),arena=addresses('ArenaBouts')
const map=JSON.parse(read('maps/world_map.json'))
const scripts=[...map.npcs,...map.scripts]
const plan=lurePlan()
const lines=(n,fn)=>Array.from({length:n},(_,i)=>fn(i))
const bytes=(at,n)=>[...cart.subarray(at,at+n)]
const sorted=xs=>[...new Set(xs)].sort((a,b)=>a-b)
const common=['Bell','Sponge','Dandelion','Acorn']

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

// The plan uses the old design name Ancient for Tooth.
export const catches=plan.fields.map(({region,kind,ids,bait})=>({
  region,kind,ids,lure:plan.lures[bait<12?Math.floor(bait/3):bait-8]
}))

export function coneletTables(){
  const {draws}=sources()
  const sponge=new Set(draws.filter(r=>r.item===5&&r.id!==40).map(r=>r.id))
  const active=new Set(rows('zoneDefs').map(row=>row[2]))
  return rows('tables').flatMap((row,table)=>{
    const slots=row.slice(0,10)
    const conelet=slots.filter(id=>id===40).length
    return conelet&&active.has(table)?[{table,conelet,others:slots.filter(id=>sponge.has(id)).length}]:[]
  })
}

// Frozen outdoor harvest items from the pre-removal study (bb03c80).
export const formerPlots=[1,4,10,2,7,11,5]

export function access({blocked=null}={}){
  // Exclude finite chests, purchases, the starter and the retired plots.
  const items=sorted(sources().draws.map(r=>r.item))
  const lures=new Set(items.map(i=>plan.lures[Math.floor(i/3)]))
  const species=new Set()
  let size
  do{
    size=lures.size+species.size
    for(const r of plan.routes)if(lures.has(r.lure)){
      for(const id of r.ids)species.add(id)
      if(r.draw&&r.draw.lure!==blocked)lures.add(r.draw.lure)
    }
    for(const r of catches)if(lures.has(r.lure))for(const id of r.ids)species.add(id)
    for(const [id,e] of Object.entries(plan.edges))if(species.has(+id))species.add(e.to)
  }while(size!==species.size+lures.size)
  return {items,fields:catches.filter(r=>lures.has(r.lure)),
    groups:plan.routes.filter(r=>lures.has(r.lure)),species:sorted(species)}
}

export function report(){
  const {draws,plots,shop,prizes,gifts,chests}=sources()
  console.log('ID / item / wild species / active plots / shop price / chests / gifts')
  for(const [type,label] of common.entries()){
    const id=type*3+2
    const count=rows=>rows.filter(r=>r.item===id).length
    console.log(id,label,count(draws),count(plots.filter(r=>r.active)),
      shop.find(r=>r.item===id)?.price??'-',count(chests),count(gifts))
  }
  console.log('First-win coin rewards',prizes,'total',prizes.reduce((a,b)=>a+b,0))
  const {items,fields,groups,species}=access()
  const fish=fields.filter(r=>r.kind==='Fishing')
  console.log('Renewable items',items.join(','),'fishing sites',fish.length,
    'distinct fish',sorted(fish.flatMap(r=>r.ids)).length,'station routes',groups.length,'species',species.length)
  console.log('Conelet encounter tables',coneletTables())
  console.log('Assumes repeated wild GATHER, travel and station access. Fishing and Shellstone digs use Sponge. Grotto digs require Tooth from the Battery exchange.')
}
if(process.argv[1]&&pathToFileURL(process.argv[1]).href===import.meta.url)report()
