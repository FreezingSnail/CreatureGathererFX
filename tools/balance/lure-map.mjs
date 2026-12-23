// The poster uses the same station offers and portraits as the inspector.
const glyphs={
  Spirit:'M12 2C13 9 5 7 5 15a7 7 0 0 0 14 0C19 10 16 5 12 2Z M10 16h4',
  Pearl:'M3 14Q12 26 21 14Z M17 10a5 5 0 1 1-10 0a5 5 0 1 1 10 0 M11 8h1',
  Prism:'M12 3L2 20H22Z M12 3l3 17 M3 19l11-5',
  Elder:'M12 22V8 M4 3v7l8 6 8-6V3 M4 8L1 5 M20 8l3-3 M8 4l4 5 4-5',
  Wind:'M2 9h13a3 3 0 1 0-3-3M4 13h15a2 2 0 1 1-2 2M2 17h8a2 2 0 1 1-2 2',
  Amber:'M8 2h8l5 9-6 11H8L3 12Z M8 13l4-6 4 5-5 5',
  Earth:'M3 19l5-12 4 6 4-10 6 16Z M6 13h5 M14 9h4',
  Spore:'M2 13a10 10 0 0 1 20 0Z M10 13l-1 8h6l-1-8 M8 9h1 M14 7h1',
  Honeycomb:'M8 2h8l6 10-6 10H8L2 12Z M10 8h4l2 4-2 4h-4l-2-4Z',
  Moonlight:'M14 2a10 10 0 1 0 8 13A9 9 0 0 1 14 2Z M19 4v6 M16 7h6',
  Water:'M12 2Q4 12 5 16a7 7 0 0 0 14 0Q20 12 12 2Z M9 15l2 3',
  Static:'M14 2L4 14h7l-1 8 10-13h-7Z',
  Ancient:'M12 22A10 10 0 1 1 22 12a7 7 0 1 1-14 0a4 4 0 1 1 8 0h-4 M4 7l5 3 M17 4l-2 4',
  Abyss:'M2 12Q12-3 22 12Q12 27 2 12Z M15 12a3 3 0 1 1-6 0a3 3 0 1 1 6 0'
}
const ink='#163831',paper='#f5f3e9'
const palettes=[['#006654','#d4f4e5'],['#914908','#ffebbf'],['#914908','#ffebbf'],['#554394','#e9e3ff']]
const rect=(x,y,w,h,c,r=0)=>`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" fill="${c}"/>`
const text=(x,y,s,size=16,c=ink,weight=500,anchor='start')=>
  `<text x="${x}" y="${y}" fill="${c}" font-size="${size}" font-weight="${weight}" text-anchor="${anchor}">${s}</text>`
const glyph=(x,y,l,c)=>`<path transform="translate(${x} ${y}) scale(1.25)" d="${glyphs[l]}" stroke="${c}" stroke-width="1.9" stroke-linejoin="round" stroke-linecap="round" fill="none"/>`

export function lureMap({routes,regions,secrets,names,icons}){
  const start=['Spirit','Wind','Earth','Water']
  const stage=l=>routes.find(r=>r.lure===l&&(r.draw||secrets.includes(r.ids[0])))
  const name=id=>names[id].replace(/^./,c=>c.toUpperCase())
  const face=(x,y,id,size)=>rect(x-size/2-3,y-3,size+6,size+6,"#354b4b",12)+`<image x="${x-size/2}" y="${y}" width="${size}" height="${size}" xlink:href="${icons[id]}"/>`
  const x=i=>40+i*424
  const y=i=>170+i*208
  const parts=[`<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 1720 2380" width="1720" height="2380" font-family="Arial, sans-serif" role="img" aria-labelledby="title desc">
<title id="title">Lure routes and station visitors</title>
<desc id="desc">Four starting lures lead to three secret trios. Release the highlighted visitor at each stop to follow the arrow. The lower table shows every common station offer.</desc>`,
    rect(0,0,1720,2380,paper),rect(0,0,1720,111,ink),
    text(40,51,'Lure routes',41,'white',700),text(40,85,'CREATURE GATHERER   /   DESIGN PROPOSAL',15,'#f7d488',700),
    text(519,48,'Keep any one visitor, or release the highlighted visitor to draw the next lure.',24,'white',600),
    text(519,82,'Read left to right. Each visit spends one lure. Repeat each route to collect its full trio.',20,'#d3e8de')]
  ;['01    COMMON LURE','02    REGIONAL LURE','03    REGIONAL LURE','04    SECRET LURE   •   KEEP ONE'].forEach((s,i)=>parts.push(text(x(i),148,s,17,ink,700)))
  const seen=new Set()
  start.forEach((l,row)=>{
    const [color,tint]=palettes[row]
    for(let col=0;col<4;col++){
      const r=stage(l)
      if(seen.has(r))break
      seen.add(r)
      const a=x(col),b=y(col>=2&&row===1?1.5:row)
      parts.push(rect(a,b+4,368,184,'#d6dad0',14),rect(a,b,368,184,r.draw?'white':tint,14),
        rect(a,b,368,50,color,13),rect(a,b+33,368,17,color),
        glyph(a+13,b+10,l,'white'),text(a+54,b+33,l,24,'white',700),
        text(a+351,b+32,regions[r.region],18,'white',500,'end'))
      const visitors=r.draw?[...r.ids.filter(id=>id!==r.draw.id),r.draw.id]:r.ids
      visitors.forEach((id,i)=>{
        const cx=a+64+i*120,draw=id===r.draw?.id
        if(draw)parts.push(rect(cx-57,b+56,114,122,tint,9))
        parts.push(face(cx,b+62,id,66),text(cx,b+150,name(id),name(id).length>11?14:16,ink,700,'middle'))
        if(draw)parts.push(text(cx,b+169,'RELEASE  →',13,color,700,'middle'))
      })
      if(!r.draw)break
      const from=b+113,to=(col===1&&(row===1||row===2)?y(1.5):b)+94
      parts.push(`<path d="M${a+368} ${from} C${a+398} ${from} ${a+386} ${to} ${a+412} ${to}" stroke="${color}" stroke-width="4" fill="none"/><path d="M${a+409} ${to-8}l14 8-14 8Z" fill="${color}"/>`)
      l=r.draw.lure
    }
  })
  if(seen.size!==14)throw Error('Check chain layout')
  parts.push(text(40,1056,'Common lures by station',34,ink,700),
    text(40,1093,'Each cell shows the three visitors for one lure. Highlighted cells start the routes above.',21))
  start.forEach((l,i)=>{
    const a=240+360*i
    parts.push(rect(a,1125,350,54,ink,10),glyph(a+99,1137,l,'white'),text(a+144,1160,l,23,'white',700))
  })
  regions.forEach((region,j)=>{
    const b=1190+j*165
    parts.push(text(40,b+84,region,26,ink,700))
    start.forEach((l,i)=>{
      const a=240+360*i,r=routes.find(r=>r.region===j&&r.lure===l)
      const [color,tint]=palettes[i]
      parts.push(rect(a,b,350,155,r.draw?tint:'white',12))
      r.ids.forEach((id,k)=>{
        const cx=a+59+116*k
        parts.push(face(cx,b+14,id,72),text(cx,b+109,name(id),name(id).length>11?14:16,ink,700,'middle'))
        if(id===r.draw?.id)parts.push(text(cx,b+135,'→ '+r.draw.lure,16,color,700,'middle'))
      })
    })
  })
  return [...parts,'</svg>',''].join('\n')
}
