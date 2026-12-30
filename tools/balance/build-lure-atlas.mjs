import {lureMap} from './lure-map.mjs'
import {readFileSync,writeFileSync} from 'node:fs'
import {lurePlan,boxAreas} from './lure-plan.mjs'
import {readLureIcons} from './lure-icons.mjs'

// The research model still uses type names. Display the exact inventory names
// and portraits in book order, including multi-word names such as Old Seed.
const {lures:types,routes:visits,names,regions,secrets,fields,edges,starter,wild,shop}=lurePlan()
const strings=readFileSync('data/text/strings.txt','utf8')
const lures=types.map((_,i)=>strings.match(new RegExp(`^\\s*lureType${i}\\s*=\\s*"([^"]+)"`,'m'))?.[1])
if(lures.some(n=>!n)||new Set(lures).size!==14)throw Error('Expected 14 distinct lure names')
const display=type=>lures[types.indexOf(type)]
const routes=visits.map(({region,lure,ids,draw})=>({
  region,lure:display(lure),ids,draw:draw&&{id:draw.id,lure:display(draw.lure)}
})).sort((a,b)=>a.region-b.region||lures.indexOf(a.lure)-lures.indexOf(b.lure))
const portraits=lures.map((_,i)=>'data:image/png;base64,'+
  readFileSync('images/lures/'+String(i).padStart(2,'0')+'.png').toString('base64'))
const name=id=>names[id].replace(/^./,c=>c.toUpperCase())
const template=readFileSync(new URL('lure-atlas.html',import.meta.url),'utf8')
const atlas={lures,routes,names,regions,boxAreas,secrets,fields,edges,starter,wild,shop,portraits,icons:readLureIcons()}
const data=JSON.stringify(atlas).replaceAll('<','\\u003c')
const rows=routes.map(({region,lure,ids,draw})=>
  [boxAreas[region],lure,ids.map(name).join(', '),draw?name(draw.id)+' → '+draw.lure:'—'].join(' | '))
const files={
  'lure-map.svg':lureMap({...atlas,regions:boxAreas}),
  'lure-atlas.html':template.replace('__DATA__',()=>data),
  'lure-routes.md':[
    '# Lure routes','',
    '[Full route map](lure-map.svg) · [Interactive atlas](lure-atlas.html) · [Design notes](game-design-spec/04-lures.md)','',
    'All 38 station visits are listed below. Preview for free. Confirm KEEP to recruit one visitor or DRAW to release the named visitor for the next lure. Either choice costs one lure. DRAW works only at the listed station with the listed lure.','',
    'Station | Lure | KEEP one | DRAW (release → reward)',
    '--- | --- | --- | ---',...rows,'',
    'Generated with `node tools/balance/build-lure-atlas.mjs`.',''
  ].join('\n')
}
for(const [name,text] of Object.entries(files)){
  const path='docs/'+name
  if(process.argv.includes('--check')){
    if(readFileSync(path,'utf8')!==text)throw Error('Stale '+path)
  }else writeFileSync(path,text)
}
