#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
date
python3 -B small.py
root=$1
tmp=$(mktemp -d "$PWD/import.XXXXXXXX")
for d in goal_iges3 goal_crm3;do
  orig="$root/$d"
  (cd "$orig";sha256sum --quiet -c report.sha256;cd replay;sha256sum --quiet -c report.sha256)
  job=$(cat "$orig/submit.log")
  clone="$tmp/$d"
  mkdir -p "$clone/replay"
  for f in account.log submit.log receipt.list history.csv run.log transfer.csv resources.csv layers-*.csv census-*.csv outer-*.csv;do
    for p in "$orig"/$f;do ln -s "$p" "$clone/";done
  done
  for f in quality-1 quality-2;do
    mkdir "$clone/$f"
    for p in "$orig/$f"/*.csv "$orig/$f"/analysis.sha256;do
      if [[ ${p##*/} != comparison.csv ]];then ln -s "$p" "$clone/$f";fi
    done
  done
  for f in results.sha256 inputs.sha256;do ln -s "$orig/$f" "$clone/";done
  for f in receipt.list results.sha256 start.sha256 ledger.log history.csv check.log transfer.csv;do
    ln -s "$orig/replay/$f" "$clone/replay/"
  done
  mkdir "$clone/replay/quality-1"
  ln -s "$orig/replay/quality-1/analysis.sha256" "$clone/replay/quality-1/"
  python3 -B "$root/paired/adaptive/analyze.py" "$clone" "$job"
  python3 -B "$root/paired/adaptive/pair.py" "$clone"
  for p in cycle.csv severity.csv fronts.csv quality-{1,2}/comparison.csv replay/reproduction.csv;do cmp "$orig/$p" "$clone/$p";done
  echo "verified $d"
done
