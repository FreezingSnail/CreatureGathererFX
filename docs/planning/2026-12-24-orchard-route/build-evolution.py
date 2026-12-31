"""Offline study only. Run with Python 3 and Pillow after the atlas build."""
from pathlib import Path
from PIL import Image
import re,json,base64
here=Path(__file__).resolve().parent
root=here.parents[2]
fx=root/'fxdata/generated'
study=root/'build/orchard-route/study'
atlas=json.loads((here/'economy.html').read_text().split('const {nodes:N,edges:E,routes:R,art,special}=')[1].split(';\n')[0])
def name(k): return atlas['nodes'][k]['name']
ev=(fx/'evolution.txt').read_text()
def rows(*keys):
    columns=[list(map(int,ev.split(k+'[] = {')[1].split('}')[0].split(','))) for k in keys]
    assert len(set(map(len,columns)))==1
    return list(zip(*columns))
learn=rows('learnSpecies','learnLevel','learnMask')
changes=rows('evolutionSource','evolutionTarget','evolutionLevel')
species=[list(map(int,r.split(','))) for r in re.findall(r'\{(\d+, [^{}]+)\}',(fx/'creatureData.txt').read_text())]
types=['Spirit','Water','Earth','Fire','Plant']
def stats(i,l,at):
    ident,_,pair,_,seed,mask=species[i]
    assert ident==i
    for who,lv,bit in learn:
        if i==who and lv<=at and not mask&bit:
            if bin(mask).count('1')>=4:mask&=mask-1
            mask|=bit
    hp=30+2*l+seed*(l//3) if l<=8 else l+38+(seed*(l//3+2)+1)//2
    return [name('c'+str(i)),hp,' / '.join(types[k] for k in [pair&15,pair>>4] if k!=15),[t for k,t in enumerate(types) if mask&(1<<k)]]
mini=(study/'collectible-miniatures/sprites.bin').read_bytes()
font=Image.open(root/'images/arduboyFont_6x8.png').convert('L')
panel=(fx/'dialogPanels.bin').read_bytes()[:384]
book=(fx/'lurePages.bin').read_bytes()
def encode(data): return base64.b64encode(data).decode()
def page(n): return encode(book[n*1024:(n+1)*1024])
def popup(a,b):
    buf=bytearray(panel)
    for y in range(2,21):
        for x in range(3,125):
            buf[y//8*128+x]&=255^(1<<(y%8))
    for i,x in [(a,4),(b,108)]:
        for y in range(16):
            for u in range(16):
                if mini[i*32+y//8*16+u]&(1<<(y%8)):
                    buf[(4+y)//8*128+x+u]|=1<<((4+y)%8)
    for y,line in [(4,name('c'+str(a))),(13,'>'+name('c'+str(b)))]:
        assert len(line)<=14,line
        for j,c in enumerate(line):
            for v in range(8):
                for u in range(6):
                    if font.getpixel((ord(c)*6+u,v)):
                        buf[(y+v)//8*128+22+6*j+u]|=1<<((y+v)%8)
    return encode(buf)
records=[]
for a,b,l in changes:
    k='c'+str(b)
    draw=[name(r['reward']) for r in atlas['routes'] if r['draw']==k]
    direct=[name(r['s'])+' · '+name(r['l']) for r in atlas['routes'] if k in r['visitors']]
    direct+=sorted(set(name(e['a']) for e in atlas['edges'] if e['b']==k and e['how'] in ('Fish','Excavate')))
    kind='Quest change' if k in atlas['special'] else 'Protect DRAW' if draw else 'Overlap' if direct else 'Raise only'
    records.append(dict(before=stats(a,l,l-1),after=stats(b,l,l),level=l,kind=kind,draw=draw,direct=direct,
        panel=popup(a,b),growth=page(9+142*3+a),portrait=page(9+b)))
assert len(records)==50
out=(here/'evolution-template.html').read_text().replace('@DATA@',json.dumps(records,separators=(',',':')))
(here/'evolution.html').write_text(out)
