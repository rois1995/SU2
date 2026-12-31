"""Offline STEP projection with an independent import of the signed geometry."""
from pathlib import Path
import numpy as np
import hashlib
import gmsh
assert __debug__
file=Path('CRMHL_ReferenceSolid_WingBody_09222022.stp')
assert hashlib.sha256(file.read_bytes()).hexdigest()=='13a5ea75499026b9f4799451cd498c6e16a86368a01ffd3204077a9cf782afd9'
gmsh.initialize([],readConfigFiles=False)
gmsh.option.setNumber('General.Terminal',0)
gmsh.option.setNumber('General.NumThreads',1)
gmsh.option.setString('Geometry.OCCTargetUnit','MM')
model=gmsh.model
model.occ.importShapes(str(file))
model.occ.synchronize()
surfaces=model.getEntities(2)
unit=25.4
bounds=np.array([model.getBoundingBox(*s) for s in surfaces])/unit
print('Gmsh',gmsh.__version__,'surfaces',len(surfaces),'range in',np.asarray(model.getBoundingBox(-1,-1))/unit)

def project(tag,x):
    foot,_=model.getClosestPoint(2,tag,np.asarray(x).reshape(-1)*unit)
    uv=model.getParametrization(2,tag,foot)
    pos=model.getValue(2,tag,uv)
    n=model.getNormal(tag,uv)
    return pos.reshape(-1,3)/unit,n.reshape(-1,3),uv.reshape(-1,2)

def visible(x):
    return [s[1] for s,b in zip(surfaces,bounds) if (x>=b[:3]-.05).all() and (x<=b[3:]+.05).all()]
