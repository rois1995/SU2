"""Link against the measurement and predicates of the same frozen study."""
from pathlib import Path
src=Path("../goal_stitch1/build.py").read_text()
assert src.count('text=text[:text.index("struct Trial {")')==1
start=src.index('text=text[:text.index("struct Trial {")')
end=src.index('src=home/')
src=src[:start]+'''text=text[:text.index("namespace offline {")]+Path("terminal.inc").read_text()
'''+src[end:]
exec(compile(src,"study.py","exec"))
