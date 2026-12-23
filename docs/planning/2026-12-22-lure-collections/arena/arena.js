// Research adapter. Uses the same attack, switch, damage and KO helpers as the team study.
const curves = {current:1, half:0.5, third:1/3};
function maxHP(creature,level,curve){
  const start=fullHP(creature.seed,Math.min(level,8));
  return start+Math.round((fullHP(creature.seed,level)-start)*curves[curve]);
}

function battle(teams,settings,rule){
  const {levelA,levelB,curve,policy,seed}=settings;
  const rng={value:(seed>>>0)||1};
  const sides=teams.map((team,i)=>{
    const max=team.map(c=>maxHP(c,i?levelB:levelA,curve));
    const health=max.slice();
    // The existing 3-slot AI skips zero-HP bench slots.
    while(health.length<3)health.push(0);
    return {team,max,health,active:0,last:-1,seq:0,used:-1,swaps:0};
  });
  const game={sides,round:0,winner:null};
  function ai(i){
    const me=sides[i],other=sides[1-i],foe=other.team[other.active];
    const move=chooseAttack(me.team[me.active],foe,rule,i?policy:'reader',other.last,rng);
    const target=(i&&settings.swapB===false)?-1:
      switchTarget(me.team,me.health,me.active,foe,rule,other.last,other.seq,me.used);
    return target<0?{move}:{swap:target};
  }
  function resolve(left,right){
    if(game.winner!==null)throw Error('Match already over');
    const actions=[left,right],before=sides.map(s=>s.active);
    for(const [i,a] of actions.entries()){
      const s=sides[i];
      if(a.swap!==undefined){
        if(s.active===a.swap||!s.health[a.swap])throw Error('Invalid switch');
      }else if(!s.team[s.active].moves.includes(a.move))throw Error('Invalid move');
    }
    for(const [i,a] of actions.entries()){
      const s=sides[i];
      if(a.swap!==undefined){
        s.used=sides[1-i].seq;s.active=a.swap;s.swaps++;
      }
    }
    const hits=actions.map((a,i)=>{
      const foe=sides[1-i],target=foe.team[foe.active];
      if(a.swap!==undefined)return 0;
      const s=sides[i];s.last=a.move;s.seq++;
      return actions[1-i].swap!==undefined ? incomingDamage(a.move,target,rule)
        :attackHit(rule,settings.chip,a.move,actions[1-i].move,target.mask,s.team[s.active].mask);
    });
    const events=sides.map((s,i)=>{
      const slot=s.active;
      s.health[slot]=Math.max(0,s.health[slot]-hits[1-i]);
      const ko=!s.health[slot];
      if(ko&&hasLive(s.health)){
        s.active=s.health[before[i]]?before[i]:firstLive(s.health,slot);
      }
      return {slot,ko,hit:hits[1-i],...actions[i]};
    });
    game.round++;
    const a=hasLive(sides[0].health),b=hasLive(sides[1].health);
    game.winner=!a&&!b?-1:!b?0:!a?1:game.round>=MAX_ROUNDS?-2:null;
    return events;
  }
  return Object.assign(game,{ai,resolve});
}
function simulate(teams,settings,rule){
  const game=battle(teams,settings,rule);
  while(game.winner===null)game.resolve(game.ai(0),game.ai(1));
  return game;
}
function randomParty(pool,rand,n=3){
  const party=[];
  while(party.length<n){
    const c=pool[roll(rand,pool.length)];
    if(!party.includes(c))party.push(c);
  }
  return party;
}
function measure(games){
  const sorted=games.map(g=>g.round).sort((a,b)=>a-b);
  const q=p=>sorted[Math.ceil(p*sorted.length)-1];
  const n=games.length;
  return {n,mean:sorted.reduce((a,b)=>a+b,0)/n,median:q(.5),p90:q(.9),
    score:100*games.reduce((s,g)=>s+(g.winner===0?1:g.winner===-1?.5:0),0)/n,
    draws:games.filter(g=>g.winner===-1).length,timeout:games.filter(g=>g.winner===-2).length,
    swaps:games.reduce((s,g)=>s+g.sides[0].swaps+g.sides[1].swaps,0)/n};
}

// Only the losing move's chip changes. Ties, wins and switch-ins are unchanged.
const chipModes={current:'Original · 4',half:'Light · 2',guard:'Guard',zero:'Clean · 0'};
function attackHit(rule,mode,move,reply,targetMask,ownMask){
 const hit=rule.hits[targetMask][move][reply];
 if(rule.chart[move][reply]!==0.5)return hit;
 if(mode==='half')return hit/2;
 if(mode==='zero'||(mode==='guard'&&rule.hits[ownMask][reply][reply]===9))return 0;
 return hit;
}
