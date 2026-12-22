import json, sys
rows=[json.loads(l) for l in open(sys.argv[1])]
print('ships', rows[-1][1])
prev=None
for r in rows:
    f=r[0]; n=r[1]
    s=[r[3+i*8:3+i*8+8] for i in range(n)]
    key=[(x[4],x[5],x[7]) for x in s]
    if prev and len(prev)==len(key) and key!=prev:
        ev=[]
        for i,(a,b) in enumerate(zip(prev,key)):
            if b[0]>a[0]: ev.append(f"s{i} fired {int(b[0]-a[0])}")
            if b[1]>a[1]: ev.append(f"s{i} HIT")
            if b[2]!=a[2]: ev.append(f"s{i} SINKING")
        print(f, ' '.join(ev), ' hp', [round(x[3],2) for x in s])
    prev=key
