#!/bin/bash
# Keep the release solver and the affected test translation units on the same library.
set -euo pipefail
live=$(qstat -u arausa)
if grep -Eq 'm6_cad8|hlpw5|cadcheck' <<<"$live"; then exit 3; fi
uptime
free -h
work=$PWD
cd "${STUDY:?}/build"
(cd ../src && sha256sum --check "$work/trace-after.sha256")
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}" PATH="$mpi/bin:$PATH"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
nice -n 19 ../src/ninja -j4 SU2_CFD/src/SU2_CFD UnitTests/test_driver.p/test_driver.cpp.o \
  UnitTests/test_driver.p/Common_adaptation_CNative{GeometryBackend3D,LocalBL3D,CADPatch3D}_tests.cpp.o \
  > "$work/trace-after-build.log" 2>&1 || { tail -25 "$work/trace-after-build.log"; exit 1; }
nice -n 19 python3 - "$work/trace-aftercheck" <<'PY'
import shlex,subprocess,sys
cmd=shlex.split(subprocess.check_output(["../src/ninja","-t","commands","UnitTests/test_driver"],text=True).splitlines()[-1])
objs=[o for o in cmd if o.endswith(('/Common_adaptation_CNativeGeometryBackend3D_tests.cpp.o',
    '/Common_adaptation_CNativeCADPatch3D_tests.cpp.o','/Common_adaptation_CNativeLocalBL3D_tests.cpp.o','/test_driver.cpp.o'))]
assert len(objs)==4
subprocess.run([cmd[0],"-o",sys.argv[1]]+objs+cmd[cmd.index('-Wl,--as-needed'):],check=True)
PY
tail -6 "$work/trace-after-build.log"
export SU2_NATIVE_CAD3B_TEST_STEP="$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp"
cd "$work"
sha256sum trace-aftercheck "$STUDY/build/SU2_CFD/src/SU2_CFD" "$SU2_NATIVE_CAD3B_TEST_STEP" >trace-after-binaries.sha256
export OMPI_MCA_osc=pt2pt
check() {
  local ranks=$1 name=$2 selector=$3
  uptime; free -h
  nice -n 19 mpirun --bind-to none --mca btl self,vader,tcp -np "$ranks" ./trace-aftercheck "$selector" \
      --reporter compact --use-colour no >"trace-after-$name.log" 2>&1 || {
    head -10 "trace-after-$name.log";exit 1; }
  grep -E '^Passed|^All tests passed' "trace-after-$name.log"
}
check 1 focused '[CAD7C],[CADChainSplit]'
check 2 mpi '[MixedCADFrame],[CAD8C_MPI],[CADTrimOrientation],[P0],[CAD7E]'
check 1 wider '[NativeLocalBL3D],[NativeGeometryBackend3D],[CAD-5],[CAD-6],[CAD-7D],[P0],[CAD7E],[CAD7C],[CAD8B],[LayerAbort]'
