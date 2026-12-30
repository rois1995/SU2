"""Reconstruct the production pre-extrusion input on the two signed bases."""
from pathlib import Path
import hashlib
import sys
import work
from transform import replace
assert __debug__
def read(name,expected):
    text=Path(name).read_bytes()
    assert hashlib.sha256(text).hexdigest()==expected
    return text.decode()
cad=read(sys.argv[1],'40f5b701425e18c018ee03f92ff0d9016fd2b4ace3a83d0a394719d7e331741c')
trial=work.update(cad)
assert hashlib.sha256(trial.encode()).hexdigest()=='6b81f00c70017802a362afdf9533e1e23ee07d51c0eed459d96a5ec5d4a81d8b'
reference=read(sys.argv[2],'5d7fb9bbda2963dc99552e055ce808a0b7e0e1b5213a9085c270764d0f70ee30').splitlines(True)
def take(lo,hi):
    return ''.join(reference[lo-1:hi])
driver=take(5630,5647)+take(5769,5783)+take(5785,5830)+take(5891,6049)+take(6142,6210)
driver=replace(driver,'argc!=4','argc!=5')
driver=replace(driver,'Need model, base directory and unit','Need model, base, reference and output')
driver=replace(driver,'const std::string path=argv[2],units=argv[3];','const std::string units="IN";')
driver=replace(driver,'path+"/initial.native_ref"','argv[3]')
driver=replace(driver,'path+"/prebl.bin"','argv[2]')
driver+=Path('frames.inc').read_text()+take(6416,6422)
assert 'path+' not in driver and 'bl::study' not in driver
Path('driver.cpp').write_text(driver)
for label,unit in [('original',cad),('trial',trial)]:
    # Preserve the noncollective entry point for the disk path.
    key='  AssociateReference(*reference, facets, *attachment, stats, 0, 1);'
    unit=replace(unit,key,'''  if (std::getenv("TEST_FROM_PROMOTION")) {
    int rank=0,size=0;
    MPI_Comm_rank(MPI_COMM_WORLD,&rank);
    MPI_Comm_size(MPI_COMM_WORLD,&size);
    AssociateReference(*reference, facets, *attachment, stats, rank, size);
  } else {
  '''+key+'''
  }
  std::cout << "WALL_REFERENCE digest=" << stats.vertex_association_digest << std::endl;''')
    Path(label+'.cpp').write_text(unit)
