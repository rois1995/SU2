"""Mount one improvement in the independent row checker after reconstructing the archived cells."""
from pathlib import Path
import sys
import os
assert __debug__
sys.path.insert(0,os.getcwd())
from audit import Check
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
audit.save([2082964,8208,6435,9850,17178,25570] if m6 else [17068353,234646,210451,269321,2924768,3131817])''')
exec(compile(source,'verify.py','exec'))
