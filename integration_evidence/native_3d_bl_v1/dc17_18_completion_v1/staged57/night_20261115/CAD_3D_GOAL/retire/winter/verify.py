"""Re-use the inventory and the tested link, ownership and inode checks on the signed subset."""
from pathlib import Path
assert __debug__
source=Path('../adaptive/inventory.py').read_text()
assert source.count('def inactive()')==1
script=source[:source.index('assert Path.cwd()==root')] + '''
assert Path.cwd()==root and sys.argv[1:] in ([],['archive'])
resume=True
''' + Path('manifest.py').read_text().split("if __name__==")[0] + '''
eligible={'goal_fans1/goal_crm2-1','goal_hproj1/second','goal_ortho1/hlp','goal_capvol2/offset','goal_fresh2'}
parents={d:(cold[d][0],cold[d][1]+'.sha256') for d in eligible}
targets={d+'/'+cold[d][2] for d in eligible}
assert len(records)==len(targets)==5
''' + source[source.index('assert targets=='):]
script=script.replace('for row in sys.stdin', 'for row in '+repr(Path('subset.sha256').read_text().splitlines()))
compile(script,'subset.py','exec')
print(script,end='')
