"""Restrict archival to superseded intermediate products recorded in earlier receipts."""
from pathlib import Path
assert __debug__
cold={
 'goal_qualified1':('cad_step.o689938','results','after.bin interior-0.bin outer.bin'),
 'goal_integral2':('cad_integral.o690032','results','after.bin interior-0.bin outer.bin'),
 'goal_fans1/goal_crm2-1':('../cad_section.o690239','raw','after.bin'),
 'goal_fans3/goal_crm2-1':('../cad_section.o690273','raw','after.bin'),
 'goal_hproj1/second':('../cad3d_hproj.o689557','outputs','after_h9.bin'),
 'goal_heights1/fixed':('../cad3d_heights.o689547','outputs','after_h9.bin'),
 'goal_sheet1':('cad3d_sheet.o689619','results','early.bin'),
 'goal_ortho1/hlp':('../cad_foot.o690095','results','result.bin'),
 'goal_directed1':('cad3d_directed.o689645','results','result.bin'),
 'goal_fresh2':('cad3d_direct.o689823','results','prebl.bin'),
 'goal_traceends2':('cad3d_direct.o689905','results','prebl.bin'),
 'goal_capvol2/offset':('../cad_bridge.o690164','sections','section-2.npz')
}
if __name__=='__main__':
    for d,(entry,manifest,items) in cold.items():
        assert (Path(d)/entry).is_file()
        lines=(Path(d)/(manifest+'.sha256')).read_text().splitlines()
        for item in items.split():
            digest,=(line.split()[0] for line in lines if line.endswith('  '+item))
            assert len(digest)==64
            print(digest+'  '+d+'/'+item)
