// Pure simulation shared by the offline atlas and Node tests. No game writes.
export const profiles = [
  // Cumulative recruits including the starter, then extra wild wins per leg.
  {name:'Speedrunner', counts:[1,2,3,3,3,3,3], wins:[0,3], policy:'core'},
  {name:'Casual', counts:[3,3,3,3,3,3,3], wins:[5,10], policy:'core'},
  {name:'Explorer', counts:[3,4,4,5,5,6,6], wins:[10,20], policy:'rotate'},
  {name:'Collector', counts:[3,5,6,8,9,11,12], wins:[20,35], policy:'evolve'},
  {name:'Completionist', counts:[5,9,13,17,21,25,30], wins:[35,50], policy:'evolve'}
]

// Match firmware. Use actual foe level for payout. The campaign reference
// stops deeper floors from postponing the taper. After Fossil use 24.
export function scaledXP(foe, member, mainland=24) {
  const gap=member-Math.min(foe,mainland)
  if(member>=24 || gap>=6)return 0
  const base=2*foe*(foe+8)
  const adjusted=base >> Math.max(0,gap-3)
  return Math.min(adjusted,3*member*(member+1)+1)
}

export const rewards={
  flat:f=>8*f,
  double:f=>16*f,
  quadratic:f=>f*f,
  relative:(f,l)=>Math.floor(8*f*(l-f>=6?.1:l-f>=4?.25:l-f>=2?.5:f-l>=5?1.5:f-l>=2?1.25:1)),
  uncapped:(f,l)=>scaledXP(f,l),
  scaled:scaledXP
}

export function collectionStudy(data, options, runs=500) {
  const {journey,bands,recruits}=data
  const {offers,starter,level,edges}=recruits
  const {counts,wins,policy,ko=0.1,trainerRate=0}=options
  const totals=journey.map(()=>[])
  const reward=options.reward??scaledXP
  const sample=[]
  const thresholds=Array.from({length:25},(_,i)=>i**3)
  // Mix sequential run IDs before the first draw, especially starter and first-leg effort.
  const rng=seed=>{
    seed=Math.imul(seed^(seed>>>16),0x7feb352d)
    seed=Math.imul(seed^(seed>>>15),0x846ca68b)
    seed^=seed>>>16
    return ()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296)
  }
  const strongest=(a,b)=>b.xp-a.xp||a.slot-b.slot
  const weakest=(a,b)=>a.xp-b.xp||a.last-b.last
  function training(a,b) {
    if(policy==='core')return a.slot-b.slot
    if(policy==='anchor' && (a.slot===0 || b.slot===0))return a.slot-b.slot
    if(policy==='evolve' || policy==='anchor'){
      const ea=edges[a.id],eb=edges[b.id]
      if(ea && eb)return (thresholds[ea.level]-a.xp)-(thresholds[eb.level]-b.xp)||weakest(a,b)
      if(ea || eb)return ea?-1:1
    }
    return weakest(a,b)
  }
  for(let index=0;index<runs;index++){
    const run=index+(options.offset??0)
    // Separate streams keep route, recruitment and KO rolls comparable across XP settings.
    const route=rng(run+128),pick=rng(run+9001),risk=rng(run+12001),effort=rng(run+70001)
    const roster=[],seen=new Set()
    let active=[],regionCap,battle=0,evolutions=0,misses=0
    function add(id,lv,source,leg){
      roster.push({slot:roster.length,id,original:id,source,leg,start:lv,lv,xp:thresholds[lv],last:0,paid:0,missed:0})
      seen.add(id)
    }
    add(starter[Math.floor(pick()*starter.length)],level,'Starter',0)
    const mean=()=>Math.floor(active.reduce((n,m)=>n+m.lv,0)/active.length)
    function award(member,gain){
      if(!gain)return
      member.xp=Math.min(13824,member.xp+gain)
      member.paid++
      while(member.lv<24 && member.xp>=thresholds[member.lv+1])member.lv++
      const edge=edges[member.id]
      if(edge && member.lv>=edge.level){
        member.id=edge.to
        seen.add(member.id)
        evolutions++
      }
    }
    function victory(gain,foe){
      battle++
      // Assume recovery before the next battle. A solo win requires survival.
      const roll=risk(),out=active.length>1 && roll<ko?Math.floor(roll/ko*active.length):-1
      active.forEach((m,k)=>{
        m.last=battle
        if(k===out){misses++;m.missed++}
        else award(m,foe ? reward(foe,m.lv,regionCap) : gain)
      })
    }
    for(const [i,{boss,rolls}] of journey.entries()){
      regionCap=bands[boss.base][1]
      active=roster.slice().sort(strongest).slice(0,3)
      // Sample distinct available offers. Prefer the new region, revisit if needed.
      while(roster.length<counts[i]){
        let pool=offers[i].filter(o=>!seen.has(o.id))
        if(!pool.length)pool=offers.slice(0,i+1).flat().filter(o=>!seen.has(o.id))
        if(!pool.length)break
        const o=pool[Math.floor(pick()*pool.length)]
        add(o.id,Math.max(o.lo,Math.min(o.hi,mean())),o.source,i)
      }
      function wildWin(base){
        active=roster.slice().sort(training).slice(0,3)
        const [lo,hi]=bands[base]
        const foe=Math.max(lo,Math.min(hi,mean()))
        victory(0,foe)
      }
      let natural=0
      for(const base of rolls)if(route()<.1){wildWin(base);natural++}
      const extra=wins[0]+Math.floor(effort()*(wins[1]-wins[0]+1))
      const deep=rolls.reduce((best,b)=>bands[b][1]>bands[best][1]?b:best,boss.base)
      for(let k=0;k<extra;k++)wildWin(k<Math.round(extra*(options.deep??0))?deep:boss.base)
      active=roster.slice().sort(strongest).slice(0,3)
      const lead=active[0].lv
      totals[i].push({lead,weak:active.at(-1).lv,ready:roster.filter(m=>m.lv>boss.peak).length,
        size:roster.length,evolutions,misses,natural,extra,seen:seen.size})
      if(!index)sample.push(roster.map(m=>({...m,active:active.includes(m)})))
      // The reward can only affect later checkpoints. No optional trainers assumed.
      victory(8*trainerRate*boss.peak)
    }
  }
  const results=totals.map((rows,i)=>{
    const quantile=(key,p=.5)=>rows.map(r=>r[key]).sort((a,b)=>a-b)[Math.floor(runs*p)]
    const percent=fn=>Math.round(rows.filter(fn).length*100/runs)
    const boss=journey[i].boss.peak
    return {median:quantile('lead'),low:quantile('lead',.1),high:quantile('lead',.9),
      target:percent(r=>r.weak>boss && r.lead<=boss+2),capped:percent(r=>r.lead===24),
      ahead:percent(r=>r.lead>boss && r.lead<=boss+2),party:percent(r=>r.weak>boss),
      ...Object.fromEntries(['weak','ready','size','evolutions','misses','natural','extra','seen'].map(key=>[key,quantile(key)]))}
  })
  return {results,sample}
}
