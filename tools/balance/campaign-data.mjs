import {readFileSync} from 'node:fs';
import {roster as readRoster, charts} from './run.mjs';
import {readRecruits} from './recruits.mjs';
import {journey, bands, rows} from './campaign-routes.mjs';

const read = path => readFileSync(new URL('../../' + path, import.meta.url), 'utf8');
function packedBattleData() {
  const header = read('src/fxdata.h');
  const addr = Object.fromEntries([...header.matchAll(/constexpr uint24_t (\w+)\s*= (0x[\da-f]+);/gi)].map(([,key,value]) => [key, Number(value)]));
  const cart = readFileSync(new URL('../../dist/fxdata-data.bin', import.meta.url));
  const persona = ['random', 'reader', 'frequency', 'anti_repeat'];
  const moves = mask => [0,1,2,3,4].filter(i=>mask & (1<<i));
  const learn = {};
  for(let i=0;i<addr.learnLevel-addr.learnSpecies;i++){
    (learn[cart[addr.learnSpecies+i]]??=[]).push([cart[addr.learnLevel+i],cart[addr.learnMask+i]]);
  }
  function trainer(id){
    const offset=cart.readUIntBE(addr.opts+3*id,3);
    const captain=[];
    for(let p=offset;p<offset+9 && cart[p+1] && cart[p]<128;p+=3){
      captain.push({id:cart[p],level:cart[p+1],moves:moves(cart[p+2])});
    }
    return {captain,persona:persona[cart[addr.duelTrainerPersona+id]],readRate:cart[addr.duelTrainerRate+id]};
  }
  function draw(id,region){
    const item=cart[addr.drawPair+2*id], chance=cart[addr.drawPair+2*id+1];
    if(!chance || item===255)return {chance:0};
    const route=region*4+Math.floor(item/3),start=addr.lureRoutes+route*5;
    return {chance,item,route,offers:[...cart.subarray(start,start+3)]
      .map(id=>({id,level:cart[addr.offerLevel]})),drawCursor:cart[start+3],drawReward:cart[start+4]};
  }
  return {trainer,learn,draw};
}

export function campaignData() {
  const roster = readRoster();
  const {offers, starter, level, edges} = readRecruits();
  const tableRows = rows('tables');
  const wildByBase = Object.fromEntries(tableRows.map((row, base) => {
    const counts = new Map();
    for (const id of row.slice(0, 10)) counts.set(id, (counts.get(id) ?? 0) + 1);
    return [base, [...counts].map(([id, weight]) => ({id, weight}))];
  }));
  const {trainer,learn,draw} = packedBattleData();
  const legs = journey.map(({boss, members, rolls}, i) => {
    const base = boss.base;
    return {
      name: boss.name, base, ...trainer(boss.id),
      members: members.map(({id,name}) => {
        const {captain:team,persona,readRate} = trainer(id);
        return {id,name,team,persona,readRate};
      }),
      wild: wildByBase[base],
      offers: offers[i].map(({id, lo}) => ({id, level: lo})),
      natural: rolls.length / 10, mainland: [5, 6, 8, 10, 12, 14, 16][i],
    };
  });
  return {
    roster, rule: charts()[0], legs,
    starter: starter.map(id => ({id, level})),
    edges: Object.fromEntries(Object.entries(edges).map(([id, edge]) => [id, {target: edge.to, level: edge.level}])),
    wildByBase, bands, learn, draw,
  };
}
