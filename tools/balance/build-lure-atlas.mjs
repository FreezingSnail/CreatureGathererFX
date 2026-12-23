import {lureMap} from './lure-map.mjs'
import {readFileSync,writeFileSync} from 'node:fs'
import {lurePlan} from './lure-plan.mjs'
import {readLureIcons} from './lure-icons.mjs'

const plan=lurePlan()
const name=id=>plan.names[id].replace(/^./,c=>c.toUpperCase())
const template=readFileSync(new URL('lure-atlas.html',import.meta.url),'utf8')
const atlas={...plan,icons:readLureIcons()}
const data=JSON.stringify(atlas).replaceAll('<','\\u003c')
const routes=plan.routes.map(({region,lure,ids,draw})=>{
  const before=plan.stations[region][plan.lures.indexOf(lure)]
  const changes=before?.flatMap((id,i)=>id===ids[i]?[]:[name(id)+' → '+name(ids[i])])
  return [plan.regions[region],lure,ids.map(name).join(', '),
    draw?name(draw.id)+' → '+draw.lure:'—',before ? changes.join(', ') || '—' : 'New visit'].join(' | ')
})
const files={
  'lure-map.svg':lureMap(atlas),
  'lure-atlas.html':template.replace('__DATA__',()=>data),
  'lure-routes.md':[
    '# Proposed lure routes','',
    '[Full route map](lure-map.svg) · [Interactive atlas](lure-atlas.html) · [Design notes](game-design-spec/04-lures.md)','',
    'Each visit costs one lure on confirmation. Keep one visitor or release the listed visitor for a guaranteed lure. A release works only on its listed visit. The last column shows changes from the packed station tables.','',
    'Station | Lure | Keep one | Draw | Changes',
    '--- | --- | --- | --- | ---',...routes,'',
    'Generated with `node tools/balance/build-lure-atlas.mjs`.',''
  ].join('\n')
}
for(const [name,text] of Object.entries(files)){
  const path='docs/'+name
  if(process.argv.includes('--check')){
    if(readFileSync(path,'utf8')!==text)throw Error('Stale '+path)
  }else writeFileSync(path,text)
}
