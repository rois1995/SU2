"""One private binary, reusing the checked steady restart and the wall sample reader."""
import ast
import hashlib
from pathlib import Path
import sys
import growth
import restore
assert __debug__

def replacement(text,anchor,value):
    assert text.count(anchor)==1,anchor
    return text.replace(anchor,value)

def dual(driver):
    assert hashlib.sha256(driver.encode()).hexdigest()=='8acbaf663a70f76b8abf84978e6b9a23610e559e80cd42c64f0a4301e529e9be'
    hooks=[call for call in ast.walk(ast.parse(restore.driver()))
           if isinstance(call,ast.Call) and getattr(call.func,'id','')=='replace']
    assert len(hooks)==3
    _,sample,cycle=sorted(hooks,key=lambda x:x.lineno)
    data=ast.literal_eval(sample.args[1])
    driver=replacement(driver,'void PopulateBLWallH0Samples(',
                       'std::vector<std::array<double,16>> replay;\nvoid PopulateBLWallH0Samples(')
    driver=replacement(driver,'  if (!native3d) return;',
        '  if (!replay.empty()) {'+data+'    return;\n  }\n  if (!native3d) return;')
    initial,body=map(ast.literal_eval,cycle.args)
    body=replacement(body,'if (iCycle == 0) {','if (iCycle == 0 && std::getenv("SU2_REPLAY_TRIAL")) {')
    result=replacement(driver,initial,body)
    assert result.count('RunTimeLoop();')==driver.count('RunTimeLoop();')
    assert result.count('std::ifstream input("height-2-"')==1
    assert result.count('std::ifstream input("target.bin"')==1
    return '#include <cstdlib>\n'+result

def stage(unit):
    result=growth.instrument(unit)
    assert result.count('record(layer,')==12
    return result

def assemble():
    # Keep the existing observer hooks and its compiler and linker command lines.
    script=Path('observe.py').read_text()
    assert hashlib.sha256(script.encode()).hexdigest()=='eb55695b377d1943a0723f8c475270a7e7989c3d7765c779727c61f0b9cf72b1'
    import os
    study=Path(os.environ['STUDY'])
    digests={path:sha for sha,path in (r.split() for r in (study/'candidate.sha256').read_text().splitlines())}
    new=digests['Common/src/adaptation/native_engine3d/NativeRemeshRun.inc']
    script=replacement(script,'a58157f16c7450a84e0ead87047f59c04b8c41a47728bda91d52cec88ec37b4c',new)
    for name,old in [('CNativeLocalBL3D.cpp','6677c6f7a818f8fa783f020ec73f06ffc63821a62b9abc8d91b8fd008901163b'),
                     ('CNativeLocalBLRows.inc','f5d19aaa65a35becac944ab760de97e5bbbb74d609112bd165bd9296ca90c8bc')]:
        script=replacement(script,old,digests['Common/src/adaptation/native_local/'+name])
    script=replacement(script,'pre_has_bl ? "2" : "1"',
                       'pre_has_bl && !std::getenv("SU2_REPLAY_TRIAL") ? "2" : "1"')
    save = "    (tmp/'NativeRemeshRun.inc').write_text(run)"
    script=replacement(script,save,"    run = insert(run, '      protection = std::move(ms.stitch.protection);', Path('columns.inc').read_text())\n    from sections import overlay\n    engine,run,bl,rows = overlay(engine,run,stage(bl),rows,insert)\n"+save)
    script=replacement(script,'    if sys.argv[1:]:',"""    drv='../../../SU2_CFD/src/drivers/CSinglezoneDriver.cpp'
    driver=dual((build.parent/'src/SU2_CFD/src/drivers/CSinglezoneDriver.cpp').read_text())
    for name,value in [('engine',engine),('driver',driver),('bl',bl),('rows',rows),('run',run)]:
        print(name,hashlib.sha256(value.encode()).hexdigest())
    if sys.argv[1:]:""")
    script=replacement(script,'compile_copy(local, bl, tmp)]','compile_copy(local, bl, tmp), compile_copy(drv, driver, tmp)]')
    exec(compile(script,'observe.py','exec'),{'dual':dual,'stage':stage,'hashlib':hashlib})

if __name__=='__main__':
    if len(sys.argv)==3 and sys.argv[1]=='--check':
        root=Path(sys.argv[2])
        for rel,edit in [('SU2_CFD/src/drivers/CSinglezoneDriver.cpp',dual),
                         ('Common/src/adaptation/native_local/CNativeLocalBL3D.cpp',stage)]:
            data=edit((root/rel).read_text())
            print(rel,hashlib.sha256(data.encode()).hexdigest())
    else:
        assemble()
