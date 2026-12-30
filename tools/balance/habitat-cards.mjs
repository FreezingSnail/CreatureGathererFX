// The guide and Compendium preview use the actual cartridge screens. The
// companion file names their targets without adding text or tile lists to FX.
import {readFileSync} from 'node:fs'

const read=path=>readFileSync(new URL('../../'+path,import.meta.url))
const header=read('src/fxdata.h').toString()
const cart=read('dist/fxdata-data.bin')
const at=key=>Number(header.match(new RegExp('\\b'+key+' = (0x[0-9a-f]+)','i'))[1])
const nav=cart.subarray(at('lureNav'),at('atlasIndex'))
const pages=cart.subarray(at('lurePages'),at('lureItemLabels'))

export function seenStrip(){
  const offset=857*1024+128
  return pages.toString('base64',offset,offset+38)
}

export function habitatCards({locations=false,lureTabs=false}={}){
  const regions=JSON.parse(read('data/world-regions.json'))
  const entries=JSON.parse(read('fxdata/generated/habitatSites.json'))
  const visited=new Set()
  if(entries.length!==142)throw Error('Expected 128 creatures and 14 lures')
  // The first phase of each entry lives in the original tab-two bank.
  // All other phases follow the move strips at the next full frame.
  if(nav.length%12||pages.length!==(990+nav.length/6-entries.length)*1024)
    throw Error('Rebuild the illustrated journal and habitat links')
  const cards=entries.map((sites,id)=>{
    let index=id
    const cards=sites.map(({page,method,tiles})=>{
      if(visited.has(index)||index*12+12>nav.length)throw Error('Invalid habitat link at '+index)
      visited.add(index)
      const screen=word=>{
        const offset=1024*nav.readUInt16LE(index*12+word)
        if(offset+1024>pages.length)throw Error('Missing habitat frame at '+index)
        return pages.toString('base64',offset,offset+1024)
      }
      const card={name:regions[page][0],method,frames:[screen(0),screen(2)]}
      if(lureTabs&&id>=128)card.tabs=[screen(8),screen(10)]
      if(locations)Object.assign(card,{page,tiles})
      index=nav.readUInt16LE(index*12+6)
      return card
    })
    if(!cards.length||index!==id)throw Error('Stale habitat directory for entry '+id)
    return cards
  })
  if(visited.size*12!==nav.length)throw Error('Missing habitat sites. Run make gen')
  return cards
}
