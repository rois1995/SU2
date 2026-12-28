"""Stage checks for a changed second-event target on the recorded M6 CFD state."""
from pathlib import Path
import re
from audit_heights import audit

assert __debug__
previous = Path("../goal_heights1/second")
changes = audit(Path("."), None, previous, "second")
for _, key, a, b in changes:
    print("Changed vs 689547", key, a, b)
log = Path("second/run.log").read_text()


def line(prefix, text=log):
    row, = [r for r in text.splitlines() if r.startswith(prefix + " ")]
    print(row)
    return dict(re.findall(r"(\w+)=([^ ]+)", row))


ev = line("BL15B_SOLVE")
c2 = line("BL15C_C2")
old = line("BL15B_SOLVE", (previous/"stages.log").read_text())
assert ev["alpha"] == c2["alpha"] and float(ev["alpha"]) > float(old["alpha"])
assert ev["target"] == old["target"] == c2["target"] == "500000"
assert ev["floor_exceeded"] == "0" and abs(float(ev["pred_tot"])-500000) <= 500
assert ev["c_bl_post"] == c2["c_bl_varh0"]
assert float(c2["c_bl_varh0"]) < float(c2["c_bl_const"])
assert float(c2["avg_rows_varh0"]) < float(c2["avg_rows_const"])
real = line("BL15C_C3_REAL")
print("Predicted points", ev["pred_tot"], "actual", int(real["glob_bl"])+int(real["glob_outer"]))
cert = line("CAD3E_HAUSDORFF_CERT")
assert cert["verdict"] == "PASSED" and cert["passed"] == "1"
assert float(cert["tol"]) == 1.e-4 and cert["faces_cov"] == "8/8"
assert float(cert["m2s_max"]) <= 1.e-4 and float(cert["s2m_sampled_max"]) <= 1.e-4
assert all(cert[k]=="0" for k in ("m2s_fail","s2m_fail","m2s_unproven","s2m_unproven","occt_exc","depth_exh","failed_proj"))
bl = line("NATIVE3D_LOCAL_BL stage=0")
assert bl["h9_faces"] == cert["m2s_tris"]
assert "Stopped at the recorded projection and CAD audit." in log and "Mesh replaced in " not in log
