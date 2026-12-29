def read_update(label,c,slots,base):
    fields=np.loadtxt(label+".csv",delimiter=",")
    assert fields.shape==(len(slots),20) and np.isfinite(fields).all()
    assert np.array_equal(fields[:,0],slots) and np.array_equal(fields[:,1],c["wall"][slots])
    out=c[slots].copy()
    for i,k in enumerate(("x","y","z","h0","target_T","dx","dy","dz","miter")):
        out[k]=fields[:,i+2]
    base2=base[np.searchsorted(base["id"],out["wall"])].copy()
    assert np.array_equal(base2["id"],out["wall"])
    moved=(base2["xyz"]!=fields[:,2:5]).any(axis=1)
    assert np.array_equal(base2["metric"][~moved],fields[~moved,11:17])
    base2["xyz"]=fields[:,2:5]
    base2["metric"]=fields[:,11:17]
    assert np.linalg.eigvalsh(metric(base2["metric"])).min()>0.
    x=out["h0"]
    max_h=5.e-5 if kind=="m6" else .02
    assert (x>=out["nominal"]).all() and (x<=max_h).all()
    assert (out["target_T"]>=x).all() and (out["target_T"]<=fields[:,18]).all()
    print(label,"different xyz h0 T miter",int(moved.sum()),*(int(np.count_nonzero(c[k][slots]!=out[k])) for k in ("h0","target_T","miter")))
    if label=="control": assert not moved.any()
    saved=np.loadtxt(record/(label+".csv"),delimiter=",")
    assert np.array_equal(saved[:,:6],fields[:,:6])
    assert np.array_equal(saved[:,11:17],fields[:,11:17]) and np.array_equal(saved[:,19],fields[:,19])
    changes=np.linalg.norm(saved[:,7:10]-fields[:,7:10],axis=1)
    angle=np.rad2deg(2*np.arcsin(np.minimum(1.,.5*changes)))
    for group in range(3):
        which=fields[:,19]==group
        if not which.any(): continue
        j=np.where(which,angle,-1.).argmax()
        print(label,"kind",group,"count",sum(which),"different directions",sum(which&(angle>0)),
              "max deg",angle[j],"id",int(fields[j,1]))
    for column,key in [(6,"T"),(10,"miter"),(17,"fixed"),(18,"raw")]:
        difference=fields[:,column]-saved[:,column]
        print(label,key,"larger smaller min max",sum(difference>0),sum(difference<0),
              difference.min(),difference.max())
    return out,base2[np.argsort(base2["id"])]
