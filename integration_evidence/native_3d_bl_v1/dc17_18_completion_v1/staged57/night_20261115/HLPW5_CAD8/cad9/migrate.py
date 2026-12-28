"""Build the two-rank comparison using the measured cut and the same production patch object."""
from pathlib import Path
src = Path("../pair1/partition.py").read_text()
site = '(work/"aft_mpi.inc").write_text(body)'
assert src.count(site)==1
src = src.replace(site, """start = body.index("  const auto baseline")
stop = body.index("    const double seconds",start)
body=body[:start]+Path("migration.inc").read_text()+"\\n"+body[stop:]
""" + site)
exec(compile(src,"partition.py","exec"))
