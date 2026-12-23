// Run with node tools/balance/progression.mjs > build/studies/progression.md
import { readFileSync, writeFileSync } from 'node:fs'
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
const proposed=[4,7,9,12,14,16,19]
const level=xp=>Math.min(24,Math.floor(Math.cbrt(xp)))
const wild=(base,party)=>{
  const [lo,hi]=bands[base]
  const average=Math.floor(party.reduce((sum,xp)=>sum+level(xp),0)/party.length)
  return Math.min(hi,Math.max(lo,average))
}
const trials=10000
function simulate({candidate=false,extra=0,skip=0,rotate=false,fixed=false,multiplier=1}={}){
  let seed=128
  const random=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/2**32)
  const stats=journey.map(()=>({lead:[],back:[]}))
  for(let trial=0;trial<trials;trial++){
    let party=Array(3).fill((candidate?5:3)**3)
    for(const [i,{boss,rolls}] of journey.entries()){
      if(rotate && i>0) party[2]=bands[boss.base][0]**3
      function win(base){
        const foe=wild(base,party)
        const gain=8*foe*multiplier
        party=party.map(xp=>Math.min(24**3,xp+gain))
      }
      for(const base of rolls) if(random()<0.1*(1-skip)) win(base)
      for(let k=0;k<extra;k++) win(boss.base)
      stats[i].lead.push(level(party[0]))
      stats[i].back.push(level(party[2]))
      if(candidate && i<6){
        const next=proposed[i+1]
        // Fixed awards preserve any XP earned by exploring, including for late recruits.
        const bonus=(next+1)**3-(proposed[i]+1)**3
        party=party.map(xp=>fixed ? Math.min(24**3,xp+bonus)
          : Math.min(24**3,Math.max((next+1)**3,xp+8*proposed[i])))
      }
    }
  }
  return stats.map(({lead,back},i)=>{
    lead.sort((a,b)=>a-b)
    back.sort((a,b)=>a-b)
    const target=candidate?proposed[i]:journey[i].boss.peak
    return {median:lead[5000],low:lead[1000],high:lead[9000],back:back[5000],
      ahead:Math.round(100*lead.filter(l=>l>target && l<=target+2).length/trials)}
  })
}

const baseline=simulate()
const boosted=simulate({multiplier:4})
const explore=simulate({extra:5})
const candidate=simulate({candidate:true})
const skip=simulate({candidate:true,skip:0.5})
const collect=simulate({candidate:true,extra:5})
const fixed=simulate({candidate:true,fixed:true})
const fixedExtra=simulate({candidate:true,fixed:true,extra:5})
const rotate=simulate({candidate:true,rotate:true})
assert.equal(fights.length,97)
assert.ok(tiles.has(map.tiles[73][118]&1023))
assert.equal(level(13824),24)
const html=process.argv.indexOf('--html')
const xpStudy=process.argv.includes('--xp-study')
const print=html<0 && !xpStudy ? console.log : ()=>{}
function table(columns,items){
  const row=values=>print('| '+values.join(' | ')+' |')
  print('')
  row(columns)
  row(columns.map(()=>'---'))
  items.forEach(row)
  print('')
}
print('# Historical flat XP study\n')
print('Median levels before each captain over 10,000 seeded runs per scenario. The route follows the Fossil journey fixture, including Bell, Heartseed and Orrery. It skips optional gate checks, retries and backtracking. Tiles use the authored TSX encounter property, base table and 10% independent step rolls. These are modeled opportunities, not measured player behavior.')
print('\nAssume every rolled wild battle ends in a win with all three equal-level members alive, plus successful captain clears even when underleveled. A solo lead gets the same XP. No XP for ordinary trainers. Baseline starter level 3, cubic thresholds, cap 24, and 8 × foe level per win. Wild levels use the floored occupied party mean clamped to the local range. Extra wins take place in the captain’s mainland band.')
table(['Captain','Wild band','Roll tiles','Expected fights','Boss','Lead','Lead with 5 extra wins per leg','Lead with 4× XP'],journey.map(({boss,rolls},i)=>[
  boss.name,bands[boss.base].join('–'),rolls.length,(rolls.length/10).toFixed(1),boss.peak,baseline[i].median,explore[i].median,boosted[i].median]))
print('## Trial with one-time captain XP\n')
print('Start at level 5. Use the historical flat wild award. On each first captain victory, give each living party member 8 × captain level XP and raise their cumulative XP to at least the next target cubed. Targets are one level above the next proposed captain. This guarantees the lead for survivors by design. It concentrates growth at checkpoints and can make wild XP feel redundant. No game changes.')
print('\nThe range shows the 10th–90th percentiles. Skip removes half the wild wins at random. Collector adds five wins per leg. Reserve replaces slot three at the start of every new leg with a creature at the local wild minimum, a stress test rather than an offer prediction.')
table(['Captain','Trial boss','Lead','Range','Skip','Collector','Reserve','XP floor after clear (level)'],journey.map(({boss},i)=>[
  boss.name,proposed[i],candidate[i].median,candidate[i].low+'–'+candidate[i].high,skip[i].median,collect[i].median,rotate[i].back,i<6?proposed[i+1]+1:'22 (suggested)']))
print('## Fixed first-clear rewards instead of a floor\n')
print('Each reward covers the difference between consecutive target XP totals. This preserves all exploration XP. The last reward is a suggested bridge to island entry. Percentages count arrivals one or two levels above the trial captain.')
table(['Captain','XP after win','Lead','In target','Collector','Collector in target'],journey.map(({boss},i)=>[
  boss.name,((proposed[i+1]??21)+1)**3-(proposed[i]+1)**3,fixed[i].median,fixed[i].ahead+'%',fixedExtra[i].median,fixedExtra[i].ahead+'%']))
print('## Map trainer audit\n')
print('Every map train command is grouped by the encounter table at its coordinates. Compare the strongest slot with the proposed regional entry level. This is a snapshot, not a claim that every trainer is fought on the route. Island entry at 22 is hypothetical. A level 24 opponent can only be matched at the cap.')
function region({base,id}){
  if(id>=85 && id<=118) return 7
  if(base<35) return base/5
  if(base<=37) return 1
  if(base>=39 && base<=41) return 3
  if(base>=43 && base<=45) return 6
  throw Error('Unassigned trainer '+id)
}
const target=[...proposed.map(l=>l+1),22]
table(['Area','Trainer','Tile','Local wild','Peak today','Trial peak','Entry lead minus trial peak'],fights.sort((a,b)=>region(a)-region(b)||a.id-b.id).map(f=>{
  const i=region(f)
  const peak=f.id<=30?proposed[i]:f.peak
  return [journey[i]?.boss.name.split(' ')[0]??'Islands',f.name,f.x+','+f.y,bands[f.base].join('–'),f.peak,peak,target[i]-peak]
}))

// node tools/balance/progression.mjs --html build/studies/progression.html
if (html >= 0 || xpStudy) {
  const {readRecruits}=await import('./recruits.mjs')
  const data = {
    recruits:readRecruits(),
    trials, proposed, bands, journey: journey.map((j,i)=>({...j,boss:{...j.boss,region:i}})),
    scenarios: {baseline, explore, boosted, candidate, skip, collect, rotate, fixed, fixedExtra},
    fights: fights.map(f=>({...f,region:region(f)})),
    grid: map.tiles,
    grass: [...tiles],
    atlas: readFileSync(new URL('../../images/tiles.png',import.meta.url)).toString('base64')
  }
  if (xpStudy) {
    const {report}=await import('./xp-study.mjs')
    report(data,rows('tables'))
  }
  if (html >= 0) {
    const template=read('tools/balance/progression.html').replace('/*COLLECTION*/',()=>read('tools/balance/collection.mjs').replace(/^export /gm,''))
    writeFileSync(process.argv[html+1],template.replace('/*STUDY*/',()=>JSON.stringify(data).replaceAll('<','\\u003c')))
  }
}
