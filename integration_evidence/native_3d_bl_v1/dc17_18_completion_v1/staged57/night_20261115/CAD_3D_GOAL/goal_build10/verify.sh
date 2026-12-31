#!/bin/bash
#$ -S /bin/bash
#$ -cwd
#$ -N cad3d_build
#$ -q aero-ags.q
#$ -pe mpi 4
#$ -l h_rt=01:00:00
#$ -j y
#$ -l h_vmem=6G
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
test ! -e tests && test ! -e submit.log
test -x cadcheck && test -x build/SU2_CFD/src/SU2_CFD
test ! -e runtime.sha256
(cd src;sha256sum --quiet -c ../candidate.sha256)
cd build
sha256sum --quiet -c ../links.sha256 -c ../parent.sha256
grep -F '#include "native_engine3d/NativeRemeshRun.inc"' ../src/Common/src/adaptation/CNativeRemesher3D.cpp
objects=(UnitTests/test_driver.p/test_driver.cpp.o UnitTests/test_driver.p/SU2_CFD_drivers_CSinglezoneDriver_tests.cpp.o)
for suite in CADPatch3D LocalCore3DShift GeometryBackend3D LocalBL3D LocalCore3DSurface LocalCore3DOperators; do
  objects+=("UnitTests/test_driver.p/Common_adaptation_CNative${suite}_tests.cpp.o")
done
for unit in CNativeLocalBL3D CNativeBoundaryParameters3D CNativeRemesher3D CNativeGeometryBackend3D_tests;do
  grep -F 'Compiling C++ object' "$work/build.log" | grep -F "${unit}.cpp.o"
done
test "$(grep -c 'Compiling C++ object' "$work/build.log")" -eq 4
# BeeGFS may date a target before its inputs. Only repeat links, preserving both binaries.
sha256sum SU2_CFD/src/SU2_CFD ../cadcheck >"$work/before-link.sha256"
for n in 1 2 3 4;do
  nice -n19 ../src/ninja -n -d explain -j3 SU2_CFD/src/SU2_CFD "${objects[@]}" Common/src/libSU2AccurateSum.a >"$work/settled.log" 2>&1
  if grep -F 'no work to do' "$work/settled.log";then break;fi
  cp "$work/settled.log" "$work/relink-list-$n.log"
  test "$(grep -c '^\[' "$work/settled.log")" -eq "$(grep -c '] Linking ' "$work/settled.log")"
  test "$n" -lt 4
  sleep 3
  /usr/bin/time -v nice -n19 ../src/ninja -j3 SU2_CFD/src/SU2_CFD "${objects[@]}" Common/src/libSU2AccurateSum.a >"$work/relink-$n.log" 2>&1
  sha256sum --quiet -c "$work/before-link.sha256" -c "$work/links.sha256" -c "$work/parent.sha256"
done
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
