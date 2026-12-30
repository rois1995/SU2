"""Instrument the two saved-base drivers identically without changing any mesh decision."""
from pathlib import Path
assert __debug__
def patch(file,*changes):
    p=Path(file)
    s=p.read_text()
    for a,b in changes:
        assert s.count(a)==1,a
        s=s.replace(a,b)
    p.write_text(s)
patch('defects.inc',
      ('struct Census {',Path('end.inc').read_text()+'\nstruct Census {\n  EndStars ends;'),
      ('    wall = &w;','    ends.Start(w,f,x,rank);\n    wall = &w;'),
      ('    volumes[region] += volume;', '    ends.Record(row,k,skin);\n    volumes[region] += volume;'),
      ('    data.close();','    data.close();\n    ends.out.close();'))
patch('sections.sge',('failed-*.bin','failed-*.bin ends-*.bin'))
