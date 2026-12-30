"""One differential comparison per query, also on exterior samples excluded from the histogram."""
from pathlib import Path
from transform import apply,replace

def pair(old):
    new=apply(old)
    original=old[old.index('  auto dist_to_mesh ='):old.index('  // P0.4: Adaptive UV domain-covering')]
    original=original.replace('dist_to_mesh','scan').replace('grid.','reference.')
    new=replace(new,'struct VertexRecord {',Path('stress.inc').read_text()+'\nstruct VertexRecord {')
    new=replace(new,'  int last_face_hint = -1;','  audit.begin=MPI_Wtime();\n  int last_face_hint = -1;')
    new=replace(new,'  cert.mesh_exceeding_tol = size_t(glob_m_exceed);',
                '  audit.forward=MPI_Wtime()-audit.begin;\n  cert.mesh_exceeding_tol = size_t(glob_m_exceed);')
    new=replace(new,'  cert.ref_deflection = glob_ref_defl;',
                '  audit.reverse=MPI_Wtime()-audit.begin-audit.forward;\n  cert.ref_deflection = glob_ref_defl;')
    new=replace(new,'  for (auto& entry : grid) {','''  std::map<uint64_t, std::vector<uint32_t>> reference;
  for (const auto& entry : grid) reference.emplace(entry.first, entry.second.ids);
  const double start_tree=MPI_Wtime();
  for (auto& entry : grid) {''')
    new=replace(new,'    bucket.Build(tri_boxes, 0, bucket.ids.size());\n  }','''    bucket.Build(tri_boxes, 0, bucket.ids.size());
    audit.indices+=bucket.ids.size();
    audit.largest=std::max(audit.largest,bucket.ids.size());
    audit.bytes+=bucket.tree.capacity()*sizeof(WallBucket::Node);
  }
  audit.build=MPI_Wtime()-start_tree;''')
    new=replace(new,'  auto dist_to_mesh =',original+'  auto indexed =')
    new=replace(new,'  // P0.4: Adaptive UV domain-covering', '''  auto dist_to_mesh = [&](Point q, int* nearest=nullptr) {
    int a=-1,b=-1;
    const auto t=MPI_Wtime();
    const double d=scan(q,&a);
    const auto mid=MPI_Wtime();
    const double result=indexed(q,&b);
    audit.before+=mid-t;
    audit.after+=MPI_Wtime()-mid;
    ++audit.calls;
    if ((a!=b || d!=result) && ++audit.differences==1)
      std::cerr<<std::setprecision(17)<<"nearest mismatch xyz="<<q.x<<','<<q.y<<','<<q.z
               <<" before="<<a<<','<<d<<" after="<<b<<','<<result<<std::endl;
    if (nearest) *nearest=b;
    return result;
  };

  // P0.4: Adaptive UV domain-covering''')
    main=Path('replay.inc').read_text()
    main=replace(main,'checkBox();','Stress();')
    main=replace(main,'{2,1}','{2}')
    main=replace(main,'std::ifstream input("wall-"','std::ifstream input("../goal_box1/wall-"')
    main=replace(main,'cost = {};\n      by_face.clear();','audit = {};')
    out=main.index('      out << std::setprecision(17) << "event rank queries')
    main=main[:out]+'''      out << "event rank indices largest bytes build_s queries different scan_s tree_s forward reverse total KiB\\n"
          << std::setprecision(17) << event << ' ' << rank << ' ' << audit.indices << ' ' << audit.largest
          << ' ' << audit.bytes << ' ' << audit.build << ' ' << audit.calls << ' ' << audit.differences
          << ' ' << audit.before << ' ' << audit.after << ' ' << audit.forward << ' ' << audit.reverse
          << ' ' << elapsed << ' ' << usage.ru_maxrss << '\\n';
'''+main[main.index('      out.close();\n      if (!rank)'):]
    main=replace(main,'cost.recovered + cost.fallback != cost.legacy + cost.new_fail','audit.differences != 0')
    return '#include <iomanip>\n'+new+'\n'+main
