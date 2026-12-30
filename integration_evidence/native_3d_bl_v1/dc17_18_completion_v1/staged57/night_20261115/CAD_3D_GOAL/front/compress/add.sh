#!/bin/bash
set -euo pipefail
where=$(realpath "$(dirname "$0")")
root=$(realpath "$1")
dest=$(realpath -m "$2")
src=$(realpath "$3")
prior=$(realpath "$4")
g=$(realpath "$5")
mkdir "$dest"
cp "$root"/{*.py,*.inc,*.sge,package.sh} "$where"/end.inc "$dest"
cd "$dest"
python3 -B "$where/add.py"
if [[ -f observe.py ]];then python3 -B observe.py "$src" "$prior"
else python3 -B assemble.py "$src/Common/src/adaptation/native_local" "$prior"
fi
sha256sum grow.cpp >driver.sha256
bash package.sh "$g"
sha256sum --quiet -c pin.sha256 -c driver.sha256
