import collections,sys
rows=[]
for l in open(sys.argv[1]):
    p=l.split(' ',3); t=float(p[0])
    if p[1]=='run': rows.append((t,None)); continue
    st=p[3].strip().split(',') if len(p)>3 else []
    exe=[f for f in st if f.startswith('exe:')]
    dll=[f.split(':')[0] for f in st if not f.startswith('exe:')]
    rows.append((t,(p[1], tuple(exe[:6]), tuple(dict.fromkeys(dll)))))
t0=rows[0][0]
blocks=[]; cur=None
for t,s in rows:
    key=s[1] if s else None
    if cur and key==cur[2] and key: cur[1]=t
    else:
        if cur and cur[2] and cur[1]-cur[0]>0.025: blocks.append(cur)
        cur=[t,t,key,s]
print('total %.1fs, samples %d'%(rows[-1][0]-t0,len(rows)))
for b in sorted(blocks,key=lambda b:-(b[1]-b[0]))[:30]:
    print('%6.2fs %4dms %s | %s | %s'%(b[0]-t0,(b[1]-b[0])*1000,b[3][0],' '.join(b[2]),','.join(b[3][2][:5])))
c=collections.Counter(); d=collections.Counter()
for b in blocks: c[b[2][:3]]+=1; d[b[2][:3]]+=b[1]-b[0]
print()
for k,v in c.most_common(10): print(v,'%.2fs'%d[k],k)
