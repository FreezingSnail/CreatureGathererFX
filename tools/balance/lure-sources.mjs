import {readFileSync} from 'node:fs';
import {campaignData} from './campaign-data.mjs';
import {readRecruits} from './recruits.mjs';

const read=path=>readFileSync(new URL('../../'+path,import.meta.url));

function namespaceAddresses(name){
  const header=read('src/fxdata.h').toString();
  const body=header.match(new RegExp(`namespace ${name}\\s*\\{([^}]*)\\}`))?.[1];
  if(!body)throw new Error(`Missing ${name} packed namespace`);
  return Object.fromEntries([...body.matchAll(/constexpr uint24_t (\w+)\s*=\s*(0x[\da-f]+);/gi)]
    .map(([,key,value])=>[key,Number(value)]));
}

export function readLureSources(){
  const recruited=readRecruits(),data=campaignData(),cart=read('dist/fxdata-data.bin');
  const rewards=namespaceAddresses('Rewards'),stationsAddr=namespaceAddresses('Stations');
  const fieldAddr=namespaceAddresses('FieldSources'),shopsAddr=namespaceAddresses('Shops');
  const stations=Array.from({length:data.legs.length},(_,region)=>{
    const tripleStart=stationsAddr.groupSpecies+region*12;
    return Array.from({length:4},(_,type)=>[...cart.subarray(tripleStart+type*3,tripleStart+type*3+3)]);
  });
  if(cart[stationsAddr.count]!==stations.length)throw new Error('Packed station count does not match campaign regions');

  const fields=recruited.fields.map(({region,kind,ids,bait,site})=>({region,kind,ids,bait,site}))
  if(cart[fieldAddr.count]!==new Set(fields.map(f=>f.site)).size)throw new Error('Packed field source count changed')

  const wild=data.legs.map((leg,region)=>leg.wild.flatMap(({id})=>{
    const itemId=cart[rewards.drawPair+2*id],chance=cart[rewards.drawPair+2*id+1];
    if(chance===0||itemId===255)return [];
    const packed=data.draw(id,region);
    if(packed.chance!==chance)throw new Error(`Packed wild draw mismatch for region ${region}, species ${id}`);
    const type=Math.floor(itemId/3);
    if(type<0||type>3)throw new Error(`Unsupported lure group ${type} in wild draw for species ${id}`);
    if(itemId!==3*type+2)throw new Error(`Noncanonical wild lure ${itemId} for species ${id}`);
    return [{id,type,chance}];
  }));
  const draws=Array.from({length:recruited.names.length},(_,id)=>{
    const itemId=cart[rewards.drawPair+2*id],chance=cart[rewards.drawPair+2*id+1];
    return chance===0||itemId===255?null:{id,type:Math.floor(itemId/3),chance};
  }).filter(Boolean);

  const shopTypes=new Set();
  const shopCount=cart[shopsAddr.count];
  for(let row=0;row<shopCount;row++){
    const [shopId,kind,itemId]=cart.subarray(shopsAddr.rows+row*4,shopsAddr.rows+row*4+3);
    if(kind===1)shopTypes.add(Math.floor(itemId/3));
  }
  return {companions:recruited.companions,names:recruited.names,starter:recruited.starter,edges:recruited.edges,
    stations,fields,wild,draws,shop:[...shopTypes].sort((a,b)=>a-b)};
}
