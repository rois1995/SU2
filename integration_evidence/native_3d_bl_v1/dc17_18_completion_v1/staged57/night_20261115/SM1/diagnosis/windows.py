import re,sys
N=sys.argv[1]
for run in ("A1","B1"):
    geo={};bad={};handover={}
    for k in range(6):
        t=open(f"{N}/SM1/dev_{run}/rank_output/1/rank.{k}/stdout",errors="replace").read()
        st=[(m[1],int(m[2])) for m in re.finditer(r"NATIVE3D_STAGE .*?stage=([a-z_]+) .*?geometry_bad=(\d+)",t)]
        st=[s for s in st if s[0]!="cfd_geometry_initial"]
        handover[k]=st[0][1]
        q=[x for x in st if x[0] in("quality_entry","window","quality_exit","geometry_repair_entry","exit")]
        for i,(s,g) in enumerate(q): geo.setdefault(i,[0]*6)[k]=g
        for i,m in enumerate(re.finditer(r"NATIVE3D_QUALITY_LOCATION rank=\d+ census=(\d+) q_surface=(\d+) q_interior=(\d+)",t)):
            bad.setdefault(i,[0]*6)[k]=int(m[2])+int(m[3])
    print(run,"handover geometry_bad per rank",handover,"sum",sum(handover.values()))
    print(" window: geo_bad(sum) | q_bad(sum)   [geo per rank]")
    for i in sorted(geo):
        print(f" {i:2d}: {sum(geo[i]):3d} | {sum(bad.get(i,[0])):4d}   {geo[i]}")
