#!/bin/bash
set -euo pipefail
ulimit -c 0
test "${NSLOTS:-4}" -eq 4
export STUDY=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
gcc=/home/aero/share/bin/compiler/gcc-10.2.0
py=/global-scratch/bulk_pool/arausa/Python-3.13.2
export PATH="$mpi/bin:$gcc/bin:$PATH"
export LD_LIBRARY_PATH="$py/lib:$STUDY/deps/occt-7.8.1/lib:$gcc/lib64:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
export TMPDIR="$PWD/compile-tmp"
mkdir -p "$TMPDIR"

work=$PWD
date; hostname; uptime; free -h
if env |grep -q '^SU2_NATIVE_';then exit 2;fi
sha256sum --quiet -c inputs.sha256
if [[ ${1:-} == build ]];then
test "$(hostname -s)" = nodevg-a-1
parent=$(realpath ../goal_build8)
(cd "$parent";nice -n19 sha256sum --quiet -c runtime.sha256 -c checks.sha256;cd build;sha256sum --quiet -c ../links.sha256 -c ../parent.sha256)
test ! -e submit.log && test ! -e runtime.sha256
grep -q 'Exit status: 0' build.log
(cd src;sha256sum --quiet -c "$work/candidate.sha256")
(cd "$STUDY/build";sha256sum --quiet -c "$work/prior.sha256")
cd build
sha256sum --quiet -c "$work/links.sha256" -c "$work/parent.sha256"
solver=SU2_CFD/src/libSU2core.a.p/solvers_CEulerSolver.cpp.o
objects=(UnitTests/test_driver.p/test_driver.cpp.o UnitTests/test_driver.p/SU2_CFD_drivers_CSinglezoneDriver_tests.cpp.o)
for suite in CADPatch3D LocalCore3DShift GeometryBackend3D LocalBL3D LocalCore3DSurface LocalCore3DOperators; do
  objects+=("UnitTests/test_driver.p/Common_adaptation_CNative${suite}_tests.cpp.o")
done
grep -Fq "Compiling C++ object Common/src/libSU2Common.a.p/CConfig.cpp.o" "$work/build.log"
grep -Fq "Compiling C++ object UnitTests/test_driver.p/SU2_CFD_drivers_CSinglezoneDriver_tests.cpp.o" "$work/build.log"
cp "$work/settled.log" "$work/prelink.log"
sha256sum SU2_CFD/src/SU2_CFD ../cadcheck >"$work/before-link.sha256"
nice -n19 ../src/ninja -n -d explain -j3 SU2_CFD/src/SU2_CFD "${objects[@]}" >"$work/relink-list.log" 2>&1
test "$(grep -c '^\[' "$work/relink-list.log")" = 2
test "$(grep -c '] Linking ' "$work/relink-list.log")" = 2
/usr/bin/time -v nice -n19 ../src/ninja -j3 SU2_CFD/src/SU2_CFD "${objects[@]}"
nice -n 19 python3 - "$work"/cadcheck "${objects[@]}" <<'PY'
import shlex,subprocess,sys
cmd=shlex.split(subprocess.check_output(["../src/ninja","-t","commands","UnitTests/test_driver"],universal_newlines=True).splitlines()[-1])
assert all(obj in cmd for obj in sys.argv[2:])
subprocess.run([cmd[0],"-o",sys.argv[1]]+sys.argv[2:]+cmd[cmd.index('-Wl,--as-needed'):],check=True)
PY
(cd ../src; sha256sum --quiet -c "$work/candidate.sha256")
sha256sum --quiet -c "$work/links.sha256"
sha256sum --quiet -c "$work/parent.sha256" -c "$work/before-link.sha256"
nice -n19 ../src/ninja -n -d explain -j3 SU2_CFD/src/SU2_CFD "${objects[@]}" >"$work/settled.log" 2>&1
grep -F "no work to do" "$work/settled.log"
cd "$work"
fi
export SU2_NATIVE_CAD_TEST_IGES="$(realpath ../../AileM6_with_thick_TE.igs)"
export SU2_NATIVE_CAD_TEST_WALL_PAIR="$(realpath ../control2/m6free)"
export SU2_NATIVE_CAD3B_TEST_STEP="$STUDY/hlpw5_tc1/CRMHL_ReferenceSolid_WingBody_09222022.stp"
(cd ../control2; nice -n19 sha256sum --quiet -c ../../m6bounds/recovered.sha256)
if [[ ${1:-} == build ]];then
sha256sum build/SU2_CFD/src/SU2_CFD cadcheck "$SU2_NATIVE_CAD_TEST_IGES" "$SU2_NATIVE_CAD3B_TEST_STEP" build/Common/src/libSU2Common.a integrated.sge links.sha256 prior.sha256 parent.sha256 candidate.sha256 base.sha256 revision.txt inputs.sha256 >runtime.sha256
sha256sum --quiet -c inputs.sha256 -c runtime.sha256
exit 0
fi
