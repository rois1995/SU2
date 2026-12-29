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
    if label=="control":
        assert not moved.any()
        for k in ("dx","dy","dz","miter"):
            assert np.array_equal(c[k],out[k]),k
    saved=np.loadtxt(record/(label+".csv"),delimiter=",")
    assert np.array_equal(saved[:,:5],fields[:,:5])
    assert np.array_equal(saved[:,7:17],fields[:,7:17]) and np.array_equal(saved[:,19],fields[:,19])
    for column,key in [(5,"h0"),(6,"T"),(17,"fixed"),(18,"raw")]:
        difference=np.abs(fields[:,column]-saved[:,column])
        print(label,key,"changed",np.count_nonzero(difference),"max",difference.max(),
              "over activation",sum(difference>saved[:,column]*1.e-6))
    assert np.allclose(fields[:,5],saved[:,5],rtol=1.e-6,atol=0.)
    assert np.array_equal(fields[:,18],saved[:,18])
    if kind=="hlp":
        assert np.allclose(fields[:,6],saved[:,6],rtol=1.e-6,atol=0.)
    return out,base2[np.argsort(base2["id"])]
