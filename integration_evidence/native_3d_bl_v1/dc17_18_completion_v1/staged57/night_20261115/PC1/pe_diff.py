import sys, re, glob
sys.path.insert(0, '/media/rausa/4TB/SU2_Versions/SU2_NativeIntegrated/integration_evidence/native_3d_bl_v1/dc17_18_completion_v1/staged57/night_20261115/CL7')
from cap_checks import stream_parts
case = sys.argv[1]
SKIP = {'rank', 'ranks'}
for path in sorted(glob.glob(case + '/rank_output/1/rank.*/stdout')):
    rank = path.split('/')[-2]
    event = 1; prev_event_line = False; stage = {}; bounds = {}
    for line in stream_parts(path):
        is_final = line.startswith('NATIVE3D_TIMER root=remesh boundary=final')
        if is_final: prev_event_line = True
        elif prev_event_line and line.startswith(('NATIVE3D_STAGE', 'NATIVE3D_TIMER')):
            event += 1; prev_event_line = False
        if line.startswith('NATIVE3D_STAGE '):
            f = dict(re.findall(r'(\w+)=(\S+)', line))
            if f.get('stage') in ('construction_entry', 'quality_entry'):
                stage.setdefault((event, f['stage']), f)
        if line.startswith('NATIVE3D_TIMER root=remesh'):
            f = dict(re.findall(r'(\w+)=(\S+)', line))
            if f.get('phase') != 'construction': continue
            lst = bounds.setdefault(event, [])
            if not lst or lst[-1][0] != f['boundary']: lst.append((f['boundary'], {}))
            try: lst[-1][1][f.get('operation')] = float(f.get('exclusive_seconds', 0))
            except ValueError: pass
    for ev in range(1, 5):
        a, b = stage.get((ev, 'construction_entry')), stage.get((ev, 'quality_entry'))
        if not a or not b: print(rank, ev, 'missing'); continue
        diffs = {}
        for k in b:
            if k in SKIP: continue
            try: x, y = float(a.get(k, 'nan')), float(b[k])
            except ValueError: continue
            if x == x and x != y: diffs[k] = round(y - x, 3)
        lst = bounds.get(ev, [])
        names = [n for n, _ in lst]
        td = {}
        if 'construction_entry' in names:
            i = names.index('construction_entry')
            if i + 1 < len(lst):
                ta, tb = lst[i][1], lst[i + 1][1]
                td = {o: round(tb[o] - ta.get(o, 0), 2) for o in tb if abs(tb[o] - ta.get(o, 0)) > 0.05}
                td['next'] = lst[i + 1][0]
        print(rank, 'ev', ev, 'cells', b.get('cells'), diffs)
        print('    timers', td)
