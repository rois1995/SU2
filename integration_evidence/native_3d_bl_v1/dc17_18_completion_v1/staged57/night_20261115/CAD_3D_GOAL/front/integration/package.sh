set -eu
g=$(realpath "$1")
cat fixed.sha256 >bases.sha256
(cd "$g"
 for path in goal_fans2/receipt.list goal_fans3/receipt.list;do
   (cd "${path%/*}";sha256sum --quiet -c receipt.list)
   sha256sum "$path"
 done
 for d in goal_iges2-1 goal_iges2-2 goal_crm2-1 goal_crm2-2; do
   sha256sum "goal_sections1/$d/verified.sha256"
 done) |sed 's@  goal_@  ../goal_@g' >>bases.sha256
sha256sum *.py package.sh fixed.sha256 bases.sha256 clear.sge >pin.sha256
