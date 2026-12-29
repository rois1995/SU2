"""Form a private replay from the archived driver and the projected location of a CAD witness."""
from pathlib import Path
import hashlib
import subprocess
import tempfile

assert __debug__
def read_input(name, digest):
    data = Path(name).read_bytes()
    assert hashlib.sha256(data).hexdigest() == digest
    return data

with tempfile.TemporaryDirectory() as work:
    source = Path(work) / "cavity.inc"
    source.write_bytes(read_input("cavity.inc", "d7ff8640bd1d3c0922a049ca790b45c1510622d7176f57da4286863fcd31387a"))
    subprocess.run(["patch", "-p1", "--fuzz=0", "-i", str(Path("target_check.patch").resolve())], cwd=work, check=True)
    s = read_input("cavity.py", "eb33c6bf055a7c20e55e9084ded280dbb42c64887b42302e823ff2faeaaeb131").decode()
    s = s.replace('Path("cavity.inc").read_text()', 'private_input')
    private_input = source.read_text()
    prefix, end = s.split('exec(main)')
    assert not end.strip()
    exec(prefix)
    entry = '    unit=local.parent/"replay.cpp"'
    change = '    subprocess.run(["patch","-p1","--fuzz=0","-i",str(root/"targeted.patch")],cwd=private,check=True)'
    exec(once(main, entry, change + '\n' + entry))
