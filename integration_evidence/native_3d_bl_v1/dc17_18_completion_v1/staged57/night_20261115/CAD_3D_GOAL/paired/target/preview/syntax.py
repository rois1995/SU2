"""Use the stored single-core build flags for a disposable copy of the three changed translation units."""
from pathlib import Path
import sys,shlex,json,subprocess
build=Path(sys.argv[1])
units=['Common/src/CConfig.cpp','SU2_CFD/src/drivers/CSinglezoneDriver.cpp',
       'UnitTests/SU2_CFD/drivers/CSinglezoneDriver_tests.cpp']
commands=json.loads((build/'compile_commands.json').read_text())
rc=0
for unit in units:
    item,=[c for c in commands if c['file']=='../../'+unit]
    cmd=shlex.split(item['command'])
    args=[]
    for arg in cmd[:cmd.index('-MD')]:
        if arg.startswith('-I../../'):arg='-I'+arg[8:]
        elif arg.startswith('-I') and not arg.startswith('-I/'):arg='-I'+str(build/arg[2:])
        if not arg.startswith(('-fdiagnostics-color','-O','-g')):args.append(arg)
    name=Path(unit).name
    print(unit,flush=True)
    with open(name+'.syntax','w') as stream:
        result=subprocess.run(['/usr/bin/time','-v',*args,'-fsyntax-only','-fmax-errors=6',unit],
                              stdout=stream,stderr=subprocess.STDOUT)
        rc|=result.returncode
    print(result.returncode,flush=True)
raise SystemExit(rc)
