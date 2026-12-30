"""Generate the private driver with a face owner for each changed incidence."""
from pathlib import Path
assert __debug__
path=Path('CNativeLocalBLSections.inc')
text=path.read_text()
a=text.index('struct Incidence {')
b=text.index('struct Sections {',a)
assert 'entry.sign +=' in text[a:b]
path.write_text(text[:a]+Path('verify.inc').read_text()+'\n'+text[b:])
path=Path('observe.py')
text=path.read_text()
needle="Path('grow.cpp').write_text(driver)"
assert text.count(needle)==1
path.write_text(text.replace(needle,"""driver=before(driver,'struct Sections {',Path('check_faces.inc').read_text())
driver=before(driver,'      if (!front::SameBoundary(world, phase.entries)) {','      front::CheckFaceExchange(world);')
"""+needle))
