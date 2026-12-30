"""No additional inputs to the isolated solver. Check its passive output against independent files."""
from pathlib import Path
import numpy as np
import capcheck
from check import state
assert __debug__
dtype=np.dtype([('id','<u8'),('fields','<f8',15)])
assert dtype.itemsize==128

def check_fields(restart):
    name=Path(restart)
    assert 'Restored native adaptation target donor.native_target' in Path('run.log').read_text(errors='replace')
    values=state(name)
    if name.name=='restart.dat':
        coords,fields,precision=capcheck.read_vtu('../flow_adap_00001.vtu')
    else:
        coords,fields,precision=capcheck.read_restart(name)
    assert precision=='Float64' and np.array_equal(values[:,:3],coords)
    keys=['Metric_'+s for s in 'XX XY XZ YY YZ ZZ'.split()]
    tensors=np.column_stack([fields[key] for key in keys])
    assert np.isfinite(tensors).all() and len(tensors)==len(values)
    ranks=sorted(Path('.').glob('restored-*.bin'))
    assert ranks==[Path(f'restored-{i}.bin') for i in range(6)]
    used=np.zeros(len(values),bool)
    for path in ranks:
        assert path.stat().st_size%dtype.itemsize==0
        data=np.fromfile(path,dtype)
        ids=data['id']
        assert np.all(ids<len(used)) and np.unique(ids).size==len(ids) and not used[ids].any()
        assert np.array_equal(data['fields'][:,:9],values[ids])
        assert np.array_equal(data['fields'][:,9:],tensors[ids])
        used[ids]=True
        print(path,len(ids),'exact XYZ, flow, SA and tensor')
    assert used.all()
    return len(values)

def check_target():
    # 6 scalar fields, 5 file signatures, then counts by rank, ordered
    # wall samples, tensors by global point and one trailing checksum.
    file=Path('donor.native_target')
    assert not Path('target.bin').exists()
    header=np.fromfile(file,'<u8',17)
    magic,size,_,_,ranks,n=map(int,header[:6])
    assert magic==0x5355324d45543301 and ranks==6 and size>0 and n>0
    assert file.stat().st_size==8*(12+ranks+6*size+4*n) and header[11:].sum()==n
    assert all(header[6:10]) and bool(header[10])==Path("symmetry_ref.txt").is_file()
    with file.open('rb') as f:
        f.seek(header.nbytes)
        for i,count in enumerate(header[11:]):
            sample=f.read(int(count)*32)
            assert Path(f'height-1-{i}.bin').read_bytes()==sample
            assert Path(f'../height-2-{i}.bin').read_bytes()==sample
    print('target and sample order',size,n)
    return size
