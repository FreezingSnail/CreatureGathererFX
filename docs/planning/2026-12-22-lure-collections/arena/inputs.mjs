// Prefer the live planning draft. A clean checkout can rerun the study using
// the pinned roster and the artwork already embedded in the offline arena.
import fs from 'node:fs';
import {fileURLToPath} from 'node:url';
const live=new URL('../round2/roster.csv',import.meta.url);
export const input=fileURLToPath(fs.existsSync(live)?live:new URL('draft.csv',import.meta.url));
export function artwork(){
 const gallery=new URL('../index.html',import.meta.url);
 if(!fs.existsSync(gallery)){
  const html=fs.readFileSync(new URL('index.html',import.meta.url),'utf8');
  const line=html.split('\n').find(line=>line.startsWith('const {pools,rule,order:types,images,rows,endurance}='));
  return JSON.parse(line.slice(line.indexOf('=')+1,-1)).images;
 }
 const images={};
 for(const [,src,id,view] of fs.readFileSync(gallery,'utf8').matchAll(/src="([^"]*\/(\d+)-[^"]+-(front|back)_48x48.png)"/g)){
  const key=Number(id)+1;
  (images[key]??={})[view]='data:image/png;base64,'+fs.readFileSync(new URL(src,gallery)).toString('base64');
 }
 return images;
}

// The experiment starts with the pre-change damage table. The game now
// ships Light chip, so restore only losing attacks for the historical arm.
export function studyRules(game){
 const copy=structuredClone(game);
 for(const hits of Object.values(copy.hits))for(let i=0;i<5;i++)for(let j=0;j<5;j++){
  if(copy.chart[i][j]===0.5)hits[i][j]*=2;
 }
 return copy;
}
