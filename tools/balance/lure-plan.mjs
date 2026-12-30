// Design-only overlay. Numbers are zero-based species IDs in the packed cart.
import {readLureSources} from './lure-sources.mjs'

export const regions=['Trail','Shellstone','Huskfield','Dewcap','Market','Crystal','Grotto']
// Box labels refer to their physical map. Wild pools use the larger regions above.
export const boxAreas=['Meadow','Orchard','River Forks','High Woods','Moss Hollow','B1 Cuttings','Grotto']
export const lures=['Spirit','Water','Wind','Earth','Amber','Pearl','Honeycomb',
  'Spore','Static','Prism','Ancient','Elder','Moonlight','Abyss']

// Vacate exactly the nine final visitor slots, keeping all ordinary trios distinct.
const replacements=new Map([[66,32],[65,33],[117,55],[95,24],[112,48],
  [103,58],[107,59],[80,31],[29,35]])

// Each row describes a station visit. Only that visitor on that visit can
// be released for the indicated lure. Other visitors can only be kept.
const firstDraws=[
  [1,'Spirit',86,'Pearl'],[0,'Wind',13,'Amber'],
  [3,'Earth',60,'Spore'],[4,'Water',11,'Static']
]
const visits=[
  [5,'Pearl',[52,49,108],52,'Prism'],
  [3,'Prism',[61,36,38],61,'Elder'],
  [2,'Amber',[64,32,39],64,'Honeycomb'],
  [2,'Spore',[34,39,25],34,'Honeycomb'],
  [3,'Honeycomb',[36,68,75],36,'Moonlight'],
  [6,'Static',[63,105,59],63,'Ancient'],
  [1,'Ancient',[45,89,43],45,'Abyss'],
  [3,'Elder',[29,107,80]],
  [2,'Moonlight',[66,65,117]],
  [6,'Abyss',[95,112,103]]
]

export function lurePlan(){
  const data=readLureSources()
  const routes=[]
  function add(region,lure,ids,id,next){
    routes.push({region,lure,ids,draw:next?{id,lure:next}:null})
  }
  data.stations.forEach((groups,i)=>groups.forEach((ids,t)=>{
    const branch=firstDraws.find(([r,l])=>r===i && l===lures[t])
    add(i,lures[t],ids.map(id=>replacements.get(id)??id),branch?.[2],branch?.[3])
  }))
  for(const row of visits)add(...row)
  return {...data,regions,lures,routes,secrets:visits.slice(-3).flatMap(row=>row[2]).filter(id=>!Object.values(data.edges).some(e=>e.to===id))}
}
