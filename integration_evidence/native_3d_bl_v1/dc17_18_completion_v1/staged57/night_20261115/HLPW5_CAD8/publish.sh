#!/bin/bash
# Keep the release solver and the affected test translation units on the same library.
set -euo pipefail
live=$(qstat -u arausa)
if grep -Eq 'm6_cad8|hlpw5|cadcheck' <<<"$live"; then exit 3; fi
uptime
free -h
work=$PWD
cd "${STUDY:?}/build"
(cd ../src && sha256sum --check "$work/publish.sha256")
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}" PATH="$mpi/bin:$PATH"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
nice -n 19 ../src/ninja -j4 SU2_CFD/src/SU2_CFD UnitTests/test_driver.p/test_driver.cpp.o \
  UnitTests/test_driver.p/Common_adaptation_CNative{GeometryBackend3D,LocalBL3D,CADPatch3D}_tests.cpp.o \
  > "$work/publish-build.log" 2>&1 || { tail -25 "$work/publish-build.log"; exit 1; }
nice -n 19 python3 - "$work/publishcheck" <<'PY'
import shlex,subprocess,sys
cmd=shlex.split(subprocess.check_output(["../src/ninja","-t","commands","UnitTests/test_driver"],text=True).splitlines()[-1])
objs=[o for o in cmd if o.endswith(('/Common_adaptation_CNativeGeometryBackend3D_tests.cpp.o',
    '/Common_adaptation_CNativeCADPatch3D_tests.cpp.o','/Common_adaptation_CNativeLocalBL3D_tests.cpp.o','/test_driver.cpp.o'))]
assert len(objs)==4
subprocess.run([cmd[0],"-o",sys.argv[1]]+objs+cmd[cmd.index('-Wl,--as-needed'):],check=True)
PY
tail -6 "$work/publish-build.log"
export SU2_NATIVE_CAD3B_TEST_STEP="$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp"
cd "$work"
sha256sum publishcheck "$STUDY/build/SU2_CFD/src/SU2_CFD" "$SU2_NATIVE_CAD3B_TEST_STEP" >publish-binaries.sha256
for ranks in 1 2; do
  filter='[P0],[CAD7E],[NativeGeometryBackend3D],[CADTrimOrientation],[CAD8C],[CAD7C],[CADRadius],[CADChainSplit]'
  if [[ $ranks = 2 ]]; then filter='[P0],[CAD7E],[CADTrimOrientation],[CAD8C_MPI]'; fi
  uptime
  free -h
  nice -n 19 mpirun --bind-to none --mca btl self,vader,tcp -np "$ranks" ./publishcheck \
    "$filter" --reporter compact --use-colour no >"publish-${ranks}.log" 2>&1 || {
      head -20 "publish-${ranks}.log"; exit 1; }
  tail -4 "publish-${ranks}.log"
done
