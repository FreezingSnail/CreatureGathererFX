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
// biug.8 cutover: fights resolve from the map-native trainer records
// (dense row = sorted-key index, the packed save-bit row).
const denseRow = new Map([...map.trainers.map(t=>t.key)].sort().map((key,i)=>[key,i]))
const fights = map.trainers.map(t=>{
  assert.ok(bands[zone(t.x,t.y)])
  const battle = t.stages.find(s=>s.battle && s.key!=='rematch').battle
  const team = battle.team.map(m=>({name:m.creature,level:m.level}))
  return {id:denseRow.get(t.key),key:t.key,x:t.x,y:t.y,base:zone(t.x,t.y),name:t.name,team,peak:Math.max(...team.map(m=>m.level))}
})
const tiles = new Set(Array.from(read('maps/tiles.tsx').matchAll(/<tile id="(\d+)">([^]*?)<\/tile>/g))
  .filter(([,id,s])=>s.includes('name="encounter" type="bool" value="true"')).map(([,id])=>+id+1))
const routes = read('tst/fxdatatest/fossil_journey_test.hpp')+read('tst/fxdatatest/journey_routes.hpp')
// Join fixture walks at ferry landings. Skip optional locked-gate checks and test-only detours.
const legs = [
  [[78,74],'R_TRAIL'],
  [[38,74],'R_BAY_NEAR','BELL_WALK'],
  [[36,81],'R_BAY_OUT',[28,34],'R_HUSK_FORKS','R_FORKS_BOSS26'],
  [[32,26],'R_BOSS26_FORKS',[65,30],'R_DEW_WOODS','R_WOODS_BOSS','HEARTSEED_WALK'],
  [[69,30],'R_BOSS_WOODS',[113,28],'R_A5_MOSS','R_MOSS_BOSS'],
  [[220,109],'R_BOSS_MOSS',[150,41],'R_A6_ENTRY_T29'],
  [[235,151],'R_C_BOSS_TUNNEL','R_C_TUNNEL_CROSS',[134,80],'R_A7_REST','PLOT','R_A7_FISH','R_A7_FOSSIL','R_A7_BOSS','ORRERY_WALK']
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
  const boss=fights.find(f=>f.key===['trail','shellstone','huskfield','dewcap','market','crystal','grotto'][i])
  const lobby=[20+16*i,10], landing=[boss.x,boss.y+(i<4?6:10)]
  for (const [[u,v],[tx,ty]] of [[[x,y],lobby],[lobby,landing]]) {
    const door=map.scripts.find(s=>s.x===u && s.y===v-1 && s.script.startsWith('on face;'))
    assert.ok(door?.script.includes(`warp ${tx} ${ty};`),boss.name+' door at '+[u,v-1])
  }
  // The balance route follows the journey fixture. Keep trial waypoints
  // separate so an unmodeled puzzle walk never contributes encounter rolls.
  paths.push([lobby],[landing],[[boss.x,boss.y+1]])
  const members=fights.filter(f=>f.key.startsWith('zz-club-') && f.base===boss.base)
    .sort((a,b)=>a.id-b.id)
  return {boss,members,steps,rolls,paths}
}
const journey=legs.map(trace)
export {journey,bands,fights,tiles,map,rows}
