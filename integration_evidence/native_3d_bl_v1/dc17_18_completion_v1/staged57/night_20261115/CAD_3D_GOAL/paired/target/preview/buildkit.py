"""Generate the expanded MPI suite from the checked 690285 parent."""
from pathlib import Path
import sys
assert __debug__
src,dest=map(Path,sys.argv[1:])
def update(text,a,b):
    assert text.count(a)==1,a
    return text.replace(a,b)
s=(src/'integrated.sge').read_text().replace('goal_build6','goal_build7')
s=update(s,'objects=(UnitTests/test_driver.p/test_driver.cpp.o)','''objects=(UnitTests/test_driver.p/test_driver.cpp.o UnitTests/test_driver.p/SU2_CFD_drivers_CSinglezoneDriver_tests.cpp.o)''')
s=update(s,'sha256sum --quiet -c "$work/links.sha256" -c "$work/parent.sha256"', '''sha256sum --quiet -c "$work/links.sha256"
# The CConfig layout and driver changed. Keep the two original object signatures
# and verify that Ninja rebuilt both objects on this same compiler host.
cp "$work/parent.sha256" "$work/prior.sha256"
sha256sum "$solver" SU2_CFD/src/libSU2core.a.p/drivers_CSinglezoneDriver.cpp.o >"$work/parent.sha256"
grep -Fq "Compiling C++ object $solver" "$work/build.log"
grep -Fq "Compiling C++ object SU2_CFD/src/libSU2core.a.p/drivers_CSinglezoneDriver.cpp.o" "$work/build.log"
nice -n19 ../src/ninja -n -j3 SU2_CFD/src/SU2_CFD "${objects[@]}" |grep -F "no work to do"''')
s=update(s,'integrated.sge links.sha256 candidate.sha256 base.sha256 revision.txt inputs.sha256 >runtime.sha256',
         'integrated.sge links.sha256 prior.sha256 parent.sha256 candidate.sha256 base.sha256 revision.txt inputs.sha256 >runtime.sha256')
s=update(s,'test_group 1 "[NativeLocalQualityBorder]', '''for processes in 1 2 4; do
  test_group "$processes" '[NativeSolvedTarget3D]' "target-$processes.log"
done
test_group 1 "[NativeLocalQualityBorder]''')
(dest/'integrated.sge').write_text(s)
