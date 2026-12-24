// The poster uses the same station offers and portraits as the inspector.
const ink='#163831',paper='#f5f3e9'
const palettes=[['#006654','#d4f4e5'],['#914908','#ffebbf'],['#914908','#ffebbf'],['#554394','#e9e3ff']]
const rect=(x,y,w,h,c,r=0)=>`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" fill="${c}"/>`
const text=(x,y,s,size=16,c=ink,weight=500,anchor='start')=>
  `<text x="${x}" y="${y}" fill="${c}" font-size="${size}" font-weight="${weight}" text-anchor="${anchor}">${s}</text>`
export function lureMap({routes,regions,secrets,names,icons,lures,portraits}){
  const start=[0,2,3,1].map(i=>lures[i])
  const glyph=(x,y,l)=>`<image x="${x}" y="${y}" width="30" height="30" xlink:href="${portraits[lures.indexOf(l)]}"/>`
  const stage=l=>routes.find(r=>r.lure===l&&(r.draw||secrets.includes(r.ids[0])))
  const name=id=>names[id].replace(/^./,c=>c.toUpperCase())
  const face=(x,y,id,size)=>rect(x-size/2-3,y-3,size+6,size+6,"#354b4b",12)+`<image x="${x-size/2}" y="${y}" width="${size}" height="${size}" xlink:href="${icons[id]}"/>`
  const x=i=>40+i*424
  const y=i=>170+i*208
  const parts=[`<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 1720 2380" width="1720" height="2380" font-family="Arial, sans-serif" role="img" aria-labelledby="title desc">
<title id="title">Lure routes and station visitors</title>
<desc id="desc">Four starting lures lead to three secret trios. Release the highlighted visitor at each stop to follow the arrow. The lower table shows every common station offer.</desc>`,
    rect(0,0,1720,2380,paper),rect(0,0,1720,111,ink),
    text(40,51,'Lure routes',41,'white',700),text(40,85,'CREATURE GATHERER   /   38 STATION VISITS',15,'#f7d488',700),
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
        glyph(a+13,b+10,l),text(a+54,b+33,l,24,'white',700),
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
    parts.push(rect(a,1125,350,54,ink,10),glyph(a+99,1137,l),text(a+144,1160,l,23,'white',700))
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
