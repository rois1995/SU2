#!/bin/bash
# Read-only sensitivity check. Reuse the per-disk sampler and include every wall triangle.
set -euo pipefail
set -o noclobber
ulimit -c 0
ulimit -v $((19073*1024))
cd "$WP/m6second/m6free/witness"
sha256sum --quiet -c outputs.sha256
test "$(wc -l <changed.dat)" = 15833
mkdir dense
cd dense
sha256sum ../changed.dat "$WP"/{m6_seven_dense.sh,curve_probe.sh,AileM6_with_thick_TE.igs,m6-interface.in,aftplans/m6_dense.cpp} >input.sha256
sed -e 's/intervals=96/intervals=24/' -e 's/4753/325/' \
    -e 's/max48_mm/max12_mm/' -e 's/max96_mm/max24_mm/' \
    -e 's/if (!tag) continue;/if (tag!=rows+1) return 9;/' \
    -e 's/rows==12/rows==15833/' "$WP/aftplans/m6_dense.cpp" >full_cert.cpp
{ head -6 "$WP/m6-interface.in"
  awk 'NF != 9 {exit 1} {print NR,1,1,$0}' ../changed.dat
} >all.in
bash "$WP/curve_probe.sh" full_cert >build.log 2>&1
sha256sum full_cert full_cert.cpp all.in >run.sha256
/usr/bin/time -v timeout -k 15 3600 ./full_cert "$WP/AileM6_with_thick_TE.igs" all.in >rows.log 2>receipt.log
sha256sum --quiet -c input.sha256
sha256sum --quiet -c run.sha256
awk -F '[ =]' '/^dense / {
  if ($2!=++n || $6!=325) exit 2
  points+=$6
  if ($12>peak) {peak=$12; row=$2-1}
  if (($12>0.1)!=($14>0.1)) disagree++
  if ($12>0.1) {above++; print "exceeds", $0}
  if ($10>0.1) coarse++
  if ($12>0.09) near++
}
END {
  if (n!=15833 || points!=5145725) exit 3
  print "tris",n,"samples",points,"above90pct",near+0,"over12",coarse+0,"over24",above+0,"disagree",disagree+0,"max_mm",peak,"row",row
}' rows.log >summary.log
tail -3 summary.log
sha256sum rows.log summary.log >>run.sha256
