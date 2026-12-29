"""Generate the private budget comparison from the verified 689564 launcher."""
from pathlib import Path
import hashlib

original = Path("coordinate.sge").read_bytes()
assert __debug__ and hashlib.sha256(original).hexdigest()=="fe2e7d1ed266fa0770dba8d57cc2815404f5ba4313f172e6595b184cd56502d3"
job = original.decode()
for old, new in [
    ("cad3d_joint","cad3d_budget"),
    ("coordinate.sge candidate.sha256","*.sge candidate.sha256 ../goal_coordinate3/first/outputs.sha256"),
    ("build_coordinate.py","build_budget.py"),
    ("  cmp input.bin ../../goal_coordinate2/first/input.bin\n  cmp initial.native_ref ../../goal_coordinate2/first/initial.native_ref",
     """  (cd ../../goal_coordinate3/first; sha256sum -c <(grep -E '  (input.bin|initial.native_ref|source.csv)$' outputs.sha256))
  cmp control.bin ../../goal_coordinate3/first/input.bin
  cmp initial.native_ref ../../goal_coordinate3/first/initial.native_ref
  test -s raw.bin && test -s input.bin || exit 4
  if test -s source.csv; then cmp source.csv ../../goal_coordinate3/first/source.csv; fi
  grep -q '^BL15B_SOLVE target=500000 ' run.log""")]:
    assert job.count(old)==1,old
    job=job.replace(old,new)
with Path("budget.sge").open("x") as f:
    f.write(job)
