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

  const fieldRegions=[1,1,6,6];
  const fields=[];
  const fieldCount=cart[fieldAddr.count];
  if(fieldCount!==fieldRegions.length)throw new Error('Packed field source count changed');
  for(let site=0;site<fieldCount;site++){
    const [kind,first,count]=cart.subarray(fieldAddr.fieldSourceDefs+site*4,fieldAddr.fieldSourceDefs+site*4+3);
    const ids=new Set();
    for(let tier=0;tier<count;tier++){
      const base=fieldAddr.fieldSourceTables+(first+tier)*12;
      for(const id of cart.subarray(base,base+10))ids.add(id);
    }
    fields.push({region:fieldRegions[site],kind:kind===0?'Fishing':'Fossil',ids:[...ids]});
  }

  const wild=data.legs.map((leg,region)=>leg.wild.flatMap(({id})=>{
    const itemId=cart[rewards.drawPair+2*id],chance=cart[rewards.drawPair+2*id+1];
    if(chance===0||itemId===255)return [];
    const packed=data.draw(id,region);
    if(packed.chance!==chance)throw new Error(`Packed wild draw mismatch for region ${region}, species ${id}`);
    const type=Math.floor(itemId/3);
    if(type<0||type>3)throw new Error(`Unsupported lure group ${type} in wild draw for species ${id}`);
    return [{id,type,chance}];
  }));
  const draws=Array.from({length:recruited.names.length},(_,id)=>{
    const itemId=cart[rewards.drawPair+2*id],chance=cart[rewards.drawPair+2*id+1];
    return chance===0||itemId===255?null:{id,type:Math.floor(itemId/3),chance};
  }).filter(Boolean);

  const plots=Array.from({length:data.legs.length},(_,region)=>{
    const itemId=cart[rewards.plotItem+region];
    return itemId===255?null:Math.floor(itemId/3);
  });
  const interiorSource=read('data/areas/interiors.toml').toString();
  const interiorItem=cart[rewards.plotItem+7];
  const plantX=Number(interiorSource.match(/\[area\][^]*?\bplant_x\s*=\s*(\d+)/)?.[1]);
  const plantY=Number(interiorSource.match(/\[area\][^]*?\bplant_y\s*=\s*(\d+)/)?.[1]);
  const extraPlots=interiorItem===255?[]:[{region:'interiors',type:Math.floor(interiorItem/3),location:[plantX,plantY]}];
  const shopTypes=new Set();
  const shopCount=cart[shopsAddr.count];
  for(let row=0;row<shopCount;row++){
    const [shopId,kind,itemId]=cart.subarray(shopsAddr.rows+row*4,shopsAddr.rows+row*4+3);
    if(kind===1)shopTypes.add(Math.floor(itemId/3));
  }
  return {names:recruited.names,starter:recruited.starter,edges:recruited.edges,
    stations,fields,wild,draws,plots,extraPlots,shop:[...shopTypes].sort((a,b)=>a-b)};
}
