#!/bin/bash
set -euo pipefail
export OMP_NUM_THREADS=1 MKL_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
date; uptime; free -h
sha256sum --quiet -c phase.sha256
(cd "$1"; sha256sum --quiet -c "$OLDPWD/deps.sha256")
python3 -Bu capacity.py "$@"
date
