"""Locate zero skin friction on the three signed single-precision wall exports."""
from pathlib import Path
import hashlib
import re
import struct
import sys
import numpy as np

assert __debug__
root=Path(__file__).resolve().parents[1]
case=root/'goal_crm2'
files=(case/'results.sha256').read_text().splitlines()
sys.path.insert(0,str(case))
from capcheck import read_vtu

for i in range(3):
    path=root/'checkpoints'/case.name/f'surface_adap_{i:05}.vtu'
    data=path.read_bytes()
    assert hashlib.sha256(data).hexdigest()+'  '+path.name in files
    xyz,fields,precision=read_vtu(path)
    assert precision=='Float32' and len(xyz)==(38764,83303,125691)[i]
    header=data[:data.index(b'<AppendedData')]
    suffix,=re.findall(rb'<DataArray type="Float32" Name="Skin_Friction_Coefficient" NumberOfComponents= *"3" offset="(\d+)"',header)
    offset=data.index(b'_',len(header))+1+int(suffix)
    assert struct.unpack_from('<Q',data,offset)==(12*len(xyz),)
    shear=np.frombuffer(data,'<f4',count=3*len(xyz),offset=offset+8).reshape(-1,3).astype(float)
    assert np.isfinite(shear).all() and np.isfinite(xyz).all() and np.isfinite(fields['Y_Plus']).all()
    magnitude=np.linalg.norm(shear,axis=1)
    zero=np.flatnonzero(magnitude==0)
    print(i,'points',len(xyz),'zero',len(zero),'at symmetry',np.sum(xyz[zero,1]==0),
          'minimum positive',magnitude[magnitude>0].min(initial=np.inf),'zero y+',np.sum(fields['Y_Plus']==0))
    for j in zero[:5]:
        print(j,*xyz[j],'y+',fields['Y_Plus'][j])
