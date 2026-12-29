#!/bin/bash
# Run in cad9. Only the completed CFD prefix and first wall are compared.
set -euo pipefail
study=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study
for name in mapped1 mapped2 goal_mapped1 "$@"; do
  (
    cd "$name"
    echo "$name"
    sha256sum run.cfg mesh.su2 mesh.su2.native_ref
    head -21 history.csv|sha256sum
    head -2 history.csv|cut -c1-127
    awk '/^NATIVE3D_LOCAL_SHORT rank=0 stage=0 pass=1 checkpoint=c1 .* order=1 /&&!seen++ {print substr($0,1,190)}
         /^NATIVE3D_LOCAL_SURFACE_STATE rank=0 /{print substr($0,1,index($0," seconds_exchange")-1)}
         /^NATIVE3D_BL_COLUMN_DIST /{print;exit}' run.log
  )
done
for parent in "$study" goal_build3 goal_build4;do
  if ! test -s "$parent/build/SU2_CFD/src/SU2_CFD";then continue;fi
  (
    cd "$parent"
    echo "$parent"
    core=build/SU2_CFD/src/libSU2core.a.p
    sha256sum src/SU2_CFD/src/{drivers/CSinglezoneDriver,solvers/CEulerSolver}.cpp build/SU2_CFD/src/SU2_CFD "$core"/{solvers_CEulerSolver,drivers_CSinglezoneDriver}.cpp.o
    echo "Euler FMA count"
    nice -n19 objdump -d "$core"/solvers_CEulerSolver.cpp.o|grep -cE '\bvfmadd'
  )
done
