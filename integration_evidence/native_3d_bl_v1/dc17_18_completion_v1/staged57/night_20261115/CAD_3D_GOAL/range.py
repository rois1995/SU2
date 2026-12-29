"""Check the near-face filter against every recorded decision in the saved STEP replay."""
import hashlib
from pathlib import Path

program=Path("sheet.py").read_text()
assert __debug__ and hashlib.sha256(program.encode()).hexdigest()=="da46d5a4cc4fad4ec4813b19d3d3b75e3483dfe3e208dde35c813f8de0bef382"
exec(compile(program[:program.index('exec(once(main,')],"sheet.py","exec"))
main=once(main,'shutil.copytree(src/"native_local",local)','shutil.copytree(src,local.parent)')
main=once(main,'"sheet.patch"','"joined.patch"')
main=once(main,'distributed((src/', 'distributed((local.parent/')
exec(once(main,"instrument(path.read_text())","record(path.read_text())"))
