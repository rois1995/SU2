"""Use unbound row ledger, bound census, and independent final station audit."""
def instrument(dest,here,revise):
    from pathlib import Path
    from shutil import copyfile
    def load(f):
        return (dest/f).read_text()
    for f in ('measured.inc','station.inc'):
        copyfile(here/f,dest/f)
    revise('station.inc',('const BLExtrusionResult& x) const {','const BLExtrusionResult& x, bool final) const {'),
           ('<< study::tag << " regular="','<< study::tag << " final=" << final << " regular="'))
    revise('rays.inc',('  unsigned j, n;','  Vec3 axis;\n  unsigned j, n;'))
    revise('census.inc',('struct Census {','struct Census {\n  std::unordered_set<Id> supports;'),
           ('    r.j = shape.minimum_scaled_jacobian;',"""    r.j = shape.minimum_scaled_jacobian;
    if (r.q < .25*MinimumMeanRatio || r.j < .25*MinimumScaledJacobian)
      for (const auto& n : v) supports.insert(n.id);"""),
           ('        const auto d = Sub(v[i].p, v[j].p);',"""        if (r.role[index]==4 && r.length[index] > MaximumMetricEdge)
          supports.insert(r.station[i] < r.station[j] ? r.v[i] : r.v[j]);
        const auto d = Sub(v[i].p, v[j].p);"""))
    revise('census.inc',(('  void Retained(', '    data.close();'), '  void Close(size_t layers,size_t outer,int rank) {\n'),
           (('        for (auto member :', '        count += t.count;'),'''        if (t.count != original[k].count-retired[k].count+inserted[k].count)
          throw std::logic_error("Changed BL row cardinality");
'''),('layers.size()', 'layers'),('outer.size()', 'outer'),('Census census;',''))
    revise('exterior.inc',('const std::string& tag) {','const std::string& tag, const BLProtectionState* protect = nullptr) {'),
           ('  for (const auto& entry : cells) {','''  size_t count = 0;
  for (const auto& entry : cells) {
    if (protect && protect->IsProtectedCell(entry.first)) continue;
    ++count;'''),('tally.add(all, cells.size());','tally.add(all,count);'))
    # The engine calls the original three-argument function. Keep that ABI.
    with (dest/'exterior.inc').open('a') as f:
        f.write('void AuditExterior(const Owned& cells,int rank,const std::string& tag) { AuditExterior(cells,rank,tag,nullptr); }\n')
    revise('exterior.inc',('protect = nullptr','protect'))
    declaration="void AuditFinal(World&, const Owned&, const WallSurfaceMesh&, const BLWallFrame&, const std::vector<BLWallSpec>&, const BLExtrusionResult&, const BLRowChanges&, const BLProtectionState&, bool);"
    call='bl::AuditFinal(workers, working, wall, frame, specs, extrusion, changes, protection, '
    revise('sections.py',
           ('void AuditFinal(const Owned&, const std::vector<BLWallSpec>&, const Owned&, int);',declaration),
           ('    run=insert(run,\'    extrusion = {};\'', "    run=insert(run,'    const double t_h8 = workers.seconds() - t_h8_0;', '    "+call+"false);')\n    run=insert(run,'    extrusion = {};'"),
           (('      bl::AuditExterior(outer_cells, workers.rank, "outer-after-" + event);\n      bl::AuditFinal', '      const auto peak'), '      '+call+'true);\n'),
           ('<< " merged=" << fused.points','<< " stars=" << extrusion.stellar_points << " merged=" << fused.points'),
           ('study::Ray{j,arc.intervals','study::Ray{phase.sites.at(arc.PointId(j)).normal,j,arc.intervals'),
           (("    rows=insert(rows,'  std::array<Tensor, 3> original,", "    rows=insert(rows,'      check.Count(measured);"), """    rows=insert(rows,'struct Vertex {',inc('station') + inc('census'))
    core=once(core,'#include "CNativeLocalBLQuality.inc"','#include "CNativeLocalBLQuality.inc"\\n'+inc('measured'))
"""),("    rows+=inc('diagnostic')","    start=insert(start,'#include <fstream>', '#include <sstream>')"))
    total='    return after[:, 5].sum() + count[5], count[0] + got[-1]'
    revise('check.py',(total,'''    # Recombination is an intermediate checkpoint. Strict acceptance uses the joined coordinates.
    actual=np.zeros((258,6),dtype=np.int64)
    for rank in range(6):
        final=np.loadtxt(f"census-{event}-{rank}.csv",delimiter=",",ndmin=2)
        keys=final[:,0].astype(int)
        assert np.array_equal(keys,np.unique(keys))
        actual[keys]+=final[:,1:7].astype(np.int64)
    assert np.array_equal(actual[:256,0],after[:,0])
    assert np.array_equal(actual[256:].sum(axis=0),count)
    final=actual.sum(axis=0)
    assert tuple(final[[0,4,3,5]])==tuple(int(b[k]) for k in ("final_cells","strict_shape","strict_large","strict_rejected"))
    assert int(b["final_layers"])==got[-1] and int(b["final_layer_rejected"])==actual[:256,5].sum()
    print("bound final",final)
    return final[5],final[0]'''))
    revise('check_fixture.py',('            for tag in ("before", "after"):','''            Path(f"census-1-{r}.csv").write_text("1,8,0,0,0,0,0,1\\n257,7,0,0,1,0,1,2\\n")
            for tag in ("before", "after"):'''),
          ('row_unmeasured="0", bl_tets=48)) == (12, 90)','''row_unmeasured="0", bl_tets=48, final_layers=48, final_layer_rejected=0,
                              final_cells=90, strict_shape=0, strict_large=6, strict_rejected=6)) == (6, 90)'''))
    if (dest/'m6_check.py').exists():
        revise('m6_check.py',('r["row_bad_after"] == r["row_unmeasured"]','r["strict_rejected"] == r["row_unmeasured"]'),
               ('"BL quality gate"','"Bound BL and exterior quality gate"'),('Exterior quality needs separate proof','Joint census passed'))
    revise('reconcile.py',('    bad,size=check.totals(event,b)','''    progress=check.rows(source.replace("BL_PROGRESSION stage=","\\nBL_PROGRESSION stage="),"BL_PROGRESSION stage=")
    probes=[r for r in progress if int(r["stage"])==event]
    assert [int(r["final"]) for r in probes]==[0,1]
    if any(r["ok"]!="1" for r in probes):issues.append(("station",event,probes))
    bad,size=check.totals(event,b)'''))
