import re,sys
N=sys.argv[1]
for run in ("A1","B1"):
    print("==",run)
    for k in range(6):
        t=open(f"{N}/SM1/dev_{run}/rank_output/1/rank.{k}/stdout",errors="replace").read()
        agg={}
        for m in re.finditer(r"NATIVE3D_QUALITY_LADDER rank=\d+ census=\d+ kind=(\d) trials=(\d+) certified=(\d+) commits=(\d+) optimizer_work=(\d+) seconds=([\d.e+-]+) debt_removed=\S+ q_removed=(-?\d+) j_removed=(-?\d+) rejected=([\d,]+)",t):
            kd=int(m[1]); a=agg.setdefault(kd,[0,0,0,0,0.0,0,0,[0]*8])
            a[0]+=int(m[2]);a[1]+=int(m[3]);a[2]+=int(m[4]);a[3]+=int(m[5]);a[4]+=float(m[6]);a[5]+=int(m[7]);a[6]+=int(m[8])
            for i,v in enumerate(m[9].split(",")): a[7][i]+=int(v)
        for kd in sorted(agg):
            a=agg[kd]; print(f"r{k} kind{kd} trials={a[0]} cert={a[1]} commits={a[2]} work={a[3]} sec={a[4]:.1f} qrem={a[5]} jrem={a[6]} rej(geo,h,shape,prog,meas,c5,c6,oth)={a[7]}")
