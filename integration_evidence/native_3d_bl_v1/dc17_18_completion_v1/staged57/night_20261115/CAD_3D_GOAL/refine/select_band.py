"""Form a complete star for every overlong edge on either side of the front."""
from pathlib import Path

src=Path('read.py').read_text()
def replace(start,target):
    global src
    assert src.count(start)==1,start
    src=src.replace(start,target)

replace('"""Compose both sides of the actual H8 front, including every replacement from 690022."""',
        '"""Complete stars of all cells failing length after 690036, including both sides of the front."""')
replace('self.bands=[]\n\n    def rows','self.bands=[]\n        self.parts=[]\n\n    def rows')
replace('            self.stop=end[tri].min(axis=1)','')
replace('selected=(self.stop[f]<=k)&~touched','selected=~touched')
replace('keep=np.any(terminal,axis=1)\n        if not np.any(keep): return','keep=slice(None)')
replace("assert (v<2**63).all() and (data['terminal']>0).all() and (data['owner']<6).all()\n        data.tofile(self.stream)\n        ids.astype('<u8').tofile(self.source)",
        "assert (v<2**63).all() and (data['owner']<6).all()\n        self.parts.append((data,ids.astype('<u8')))")
replace('use=terminal.any(axis=1)\n            if np.any(use):','use=slice(None)\n            if len(cells):')
replace("assert np.array_equal(total,[249611,569,506,652,6591,6784] if m6 else [3257622,353012,337499,357714,233055,446139])",'''assert np.array_equal(total[[0,3,4,5]], [249541,656,6570,6769] if m6 else [2897814,44256,124744,131120])
        marked=np.unique(np.concatenate([d["v"][d["flags"]>=4] for d,_ in self.parts]))
        assert 0<len(marked) and marked[-1]<2**63
        saved=np.zeros(6,dtype=np.int64)
        for data,keys in self.parts:
            touch=np.isin(data["v"],marked)
            keep=touch.sum(axis=1)>=2
            assert np.all(keep[data["flags"]>=4])
            out=data[keep]
            out["terminal"]=touch[keep]@np.asarray([1,2,4,8])
            out.tofile(self.stream)
            keys[keep].tofile(self.source)
            saved+=statistics(out["flags"])
        assert saved[4]==base[4]+total[4]
        print("active band",len(marked),saved)''')
replace("BL after 690022", "BL after 690036")
replace("BL band","BL loaded")
replace("H8 band","H8 loaded")
compile(src,"band.py","exec")
Path('band.py').write_text(src)
