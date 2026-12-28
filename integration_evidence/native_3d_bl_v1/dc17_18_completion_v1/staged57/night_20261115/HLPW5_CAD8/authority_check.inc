// Observe the actual prepared reference in two independent MPI jobs. No adaptation follows this hook.
{
  const auto* params = pending.original->Parameters();
  if (!params || !params->CADAttachment()) throw std::runtime_error("Missing CAD state");
  const auto& cad = *params->CADAttachment();
  const std::string prefix = loaded ? "reloaded" : "initial";
  if (config.GetMesh_FileName() != "HLPW5_TC1_Adapt.su2") throw std::runtime_error("Unexpected diagnostic path");
  const std::string path = loaded ? "roundtrip.native_ref" : config.GetMesh_FileName()+".native_ref";
  if (SU2_MPI::GetRank() == MASTER_NODE && std::ifstream(path)) throw std::runtime_error("Diagnostic output exists");
  SU2Native3D::WriteReference(path,pending,ceiling,held);
  if (SU2_MPI::GetRank() == MASTER_NODE) try {
    SU2NativeGeometry::AtlasBudget budget;
    budget.maximum_bytes = ceiling;
    budget.caller_bytes = held;
    budget.maximum_integer_bits = SU2NativeLocal3D::SurfaceAtlasIntegerBits();
    SU2NativeLocal3D::StateSurfaceGeometry surface(pending.original,budget);
    std::ofstream out(prefix+".csv");
    out << "kind,id,marker,dim,feature,u,v,mobility\n" << std::setprecision(17);
    size_t missing = 0, mapped = 0;
    for (const auto& f : pending.facets) {
      if (cad.planar_markers.count(f.marker) || cad.excluded_markers.count(f.marker)) continue;
      const auto it = cad.facet_to_cad_face.find(f.id);
      if (it == cad.facet_to_cad_face.end() || it->second < 0) ++missing;
      else ++mapped;
      out << "F," << f.id << ',' << pending.marker_names.at(f.marker) << ",2,"
          << (it == cad.facet_to_cad_face.end() ? -1 : it->second) << ",,,\n";
    }
    for (const auto& row : params->Records()) {
      const auto& b = row.second.point.binding;
      out << "B," << row.first << ',' << b.version << ',' << b.dimension << ',' << b.feature
          << ',' << b.u << ',' << b.v << ',' << surface.Dimension(row.first) << '\n';
    }
    auto write = [&](char tag, const auto& entries) {
      for (const auto& [id, a] : entries)
        out << tag << ',' << id << ",," << unsigned(a.dim) << ',' << a.entity_id << ',' << a.u << ',' << a.v << ",\n";
    };
    write('V',cad.vertex_associations);
    write('R',cad.ref_vertex_associations);
    out.close();
    if (!out || missing || mapped != 77264 || pending.facets.size() != 85104 || params->Records().size() != 42554)
      throw std::runtime_error("Incomplete prepared authority");
    std::cout << "AUTHORITY_DONE mode=" << prefix << " facets=" << pending.facets.size()
              << " mapped=" << mapped << " vertices=" << cad.vertex_associations.size()
              << " original=" << cad.ref_vertex_associations.size() << " records=" << params->Records().size()
              << std::endl;
  } catch (const std::exception& e) {
    failure.Set(2,0,e.what());
  }
  CollectiveFailure(failure,CURRENT_FUNCTION);
  failure.Set(1,0,"Intentional stop after reference capture.");
  CollectiveFailure(failure,CURRENT_FUNCTION);
}
