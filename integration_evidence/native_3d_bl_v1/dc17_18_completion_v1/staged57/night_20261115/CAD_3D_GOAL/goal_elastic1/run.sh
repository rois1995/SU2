#!/bin/bash
#$ -S /bin/bash
#$ -cwd
#$ -N m6_elastic
#$ -pe mpi 6
#$ -q aero-ags.q
#$ -l h_rt=02:10:00
#$ -l h_vmem=6G
#$ -l h_fsize=8G
#$ -j y
set -eo pipefail
ulimit -c 0
test "$NSLOTS" -eq 6 && test ! -e observe_cfd && test ! -e first || exit 3
export STUDY=/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study
mpi=/global-scratch/bulk_pool/aero/utils_gcc10/OMPI4_INSTALL
gcc=/home/aero/share/bin/compiler/gcc-10.2.0
export PATH="$mpi/bin:$gcc/bin:$PATH" LD_LIBRARY_PATH="$STUDY/deps/occt-7.8.1/lib:$gcc/lib64:$mpi/lib:${LD_LIBRARY_PATH:-}"
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 OMPI_MCA_osc=pt2pt
export TMPDIR="$PWD/compile-tmp"
mkdir compile-tmp first
set -u -o noclobber
date; hostname; uptime; free -h
(cd ../goal_build1; sha256sum --quiet -c runtime.sha256 -c checks.sha256
 cd src
 sha256sum --quiet -c ../candidate.sha256)
cp ../goal_build1/candidate.sha256 .
mkdir candidate
while read -r hash path; do ln -s "../../goal_build1/src/$path" "candidate/${path##*/}"; done < candidate.sha256
(cd candidate; awk '{n=split($2,a,"/");print $1 "  " a[n]}' ../candidate.sha256|sha256sum --check -)
(cd ../goal_envelope1/first; nice -n19 sha256sum --quiet -c outputs.sha256)
(cd ../goal_coordinate3/first; sha256sum --quiet -c outputs.sha256)
(cd ../orig10a; sha256sum -c <(tail -n +2 inputs.sha256); sha256sum -c <(tail -n +9 receipt.txt))
(cd ../trim1; nice -n19 sha256sum --quiet -c runtime.sha256)
(cd "$STUDY/build"; sha256sum --quiet -c "$OLDPWD/../trim1/pins.sha256")
nice -n19 sha256sum *.py *.inc cad9/check_h8.py stage_candidate.sge collar.sge *.hpp envelope.patch elastic.patch ../goal_envelope1/first/outputs.sha256 run.sh candidate.sha256 ../goal_build1/runtime.sha256 ../goal_build1/checks.sha256 ../orig10a/receipt.txt ../h8observer2/outputs.sha256 ../goal_heights1/field/outputs.sha256 \
  ../orig10a/inputs.sha256 ../trim1/runtime.sha256 ../trim1/pins.sha256 >inputs.sha256
STUDY="$(realpath ../goal_build1)" nice -n19 timeout -k 10 900 python3 -Bu build_collar.py >build.log 2>&1
sha256sum observe_cfd objects.sha256 >program.sha256
mpi_flags=(-x PATH -x LD_LIBRARY_PATH -x OMPI_MCA_osc -x OMP_NUM_THREADS -x MKL_NUM_THREADS -x OPENBLAS_NUM_THREADS)
date; uptime; free -h
(
  cd first
  for f in mesh.su2 AileM6_with_thick_TE.igs; do ln -s "../../orig10a/$f" "$f"; done
  cp ../../orig10a/run.cfg run.cfg
  sha256sum -c <(grep -E '  (mesh.su2|AileM6_with_thick_TE.igs|run.cfg)$' ../../orig10a/inputs.sha256)
  export SU2_NATIVE_PREBL_LOAD="$(realpath ../../goal_envelope1/first/prebl.bin)"
  export SU2_NATIVE_PREBL_SAVE="$PWD/prebl.bin" SU2_NATIVE_BL15C_DIAG=1 SU2_NATIVE_BL_LAYER_DIAG=1
  rc=0
  nice -n19 timeout -k 15 5400 mpirun -np "$NSLOTS" "${mpi_flags[@]}" -x SU2_NATIVE_PREBL_LOAD -x SU2_NATIVE_PREBL_SAVE \
    -x SU2_NATIVE_BL15C_DIAG -x SU2_NATIVE_BL_LAYER_DIAG \
    bash -c 'exec /usr/bin/time -f "%M" -o "peak-$OMPI_COMM_WORLD_RANK.kib" ../observe_cfd run.cfg' >run.log 2>&1 || rc=$?
  echo "M6 first RC=$rc"
  date
  grep -E 'PREFIX_CAPTURE|BL15[CDB]_|HEIGHT_ENTRY|NATIVE3D_BL_COLUMN_DIST|NATIVE3D_LOCAL_BL stage|CAD3E_HAUSDORFF_CERT|HEIGHT_STOP|Native3D rejected|CAD4A_(PREBL|FRAME)|FRONT_GEOMETRY' run.log >stages.log || true
  grep -E '^NATIVE3D rank=|^NATIVE3D_TIMER_SUMMARY .*boundary=final' run.log >ranks.log || true
  cat stages.log
  shopt -s nullglob
  nice -n19 sha256sum *.bin *.dat *.vtu *.native_ref *.csv *.log *.txt run.cfg peak-*.kib >outputs.sha256
  sha256sum -c <(grep -E '  .*_adap_00000\.' ../../orig10a/receipt.txt)
  grep -q '^CAD4A_PREBL_LOADED ' run.log
  cmp prebl.bin "$SU2_NATIVE_PREBL_LOAD"
  cmp initial.native_ref ../../goal_coordinate3/first/initial.native_ref
  awk '/^NATIVE3D rank=/ {n++;for (i=1;i<=NF;i++) {split($i,a,"="); if(a[1]=="process_peak_rss") {s+=a[2]; k+=(a[2]>0)} if(a[1]=="job_peak_rss")p=a[2]}} END{print "RSS bytes",s; if (n!=6 || k!=6 || s!=p || s>19073*1048576)exit 1}' ranks.log
  grep -E '^(CAD4A_|ELASTIC |WALL_RETRY |Native3D rejected)' run.log >motion.log
  if grep -q '^CAD4A_LAYER_ABORT' run.log; then
    tail -6 motion.log
    exit 78
  fi
  cmp source.csv ../../goal_coordinate3/first/source.csv
  test "$rc" -eq 1
  grep -q '^CAD3E_HAUSDORFF_CERT' run.log
)
nice -n19 sha256sum --quiet -c inputs.sha256 -c program.sha256
nice -n19 sha256sum --quiet -c objects.sha256
(cd ../goal_build1/src; sha256sum --quiet -c ../candidate.sha256)
(cd first; nice -n19 sha256sum --quiet -c outputs.sha256)
date; uptime; free -h
nice -n19 /usr/bin/time -v timeout -k 10 750 python3 -Bu check_collar.py .. >review.log 2>&1
sha256sum build.log review.log wall-*.csv layers-*.csv quality-*.csv first/outputs.sha256 >checks.sha256
grep -q '^CAD3E_HAUSDORFF_CERT verdict=PASSED passed=1 ' first/run.log
date
