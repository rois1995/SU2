void AuditFinal(World& world, const Owned& working, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                const std::vector<BLWallSpec>& specs, const BLExtrusionResult& extrusion, const BLRowChanges& changes,
                const BLProtectionState& protection, bool final) {
  rows::March march;
  rows::Census observer;
  rows::Local(world,[&] {
    march.Init(wall.coords.size(),specs);
    rows::Survey survey{wall,frame,specs,extrusion,changes,protection,working};
    if (final) observer.Start(wall,frame,extrusion,world.rank);
    survey.Visit([&](const OwnedCell& row,uint8_t k,uint32_t panel,const rows::Corners& corner,const Vec3& axis,
                     const std::array<double,4>& step,unsigned middle,bool strip,const rows::Quality* cap) {
      if (cap) throw std::logic_error("Unadvanced wall face in observer");
      if (k) {
        const auto& t = wall.triangles.at(panel);
        for (unsigned j = 0; j < 4; ++j)
          if (corner[j] < 3) march.See(wall,frame,extrusion,t[corner[j]],row.cell.v[j]);
      }
      if (final) {
        observer.Cell(row,k,panel,corner,axis,step,middle,strip);
      } else if (k) {
        rows::Quality q;
        q.Count(row);
        observer.totals[k].add(q,1);
      }
    });
    if (!final) {
      std::ofstream out("unbound-" + study::tag + "-" + std::to_string(world.rank) + ".csv");
      out.exceptions(std::ios::badbit | std::ios::failbit);
      for (unsigned k=1; k<=255;++k) {
        const auto& t=observer.totals[k];
        if (t.count) out << k << t << '\n';
        using rows::Ledger;
        for (auto member : {&Ledger::count, &Ledger::q, &Ledger::jac, &Ledger::length, &Ledger::shape, &Ledger::any})
          if (t.*member != rows::original[k].*member - rows::retired[k].*member + rows::inserted[k].*member)
            throw std::logic_error("Incorrect prebinding BL ledger at " + std::to_string(k));
      }
      out.close();
      return;
    }
    observer.Close(protection.cell_layer.size(),working.size()-protection.cell_layer.size(),world.rank);
    AuditExterior(working,world.rank,"outer-after-" + study::tag,&protection);
    if (!world.rank) {
      const auto& skin = extrusion.outer_skin;
      std::ofstream out("front-" + study::tag + ".csv");
      out.exceptions(std::ios::badbit | std::ios::failbit);
      for (const auto& f : skin.triangles)
        out << skin.vertex_ids.at(f[0]) << ',' << skin.vertex_ids.at(f[1]) << ',' << skin.vertex_ids.at(f[2]) << '\n';
      out.close();
    }
  });
  march.Report(world,frame,extrusion,final);
  if (!final) return;
  // Retain full stars at low ends of long inter-layer edges and around severe cells.
  // This includes passing neighbours, shared faces and the exterior on all owners.
  const std::vector<Id> local(observer.supports.begin(),observer.supports.end());
  const auto all=CPassiveComm::Allgatherv(local,nullptr,world.comm);
  rows::Local(world,[&] {
    observer.supports.insert(all.begin(),all.end());
    struct Neighbour {
      Id id, v[4];
      Point p[4];
      Tensor field[4];
      Vec3 normal;
      double step[4];
      uint32_t panel;
      uint8_t level, boundary, skin, selected, corner[4], station[4];
    };
    static_assert(sizeof(Neighbour)==400);
    std::ofstream out("neighbours-" + study::tag + "-" + std::to_string(world.rank) + ".bin",std::ios::binary);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    const rows::Survey survey{wall,frame,specs,extrusion,changes,protection,working};
    survey.Visit([&](const OwnedCell& row,uint8_t k,uint32_t panel,const rows::Corners& corner,const Vec3& axis,
                     const std::array<double,4>& step,unsigned middle,bool strip,const rows::Quality*) {
      const auto& nodes=row.cell.v;
      unsigned keep=0;
      for (unsigned j=0;j<4;++j)
        if (observer.supports.count(nodes[j].id)) keep|=1u<<j;
      if (!keep) return;
      Neighbour item{};
      item.id=row.cell.id;
      item.panel=panel;
      item.level=k;
      item.selected=keep;
      item.normal=axis;
      for (unsigned j=0;j<4;++j) {
        const auto id=nodes[j].id;
        item.v[j]=id;
        item.p[j]=nodes[j].p;
        item.field[j]=row.sensor[j];
        if (row.physical[j].present) item.boundary|=1u<<j;
        if (extrusion.outer_skin.id_to_index.count(id)) item.skin|=1u<<j;
        if (!k) continue;
        item.step[j]=step[j];
        item.corner[j]=corner[j] + (strip ? 128 : 0);
        item.station[j]=corner[j]==3 ? 255 : corner[j]>=6 ? middle :
                        id>study::first ? study::level.at(id-study::first) : 0;
      }
      out.write(reinterpret_cast<const char*>(&item),sizeof(item));
    });
    out.close();
  });
}
