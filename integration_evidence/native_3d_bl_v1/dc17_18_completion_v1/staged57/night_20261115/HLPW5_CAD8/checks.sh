#!/bin/bash
# Run in a new study subdirectory on the build node after checking live jobs and available RAM.
set -euo pipefail
export STUDY=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study
audit_dir="$PWD"
(cd "$STUDY/src" && sha256sum --check "$audit_dir/verified.sha256")
cd "$STUDY"/build
work="$audit_dir"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}" PATH="$mpi/bin:$PATH"
nice -n 19 ../src/ninja -j4 UnitTests/test_driver.p/Common_adaptation_CNativeGeometryBackend3D_tests.cpp.o UnitTests/test_driver.p/test_driver.cpp.o Common/src/libSU2AccurateSum.a > "$work"/tests-build.log 2>&1 || { tail -30 "$work"/tests-build.log; exit 1; }
nice -n 19 python3 - "$work"/cadcheck <<'PY'
import shlex,subprocess,sys
cmd=shlex.split(subprocess.check_output(["../src/ninja","-t","commands","UnitTests/test_driver"],text=True).splitlines()[-1])
objs=[o for o in cmd if o.endswith(('/Common_adaptation_CNativeGeometryBackend3D_tests.cpp.o','/test_driver.cpp.o'))]
assert len(objs)==2
subprocess.run([cmd[0],"-o",sys.argv[1]]+objs+cmd[cmd.index('-Wl,--as-needed'):],check=True)
PY
tail -6 "$work"/tests-build.log; sha256sum "$work"/cadcheck
export SU2_NATIVE_CAD3B_TEST_STEP="$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp"
cd "$work"
test -s "$SU2_NATIVE_CAD3B_TEST_STEP"
for filter in '[CADChainSplit]' '[CAD8C_MPI]' '[NativeGeometryBackend3D],[CAD7C],[CAD8C]~[CADChainSplit],[CAD8B]'; do
  ranks=1
  if [[ "$filter" == '[CAD8C_MPI]' ]]; then ranks=2; fi
  uptime
  free -h
  nice -n 19 mpirun --bind-to none --mca btl self,vader,tcp -np "$ranks" ./cadcheck "$filter" --reporter compact --use-colour no
done
