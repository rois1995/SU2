"""Use the same HLPW5 replay as 689554. The surface and candidate selection stay unchanged."""
import hashlib
from pathlib import Path

src=Path("active.sge").read_bytes()
assert __debug__ and hashlib.sha256(src).hexdigest()=="e7643c949780c9d7665ce1a47c5b2e2f39f8795258ab900fc783c034f0a44f27"
job=src.decode()
for old,new in (("cad3d_active","cad3d_link"),
                ("active.sge wall_summary.awk replay_wall.inc active.patch build_active.py",
                 "bridge_trial.py active.sge bridge.sge wall_summary.awk replay_wall.inc bridge.patch volume_wall.patch"),
                ("-Bu build_active.py","-Bu build_wall.py")):
    assert job.count(old)==1
    job=job.replace(old,new)
with Path("volume_wall.patch").open("xb") as f:
    f.write(Path("bridge.patch").read_bytes())
with Path("bridge.sge").open("x") as f:
    f.write(job)
