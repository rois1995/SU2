#!/bin/bash
# In the staged continuous run, before submitting events.sge.
set -euo pipefail
test ! -e submit.log && test ! -e rebuild.log || exit 1
sha256sum --quiet -c pin.sha256 -c inputs.sha256
(cd ../goal_iges3;sha256sum --quiet -c inputs.sha256 -c receipt.list)
cmp template.log ../goal_iges3/template.log
python3 -B - <<'PY' >rebuild.log
import hashlib
from pathlib import Path
import re
assert __debug__
def compare(root):
    data=(root/'observe_cfd').read_bytes()
    strings=re.findall(rb'goal_(?:crm3|iges3)/tmp\w+/[^\0]+\0+',data)
    assert len(strings)==3
    for s in strings:
        assert s.startswith(root.name.encode()+b'/')
    print(root,hashlib.sha256(data).hexdigest(),len(data),strings)
    normalized=re.sub(rb'goal_(?:crm3|iges3)/tmp\w+/([^\0]+)\0+',rb'folder/\1\0',data)
    print('excluding temporary directories and their string padding',hashlib.sha256(normalized).hexdigest())
    return normalized
assert compare(Path.cwd())==compare(Path('../goal_iges3'))
PY
cat rebuild.log
cp --no-clobber inputs.sha256 built.txt
cp ../goal_iges3/observe_cfd same.tmp
cmp same.tmp ../goal_iges3/observe_cfd
mv same.tmp observe_cfd
{ sha256sum observe_cfd; tail -n +2 built.txt; sha256sum built.txt rebuild.log; } >live.tmp
sha256sum --quiet -c live.tmp
mv live.tmp inputs.sha256
cmp observe_cfd ../goal_iges3/observe_cfd
sha256sum observe_cfd
