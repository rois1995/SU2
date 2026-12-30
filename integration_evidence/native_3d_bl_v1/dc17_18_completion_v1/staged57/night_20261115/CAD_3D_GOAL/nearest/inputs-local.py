"""Check source anchors before the remote build, using the local production files."""
from pathlib import Path
import ast,hashlib,sys
assert __debug__
root=Path.cwd()
src=Path(sys.argv[1])/"Common/src/adaptation"
def read(name, digest):
    data = (src / name).read_bytes()
    assert hashlib.sha256(data).hexdigest()==digest
    return data.decode()
def insert(text,target,added):
    assert text.count(target)==1,target
    return text.replace(target,added+"\n"+target)
for p in root.glob("*.py"):
    ast.parse(p.read_text())
s=Path("build.py").read_text()
exec(s[s.index("name = 'CNativeCADReference3D"):s.index("link = shlex.split")])
assert unit.count('int main(')==1 and unit.count('auto dist_to_mesh =')==1
assert 'cost.' not in unit[unit.index('int main('):]
print(len(unit),hashlib.sha256(unit.encode()).hexdigest())
