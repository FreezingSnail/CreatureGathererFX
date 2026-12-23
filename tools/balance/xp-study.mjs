// Run via progression.mjs --xp-study, using exactly the atlas inputs.
import {collectionStudy,profiles,rewards,scaledXP} from './collection.mjs'
import {charts,roster} from './run.mjs'
import {matchup} from './sweep.mjs'

const mean=values=>values.reduce((sum,v)=>sum+v,0)/values.length
const rate=(results,key)=>Math.round(mean(results.map(r=>r[key])))+'%'
const levels=rs=>rs.map(r=>r.median).join(' / ')
const row=items=>console.log('| '+items.join(' | ')+' |')
function header(...cols){
  console.log()
  row(cols)
  row(cols.map(()=>'---'))
}
function trainingWins(reward,start,target,foe){
  let xp=start**3
  for(let k=0;k<1000;k++){
    if(xp>=target**3)return k
    const gain=reward(foe,Math.floor(Math.cbrt(xp)),16)
    if(!gain)return 'Stops at '+Math.floor(Math.cbrt(xp))
    xp+=gain
  }
  return '>1000'
}

export function report(data,tables){
  const runs=2000
  const simulate=(index,options)=>collectionStudy(data,{...profiles[index],offset:100000,...options},runs).results
  console.log('# Wild XP study\n')
  console.log('The scaled rule uses the existing captains, cubic thresholds, level 24 cap, zero trainer XP and no guaranteed levels. Each eligible survivor earns 2 × foe × (foe + 8), limited to one level’s XP span. For the gap only, use the lower of foe level and the mainland maximum for the current stage. Full through +3, half at +4, quarter at +5, zero at +6 or more. After Fossil use the foe level alone.')
  console.log('\nEach comparison uses '+runs+' fresh seeded runs per profile. Target is every member of the strongest available party exactly one or two levels above the captain. Percentages average across seven checkpoints. Each leg assumes a win on every route encounter plus the profile’s uniformly sampled extra wins. One random member misses XP on 10% of non-solo victories. All losses, travel costs, recovery time and lure availability are omitted.')
  console.log('\n## Formula comparison\n')
  console.log('Flat is the former 8F award, double is 16F, quadratic is F². Relative applies the earlier 10–150% bands to 8F. Uncapped removes only the mainland reference from scaled. Deep training puts all extra wins in the highest wild band crossed on that leg, including dungeons.')
  header('Rule','Casual levels','Casual target','Explorer target','Collector target','Deep casual target','Deep casual cap at Fossil')
  for(const [name,reward] of Object.entries(rewards)){
    const [casual,explore,collect]=[1,2,3].map(i=>simulate(i,{reward}))
    const deep=simulate(1,{reward,deep:1})
    row([name,levels(casual),...[casual,explore,collect,deep].map(r=>rate(r,'target')),deep.at(-1).capped+'%'])
  }
  console.log('\n## Scaled progression\n')
  console.log('Captain levels are '+data.journey.map(j=>j.boss.peak).join(' / ')+'. Party ahead means every captain party member exceeded level 20 at Fossil. Ready counts everyone above 20, including storage. Evolution counts are cumulative medians.')
  header('Profile','Extra wins per leg','Median leads','Target','Fossil weakest','Party ahead','Ready','Evolutions')
  for(const [i,p] of profiles.entries()){
    const rs=simulate(i,{reward:scaledXP}),last=rs.at(-1)
    row([p.name,p.wins.join('–'),levels(rs),rate(rs,'target'),last.weak,last.party+'%',last.ready+'/'+last.size,last.evolutions])
  }
  console.log('\n## Sensitivity\n')
  header('Profile','Change','Median leads','Target','Party ahead at Fossil')
  for(const [i,name,options] of [[1,'No KOs',{ko:0}],[1,'25% KO risk',{ko:.25}],[1,'Five extra wins',{wins:[5,5]}],[1,'Ten extra wins',{wins:[10,10]}],[1,'No deliberate wins',{wins:[0,0]}],[2,'Deep training',{deep:1}],[3,'Deep training',{deep:1}],[3,'Keep starter',{policy:'anchor'}],[3,'First three',{policy:'core'}],[3,'Lowest XP',{policy:'rotate'}]]){
    const rs=simulate(i,{reward:scaledXP,...options})
    row([profiles[i].name,name,levels(rs),rate(rs,'target'),rs.at(-1).party+'%'])
  }
  console.log('\n## Farming check\n')
  console.log('One-on-one tier policy, full HP, all 128 player species at level 20 vs ten slots per regional table, 32 trials per pairing. XP per combat round counts losses and draws as zero XP and ignores travel and menus. The last two columns count surviving wins at a fixed foe level, starting exactly on the indicated level threshold. Fossil reference 16.')
  const pool=roster(),rules=charts()[0]
  header('Band','Foe','Flat XP','Scaled XP','Flat XP/round','Scaled XP/round','Scaled 20→21','Scaled 3→20')
  for(const base of [0,5,10,15,20,25,30,45]){
    const foe=data.bands[base][1]
    let wins=0,rounds=0
    for(const a of pool)for(const id of tables[base].slice(0,10)){
      const b=pool.find(c=>c.book===id+1)
      const result=matchup(a,b,rules,{level:20,opponentLevel:foe,trials:32,seed:127,policy:'tier'})
      wins+=result.wins
      rounds+=result.rounds
    }
    const old=8*foe,gain=scaledXP(foe,20,16)
    row([data.journey.find(j=>j.boss.base===base)?.boss.name.split(' ')[0]??'Deep Fossil',foe,old,gain,(old*wins/rounds).toFixed(1),(gain*wins/rounds).toFixed(1),trainingWins(scaledXP,20,21,foe),trainingWins(scaledXP,3,20,foe)])
  }
  console.log('\n## Late recruit catch-up\n')
  console.log('Two level 20 members and a new level 3 station recruit. All three survive every win and stay together. Foe level is recalculated from the party before each battle within the mainland Fossil range. All members start exactly at their level threshold.')
  header('Rule','Wins to 8','Wins to 16','Wins to 20','Veteran level then')
  for(const name of ['flat','double','scaled']){
    const party=[20**3,20**3,3**3],at=[]
    const [lo,hi]=data.bands[data.journey.at(-1).boss.base]
    for(let n=1;n<=200;n++){
      const levels=party.map(x=>Math.floor(Math.cbrt(x)))
      const f=Math.min(hi,Math.max(lo,Math.floor(mean(levels))))
      for(const [i,l] of levels.entries())party[i]=Math.min(24**3,party[i]+rewards[name](f,l,hi))
      for(const target of [8,16,20])if(party[2]>=target**3)at[target]??=n
      if(at[20])break
    }
    row([name,at[8],at[16],at[20],Math.floor(Math.cbrt(party[0]))])
  }
}
