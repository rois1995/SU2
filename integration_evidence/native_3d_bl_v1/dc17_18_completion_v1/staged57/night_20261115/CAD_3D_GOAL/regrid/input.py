def frame_input(c,bindings):
    base=home.parent/"goal_frame1"/kind
    cad=table(base/"frames.csv")
    column=table(base/("plan-base.csv" if kind=="m6" else "plan-goal_traceends2.csv"))
    assert np.array_equal(cad["id"],column["id"]) and len(np.unique(cad["id"]))==len(cad)
    order=np.argsort(cad["id"])
    slots=order[np.searchsorted(cad["id"][order],c["wall"])]
    for key in ("x","y","z"):
        assert np.array_equal(column[key][slots],c[key])
    assert np.array_equal(column["id"][slots],c["wall"])
    if kind=="m6":
        model=home.parent/"orig10a/AileM6_with_thick_TE.igs"
        unit="M"
        specs=[["WING3D",1.e-6,1.2,.01,1.6,60.,.0001,100.,1.e-4,5.e-5]]
        inputs=[home.parent/"goal_disk1/source.csv"]
    else:
        model=Path("/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp")
        unit="IN"
        specs=[[name,.0005,1.2,4.,1.6,60.,.0005,15000.,tol,.02] for name,tol in
               zip(("Fuselage","WingLower","WingUpper","WingTEIB","WingTEOB","WingTip"),(.05,.02,.02,.005,.005,.01))]
        inputs=[home.parent/("goal_traceends2/height-%d.csv"%r) for r in range(6)]
    samples=np.vstack([np.loadtxt(path,delimiter=",",skiprows=1) for path in inputs])
    assert np.isfinite(samples).all() and (samples[:,3]>0).all()
    direct=(bindings[:,5]==100)&(bindings[:,6]==2)
    face=np.where(direct,bindings[:,4].astype(np.int64),-1)
    uv=np.where(direct[:,None],bindings[:,7:9].copy().view("<f8"),0.)
    args=np.column_stack([c["wall"],c["altitude"]]+[cad[key][slots] for key in
                          ("px","py","pz","cad_nx","cad_ny","cad_nz","cad_k1","cad_k2")]+[column["diff"][slots],face,uv])
    assert np.isfinite(args).all() and args.shape==(len(c),14)
    print("frame source",len(samples),"mapped differential",int(sum(args[:,10])),"CAD charts",int(sum(direct)))
    with open("frame.dat","w") as out:
        print(model,unit,len(specs),len(samples),file=out)
        for sp in specs: print(*sp,file=out)
        np.savetxt(out,samples,fmt="%.17g")
        np.savetxt(out,args,fmt="%.17g")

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
        for k in ("h0","dx","dy","dz","miter"):
            assert np.array_equal(c[k],out[k]),k
        if kind=="hlp": assert np.array_equal(c["target_T"],out["target_T"])
    return out,base2[np.argsort(base2["id"])]
