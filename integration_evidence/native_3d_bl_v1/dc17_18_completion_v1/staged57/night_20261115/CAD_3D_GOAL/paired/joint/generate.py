"""Rebase the signed M6/CRM observers on the public steady pre-adaptation target path."""
from pathlib import Path
import subprocess,sys,shutil
assert __debug__
here=Path(__file__).resolve().parent
base=Path(sys.argv[1]).resolve()
dest=Path(sys.argv[2]).resolve()
study=Path(sys.argv[3]).resolve()
driver='SU2_CFD/src/drivers/CSinglezoneDriver.cpp'
def verify(*files):
    for f in files:
        subprocess.run(['sha256sum','--quiet','-c',f],cwd=base,check=True)
verify('pin.sha256','dimensional.sha256')
assert base.name in ('goal_iges3','goal_crm3')
dest.mkdir()
shutil.copy(base/'dimensional.sha256',dest/'dimensional.sha256')
excluded={'replay_m6.py','restore.py','originals.sha256','template.log','isolate.sh'}
for listing in ('pin.sha256','dimensional.sha256'):
    for row in (base/listing).read_text().splitlines():
        _,name=row.split()
        assert name==Path(name).name
        if name not in excluded:shutil.copy(base/name,dest/name)
for name in ('restored.py','restored.inc','isolate.sh'):shutil.copy(here/name,dest/name)

def revise(name,*replacements):
    file=dest/name
    s=file.read_text()
    for before,after in replacements:
        if isinstance(before,tuple):
            a,b=before
            assert s.count(a)==s.count(b)==1,(name,a,s.count(a),b,s.count(b))
            before=s[s.index(a):s.index(b,s.index(a))] if b else s[s.index(a):]
        assert s.count(before)==1,(name,before,s.count(before))
        s=s.replace(before,after)
    file.write_text(s)

for name,option in [('run.cfg','WRT_ADAP_TARGET= YES'),('disk.cfg','ADAP_TARGET_FILENAME= donor.native_target')]:
    with (dest/name).open('a') as f:f.write('\n'+option+'\n')
revise('paired.py',(('"""One private binary','import hashlib'),'"""Read-only observation of the public restart and both remeshing units."""\n'),
       ('import restore\n',''),(('def dual(driver):','def stage(unit):'),'''def dual(driver):
    key='      native->SetBLWallH0Samples(std::move(samples));'
    assert 'SU2NativeSolvedTarget3D::Checkpoint' in driver
    return replacement(driver,key,Path('restored.inc').read_text()+key)

'''),
      ('!std::getenv("SU2_REPLAY_TRIAL")','config.GetAdap_Target_File() == "NONE"'))
revise('events.sge',('launch=()\n',''),(('  export SU2_REPLAY_TRIAL=1','fi\n(cd "$home";nice -n19 sha256sum --quiet -c pin.sha256 -c inputs.sha256)\ncase='),''),
       (('if [[ "$mode" == disk && "$case" == goal_crm1 ]];then','export SU2_NATIVE_BL_LAYER_DIAG=1'),
        'if [[ "$mode" == disk ]]; then nice -n19 sha256sum donor.native_target start.sha256 >inputs.sha256; fi\n'),
       (' "${launch[@]}"',''),('*.native_bl_base adapted_mesh','*.native_bl_base *.native_target adapted_mesh'),
       ('sha256sum --quiet -c pin.sha256 -c originals.sha256','sha256sum --quiet -c pin.sha256'))
revise('events.sge',('  nice -n19 /usr/bin/time -v python3 -Bu paired.py >build.log 2>&1 || { tail -45 build.log; exit 1; }',"""  if [[ $(cat origin.txt) == goal_iges1 ]]; then
    nice -n19 /usr/bin/time -v python3 -Bu paired.py >build.log 2>&1 || { tail -45 build.log; exit 1; }
  else
    # Identical instrumented units on the same candidate. Use the actual M6 binary.
    src=../goal_iges4
    (cd "$src"; nice -n19 sha256sum --quiet -c inputs.sha256 -c receipt.list -c pin.sha256)
    for f in template.log events.sge paired.py observe.py build_h8.py; do cmp "$f" "$src/$f";done
    nice -n19 python3 -Bu paired.py --sources >build.log
    cmp template.log build.log
    cp "$src/observe_cfd" .
    cmp observe_cfd "$src/observe_cfd"
    echo "using the signed M6 binary" >>build.log
  fi"""))
path=dest/'events.sge'
path.write_text(path.read_text().replace('goal_build7',study.name))
revise('reconcile.py',(('    evidence=check.rows(source.replace(\'WALL_INPUT rank=\'','print(\'unmet checks\',issues)'),
'''    from restored import check_target
    assert check_target()==len(check.state('restart.dat' if Path('restart.dat').exists() else 'restart_flow.dat'))
'''))
if base.name=='goal_iges3':
    revise('m6_check.py',(('    inputs = rows(text, "REPLAY_INPUT ")','    before = Path("../run.log").read_text()'),'''    from restored import check_fields
    assert check_fields("restart.dat")==expected_points
'''))
    revise('replay_current.py',('assert Path("target.bin").stat().st_size == len(xyz) * 16 * 8','assert Path("donor.native_target").stat().st_size > len(xyz)*6*8'))
else:
    revise('disk_check.py',(('    ranks = rows(text, "REPLAY_INPUT ")','    assert "Exit Success (SU2_CFD)" in text'),'''    from restored import check_fields
    assert check_fields("restart_flow.dat")==len(initial)
'''))
from post import instrument
instrument(dest,here,revise)
subprocess.run(['bash','-ec','bash -n isolate.sh; bash -n events.sge; bash -n quality.sh; STUDY="$1" python3 -B paired.py --sources >template.log; test "$(wc -l <template.log)" = 5; sha256sum *.inc *.py *.cfg *.sh *.sge *.txt *.sha256 template.log >pin.sha256; sha256sum --quiet -c pin.sha256','prepare',study],cwd=dest,check=True)
