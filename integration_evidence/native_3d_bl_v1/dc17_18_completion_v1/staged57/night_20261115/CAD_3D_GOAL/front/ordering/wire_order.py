"""Inject the shared advancing order into a private copy and validate all call counts."""
from pathlib import Path
import sys
assert __debug__
root=Path(sys.argv[1])
dst=Path(sys.argv[2])
local=Path('Common/src/adaptation/native_local')
def read(name):return (root/local/name).read_text()
def save(name):
    (dst/local).mkdir(parents=True,exist_ok=True)
    (dst/local/name).write_text(s)
def edit(a,b,n=1):
    global s
    assert s.count(a)==n,(a,n,s.count(a))
    s=s.replace(a,b)
motion='CNativeLocalBLMotion.inc'
s=read(motion)
edit('static bool AdvanceTriangle(',Path('sequence.inc').read_text()+'\nstatic bool AdvanceTriangle(')
edit('unsigned layer, const std::vector<unsigned>& order,','unsigned layer, const AdvanceSchedule& schedule,')
edit('return std::make_pair(layer == 1 ? 0. : height[v] + 0.5 * step[v], order[v]);',
     'return schedule.Key(layer, v, height[v] + .5 * step[v]);')
save(motion)
sections='CNativeLocalBLSections.inc'
s=read(sections)
edit('  const std::vector<unsigned>& order;','  const AdvanceSchedule& schedule;')
edit('return std::make_pair(base + .5 * step, order[v]);','return schedule.Key(k, v, base + .5 * step);')
save(sections)
bl='CNativeLocalBL3D.cpp'
s=read(bl)
edit('  const auto order = FirstAdvanceOrder(wall, frame, v_tris, next_step, options.first_height_tolerance);',
     '''  const auto order = FirstAdvanceOrder(wall, frame, v_tris, next_step, options.first_height_tolerance);
  AdvanceSchedule schedule{order};''')
edit('AdvanceTriangle(t, layer, order,','AdvanceTriangle(t, layer, schedule,',3)
edit('front::Sections phase{wall, frame, specs, stations, order,','front::Sections phase{wall, frame, specs, stations, schedule,')
trigger = '        if (!AdvanceTriangle(t, layer, schedule, height_so_far, actual_step, bot, top, act, layer_tets, cnt)) {'
edit(trigger+chr(10)+'''          for (int k = 0; k < 3; ++k) {
            if (step_active[t[k]]) {''',trigger+chr(10)+'''          const auto keep = schedule.Recover(layer, t, front, v_tris, step_active, height_so_far, actual_step, cand_top);
          for (int k = 0; k < 3; ++k) {
            if (step_active[t[k]] && !keep[k]) {''')
save(bl)
