"""Run with Python 3 from this directory to rebuild the review CSV and HTML."""
from pathlib import Path
import csv, json, re, collections, itertools
d=Path(__file__).resolve().parent
root=d.parents[2]
old=json.loads((root/'data/json/creatures.json').read_text())
rows=list(csv.DictReader((d/'roster.csv').open()))
index=(d/'index.html').read_text()
images={int(i)+1:p for p,i in re.findall(r'src="([^"]*/(\d+)-[^"]+-front_48x48.png)"',index)}
types='swefp'
names=dict(zip(types,'Spirit Water Earth Fire Plant'.split()))
fold={'wind':'w','lightning':'f','elder':'s',**{v.lower():k for k,v in names.items()}}
def key(s):return ''.join(t for t in types if t in s)
def label(s):return ' / '.join(names[t] for t in s)
def folded(s):return key([fold[t] for t in s])
# Book order, eight per row. Move initials followed by HP seed.
kits="""
w4 wp7 wp12 e5 ef9 ef13 w3 sw5
swp8 sp13 fp10 fe14 ep10 wf8 se12 ef5
wef6 wp6 wfp8 wf6 wefp6 s8 sw12 sf5
swfp6 sp7 sep8 wf5 wf11 sw11 sfwe6 sfep7
p6 ep8 ep12 wp6 swp7 p6 ps8 e13
we6 swe8 e9 se13 we5 wep7 sw9 w14
f6 ef7 fep8 f6 sef10 wp5 wep6 fp11
s6 sf7 se7 se14 sp5 swp8 sp7 sfp11
p5 wp10 ef11 sfp7 fp6 wfp8 e6 ep9
p4 ep6 wp9 w5 sw10 wp6 wfp7 sep8
pse10 sw5 swp7 w13 we5 wep6 sep9 wp5
wep6 e14 ep11 sw10 w5 wf6 se10 sp12
wp11 wfp8 ep10 swfp5 sp11 p14 swep5 e15
fp12 f4 swef5 ep13 e4 ef6 wef7 we11
fp9 we10 wf10 swe9 swfp7 p13 we9 sf7
sef11 sf6 sfp10 f5 swf9 w5 swe7 wf10
""".split()
assert len(kits)==len(rows)==128
byname={r['Name']:int(r['Book number']) for r in rows}
edges={byname[r['Name']]:byname[r['Evolves to']] for r in rows if r['Evolves to']}
prev={b:a for a,b in edges.items()}
def line(i):
 while i in prev:i=prev[i]
 out=[i]
 while i in edges:
  i=edges[i];out.append(i)
 return out
R={}
for r in rows:
 i=byname[r['Name']]
 m,h=re.fullmatch('([swefp]+)([0-9]+)',kits[i-1]).groups()
 assert len(m)==len(key(m))
 t=folded(r['Authored types'].split('/'))
 role={1:'Specialist',2:'Balanced' if set(t)==set(m) else 'Trickster',3:'Versatile',4:'Generalist'}[len(m)]
 o=old[i-1] if i<=64 else None
 if o:assert o['name']==r['Name']
 R[i]=dict(book=i,name=r['Name'],lure=r['Lure'],family=' → '.join(next(a['Name'] for a in rows if byname[a['Name']]==j) for j in line(i)),stage=line(i).index(i)+1,final=i not in edges,defense=label(t),role=role,moves=label(key(m)),seed=int(h),old_moves=label(folded(o['moves'])) if o else '',old_seed=o['hp'] if o else '',image=images[i],t=t,m=key(m))
assert len(R)==128
def hp(a,l):return 30+2*l+a['seed']*(l//3)
chart=json.loads((root/'mock/matrices.js').read_text().split('const DATA = ')[1].split(';')[0])
matrix=next(m for m in chart['matrices'] if m['id']=='5')
assert matrix['order']==[v.lower() for v in names.values()]
def rel(x,y):return matrix['chart'][types.index(x)][types.index(y)]
def mod(x,b):
 vals=[rel(x,y) for y in b['t']]
 return 1.5 if 2 in vals else .5 if .5 in vals else 1
def turns(x,y,b,l):
 hit=int({2:14,1:6,.5:4}[rel(x,y)]*mod(x,b))
 return (hp(b,l)+hit-1)//hit
final=[a for a in R.values() if a['final']]
for i,j in edges.items():
 a,b=R[i],R[j]
 if b['seed']<a['seed'] or not set(a['m'])<=set(b['m']):print('loss',a['name'],b['name'])
 if a['m']==b['m'] and a['t']==b['t']: print('HP only',a['name'],b['name'])
for a in R.values():
 a['same']=', '.join(b['name'] for b in R.values() if a!=b and a['m']==b['m'] and a['t']==b['t'])
 a['dominated']=''
 if a['final']:
  def better(b):
   return set(b['m'])>=set(a['m']) and b['seed']>=a['seed'] and all(mod(x,b)<=mod(x,a) for x in types) and (b['seed']>a['seed'] or b['m']!=a['m'] or any(mod(x,b)<mod(x,a) for x in types))
  a['dominated']=', '.join(b['name'] for b in final if better(b))
  if a['dominated']:print('outclassed',a['name'],a['dominated'])
  for l in (8,16,24,31):
   a['wins'+str(l)]=sum(any(all(turns(x,y,b,l)<turns(y,x,a,l) for y in b['m']) for x in a['m']) for b in final if a!=b)
for group in [list(R.values())[:64],list(R.values()),final]:
 print(len(group),len(set((a['t'],a['m']) for a in group)),collections.Counter(a['role'] for a in group))
assert all((d/a['image']).exists() for a in R.values())
assert not any(a['dominated'] for a in final)
assert len({(tuple(mod(x,a) for x in types),a['m']) for a in final})==len(final)
assert all(R[i]['seed']<=R[j]['seed'] and set(R[i]['m'])<=set(R[j]['m']) for i,j in edges.items())
assert all(fold[m] in R[int(i)+1]['m'] for i,m in re.findall(r'species = (\d+)\s+level = \d+\s+move = "(\w+)"',(root/'data/growth.toml').read_text()))
for a in R.values():
 for l in (8,16,24,31):a['hp'+str(l)]=hp(a,l)
 a['weak']=label([x for x in types if mod(x,a)>1])
 a['resist']=label([x for x in types if mod(x,a)<1])
with (d/'balance.csv').open('w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=[k for k in final[0] if k not in ('image','t','m')],extrasaction='ignore')
 w.writeheader()
 w.writerows(R.values())
(d/'balance.html').write_text((d/'balance-template.html').read_text().replace('/*DATA*/',json.dumps(list(R.values()))))
