import { readFileSync } from 'node:fs'
import assert from 'node:assert/strict'
const read = path => readFileSync(new URL('../../'+path, import.meta.url), 'utf8')
const map = JSON.parse(read('maps/world_map.json'))
const source = read('fxdata/data/encounters.txt')
const rows = name => source.split(name+'[] = {')[1].split('};')[0].trim()
  .split('\n').map(line => line.trim().replace(/,$/, '').split(',').map(Number))
const zones = new Map(rows('zoneDefs').map(([lo,hi,base,,,,,,,offset])=>{
  assert.equal(offset,0)
  return [lo+256*hi,base]
}))
const zone = (x,y) => zones.get((y>>2)*32+(x>>3))
const bands = rows('tables').map(row=>row.slice(-2))
const trainers = read('data/opponents.csv').trim().split('\n').slice(1).map(line=>{
  const [,,,a,b,c,name] = line.split(',')
  const team = [a,b,c].flatMap((lv,j)=>+lv ? [{name:line.split(',')[j],level:+lv}] : [])
  return {name,team,peak:Math.max(a,b,c)}
})
const fights = map.scripts.flatMap(({x,y,script})=>Array.from(script.matchAll(/\btrain (\d+)/g), ([,id])=>{
  assert.ok(bands[zone(x,y)])
  return {id:+id,x,y,base:zone(x,y),...trainers[id]}
}))
const tiles = new Set(Array.from(read('maps/tiles.tsx').matchAll(/<tile id="(\d+)">([^]*?)<\/tile>/g))
  .filter(([,id,s])=>s.includes('name="encounter" type="bool" value="true"')).map(([,id])=>+id+1))
const routes = read('tst/fxdatatest/fossil_journey_test.hpp')+read('tst/fxdatatest/journey_routes.hpp')
// Join fixture walks at ferry landings. Skip optional locked-gate checks and test-only detours.
const legs = [
  [[78,74],'R_TRAIL'],
  [[38,74],'R_BAY_NEAR','BELL_WALK'],
  [[36,79],'R_BAY_OUT',[28,34],'R_HUSK_FORKS','R_FORKS_BOSS26'],
  [[33,26],'R_BOSS26_FORKS',[65,30],'R_DEW_WOODS','R_WOODS_BOSS','HEARTSEED_WALK'],
  [[69,30],'R_BOSS_WOODS',[113,28],'R_A5_MOSS','R_MOSS_BOSS'],
  [[117,30],'R_BOSS_MOSS',[150,41],'R_A6_ENTRY_T29'],
  [[139,50],'R_C_BOSS_TUNNEL','R_C_TUNNEL_CROSS',[134,80],'R_A7_REST','PLOT','R_A7_FISH','R_A7_FOSSIL','R_A7_BOSS','ORRERY_WALK']
]
function trace(leg,i){
  let x,y,steps=0
  const rolls=[], paths=[]
  for(const part of leg){
    if(Array.isArray(part)){[x,y]=part;paths.push([[x,y]]);continue}
    const body=part==='PLOT'?'L(1)':routes.split(' '+part+'[] PROGMEM = {')[1].split('};')[0]
    const moves=body.replace(/mv\(Direction::([A-Z])[A-Z]+, /g,'$1(')
    for(const [,dir,n,portalY] of moves.matchAll(/(PORTAL|[UDLR])\((\d+)(?:, (\d+))?\)/g)){
      if(dir==='PORTAL'){x=+n;y=+portalY;paths.push([[x,y]]);continue}
      for(let k=0;k<n;k++){
        x+=(dir==='R')-(dir==='L')
        y+=(dir==='D')-(dir==='U')
        paths.at(-1).push([x,y])
        steps++
        if(tiles.has(map.tiles[y][x]&1023) && bands[zone(x,y)]) rolls.push(zone(x,y))
      }
    }
  }
  const boss=fights.find(f=>f.id===24+i)
  assert.equal(Math.abs(x-boss.x)+Math.abs(y-boss.y),1,JSON.stringify({i,x,y}))
  return {boss,steps,rolls,paths}
}
const journey=legs.map(trace)
export {journey,bands,fights,tiles,map,rows}
