"""Re-run the unchanged 689653 driver with the new one-owner pre-BL volume and check the owner conversion."""
import hashlib
from pathlib import Path
assert __debug__
def read(path,digest):
    data=Path(path).read_bytes()
    assert hashlib.sha256(data).hexdigest()==digest
    return data.decode()

def change(text,old,new):
    assert text.count(old)==1,old
    return text.replace(old,new)

job=read("run.sh","066a5d66efd8bd28558e30eb74380f00acd4814a9968bfa239382219b310e256")
check=read("check_collar.py","2f0962e40f988ec7ebd2c485bf091d738a6a5d1280d14339f96afaf3741f54f4")
job=change(job,"m6_elastic","m6_rebuilt")
job=change(job,"(cd ../goal_envelope1/first; nice -n19 sha256sum --quiet -c outputs.sha256)",'''(cd ../goal_compact1
echo '7df8295c86d246d6f2c1f37d1f317c3d5db97a8f2c9db20feb0b18351ff4388c  results.sha256' | sha256sum --quiet -c -
nice -n19 sha256sum --quiet -c results.sha256
grep -q '^JOINT_SURFACE stage=final .*passed=1 ' run.log)''')
job=change(job,"../goal_envelope1/first/outputs.sha256 run.sh","../goal_compact1/results.sha256 ../goal_compact1/rebuilt.bin run.sh rebuilt.sge")
job=change(job,"../../goal_envelope1/first/prebl.bin","../../goal_compact1/rebuilt.bin")
job=change(job,'  cmp prebl.bin "$SU2_NATIVE_PREBL_LOAD"','  nice -n19 python3 -B ../partition.py "$SU2_NATIVE_PREBL_LOAD" prebl.bin | tee partition.log')
job=change(job,'check_collar.py ..','check_rebuilt.py ..')
job=change(job,'wall-*.csv layers-*.csv','first/partition.log wall-*.csv layers-*.csv')
check=change(check,'assert Path("first/prebl.bin").read_bytes()==Path("../goal_envelope1/first/prebl.bin").read_bytes()',
             'assert "same points, cells and geometry" in Path("first/partition.log").read_text()')
for file,source in (("rebuilt.sge",job),("check_rebuilt.py",check)):
    with open(file,"x") as f: f.write(source)
