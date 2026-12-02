#!/bin/bash
# Wait for CL9, run its finish checks, then the rest of the ZR1 scoped standing set (one owned heavy job at a time).
cd "$(dirname "$0")"
while systemctl --user is-active --quiet su2-cl9-zr1; do sleep 30; done
echo "$(date '+%F %T') CL9 unit ended: $(systemctl --user show su2-cl9-zr1 -p Result 2>/dev/null)"
(cd ../CL9 && nice -n 19 python3 -B finish_cl9.py > finish_cl9.log 2>&1; echo "$(date '+%F %T') finish_cl9 rc=$?")
(cd ../CL9 && nice -n 19 python3 -B cap_checks.py run --zr1 > cap_checks_zr1.log 2>&1; echo "$(date '+%F %T') cap_checks rc=$?")
echo "$(date '+%F %T') START scoped rerun"
systemd-run --user --wait --collect --unit=su2-zr1-scoped692b --working-directory="$PWD" /usr/bin/nice -n 19 python3 -B run_controls_runtime.py 692
echo "$(date '+%F %T') END scoped rerun rc=$?"
echo "$(date '+%F %T') CHAIN DONE"
