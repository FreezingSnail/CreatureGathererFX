from pathlib import Path
import csv,json,math
d=Path(__file__).parent
rows=list(csv.DictReader((d/'trials.csv').open()))
out=[]
for p,l,m,b in dict.fromkeys((x['policy'],x['level'],x['mode'],x['base']) for x in rows):
 group=[r for r in rows if (r['policy'],r['level'],r['mode'],r['base'])==(p,l,m,b)]
 assert len(group)==3
 z={k:sum(float(r[k]) for r in group) for k in rows[0] if k not in ['policy','level','mode','base','seed']}
 n=z['n'];v=z['delta']/n
 a=dict(policy=p,level=l,mode=m,base=b,n=int(n),used=100*z['used']/n,delta=v*100,ci=196*math.sqrt((z['sq']/(n/2)-v*v)/(n/2-1)),conditional=100*z['delta']/z['used'],better=int(z['better']),worse=int(z['worse']),swaps=z['swaps']/n,avgHit=z['hpLost']/z['entries'],ko=int(z['knocks']),duration=z['bothRounds']/n,stay=z['stayRounds']/n,frequency=z['bothSwaps']/n/2,score=100*z['score']/n)
 out.append(a)
 if p=='reader' and l=='16':print(m,b,*[round(a[k],2) for k in ['used','delta','ci','conditional','better','worse','swaps','avgHit','ko','duration']])
for a in out:
 if a['base'] in ['14','6'] and a['mode'] in ['strict','resist','weak','noCounter']:print(a['policy'],a['level'],a['mode'],a['base'],round(a['delta'],2))
with (d/'summary.csv').open('w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=out[0]);w.writeheader();w.writerows(out)
(d/'index.html').write_text((d/'template.html').read_text().replace('/*DATA*/',json.dumps(out)))
