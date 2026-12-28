#!/bin/bash
# Keep the release solver and the affected test translation units on the same library.
set -euo pipefail
live=$(qstat -u arausa)
if grep -Eq 'm6_cad8|hlpw5|cadcheck' <<<"$live"; then exit 3; fi
uptime
free -h
work=$PWD
cd "${STUDY:?}/build"
(cd ../src && sha256sum --check "$work/expanded.sha256")
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
export LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$mpi/lib:${LD_LIBRARY_PATH:-}" PATH="$mpi/bin:$PATH"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
nice -n 19 ../src/ninja -j4 SU2_CFD/src/SU2_CFD UnitTests/test_driver.p/test_driver.cpp.o \
  UnitTests/test_driver.p/Common_adaptation_CNative{GeometryBackend3D,LocalCore3DSurface,CADPatch3D}_tests.cpp.o \
  > "$work/expanded-build.log" 2>&1 || { tail -25 "$work/expanded-build.log"; exit 1; }
nice -n 19 python3 - "$work/expandedcheck" <<'PY'
import shlex,subprocess,sys
cmd=shlex.split(subprocess.check_output(["../src/ninja","-t","commands","UnitTests/test_driver"],text=True).splitlines()[-1])
objs=[o for o in cmd if o.endswith(('/Common_adaptation_CNativeGeometryBackend3D_tests.cpp.o',
    '/Common_adaptation_CNativeCADPatch3D_tests.cpp.o','/Common_adaptation_CNativeLocalCore3DSurface_tests.cpp.o','/test_driver.cpp.o'))]
assert len(objs)==4
subprocess.run([cmd[0],"-o",sys.argv[1]]+objs+cmd[cmd.index('-Wl,--as-needed'):],check=True)
PY
tail -6 "$work/expanded-build.log"
export SU2_NATIVE_CAD3B_TEST_STEP="$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp"
cd "$work"
sha256sum expandedcheck "$STUDY/build/SU2_CFD/src/SU2_CFD" "$SU2_NATIVE_CAD3B_TEST_STEP" >expanded-binaries.sha256
ulimit -c 0
export OMPI_MCA_osc=pt2pt
for n in 1 2; do
  tags='[CADCellLimit],[CADContact],[NativeFP2C3]~[NativeFP2C3MPI]'
  if (( n == 2 )); then tags='[CADContactMPI],[NativeFP2C3MPI]'; fi
  nice -n 19 mpirun --bind-to none --mca btl self,vader,tcp -np "$n" ./expandedcheck "$tags" \
      >"expanded-$n.log" 2>&1 || { tail -25 "expanded-$n.log"; exit 1; }
  tail -7 "expanded-$n.log"
done
