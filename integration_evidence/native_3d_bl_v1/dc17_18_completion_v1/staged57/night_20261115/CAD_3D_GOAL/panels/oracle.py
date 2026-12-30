"""Mount one improvement in the independent row checker after reconstructing the archived cells."""
from pathlib import Path
import sys
import os
assert __debug__
sys.path.insert(0,os.getcwd())
from audit import Check as Reference
import numpy as np
class Check(Reference):
    """Export the per-owner emission order to the distributed reader."""
    def add(self,k,actual,faces,slots,x,base,metric,measured,plain,levels,end,target,nodes,tri,columns):
        super().add(k,actual,faces,slots,x,base,metric,measured,plain,levels,end,target,nodes,tri,columns)
        if k==1:
            assert np.all(columns[:,8]==columns[0,8])
            np.ascontiguousarray(columns,'<f8').tofile('columns.bin')
            np.ascontiguousarray(tri,'<u4').tofile('triangles.bin')
            self.output=[open("labels-%d.bin"%r,"xb") for r in range(6)]
        tag=np.empty(len(actual),dtype=[("id","<u8"),("panel","<u4"),("level","u1"),("corners","u1"),("pad","<u2")])
        tag['id'],tag['panel'],tag['level'],tag['pad']=actual['id'],faces,k,0
        tag['corners']=slots@np.array([1,4,16,64])
        for r,file in enumerate(self.output):
            tag[actual['owner']==r].tofile(file)
        if k==max(end):
            for file in self.output: file.close()
        # The production measures in these checkpoints already use the scaled factorization.
        return np.column_stack((measured[:,0]<.2,measured[:,1]<.05,measured[:,2]>1.8))

source=Path('verify.py').read_text()

def change(needle,replacement):
    global source
    assert source.count(needle)==1,needle
    source=source.replace(needle,replacement)

change('cells=np.empty(total,dtype=[("id","<u8"),("v","<u8",4)])',
       'cells=np.empty(total,dtype=[("id","<u8"),("v","<u8",4),("owner","u1")])')
change('cells["v"][claim(a)]=a["v"]','offset=claim(a)\n    cells["owner"][offset]=a["owner"]\n    cells["v"][offset]=a["v"]')
change('        offset=claim(t)','        offset=claim(t)\n        cells["owner"][offset]=r')
change('census=Census()', '''census=Census()
audit=Check()
columns=np.column_stack([info[field] for field in ("x","y","z","dx","dy","dz","miter","h0","growth")]+[p["metric"][indices(p["id"],ids)]])
code=code.replace("        M=np.concatenate","        labels=np.column_stack((np.broadcast_to(np.arange(3),(len(t),3)),col))\\n        M=np.concatenate")
code=code.replace("            M=expand","            labels=expand(labels,np.full(len(split),3))\\n            M=expand")''')
change('census.add(actual,faces,k,bad)',
       'census.add(actual,faces,k,audit.add(k,actual,faces,labels,pts,nodes["metric"][vertices],M+plus,result,before[-1] if isinstance(before,list) else before[total:total+len(pts)],levels,end,target,nodes,tri,columns))')
change('verify(census)','''verify(census)
record=next(line for line in Path("baseline.log").read_text().splitlines() if line.startswith("step with interface cells q J shape long any "))
expected=list(map(int,record.split()[9:15]))
assert len(expected)==6 and expected[0]==len(cells)
audit.save(expected)
np.asarray(info["wall"],dtype="<u8").tofile("wall.bin")
_,skin,outer=sidecar(Path('after.bin'))
ids=np.array([max(nodes["id"].max(),skin["id"].max()),max(cells["id"].max(),outer["id"].max())],dtype="<u8")
ids.tofile("last.bin")
''')
exec(compile(source,'verify.py','exec'))
