    // The incidence of a chart and membership in the trimmed interval have distinct contracts.
    {
      SU2NativeGeometry::AtlasBudget verify;
      verify.maximum_bytes=ceiling;
      verify.caller_bytes=peak;
      verify.maximum_integer_bits=bl::SurfaceAtlasIntegerBits();
      verify.maximum_work=65ull*1224216*SU2NativeGeometry::MappedFacetReference::ClearanceWork;
      bl::StateSurfaceGeometry local(state.original,verify);
      const auto& original=*state.original->Parameters();
      const auto& cad=*original.CADAttachment();
      Id next=219474;
      const auto parent=[&](Id a,Id b,int dimension,Id entity) {
        const auto faces=original.IncidentFaces({a,b});
        if (!faces[0] || !faces[1]) throw std::runtime_error("Missing trim parents");
        auto cut=local.Place({original.Find(a)->node,original.Find(b)->node},{*faces[0],*faces[1]},next++);
        if (!cut.Accepted() || cut.point.binding.dimension!=dimension || cut.point.binding.feature!=entity ||
            !SU2NativeGeometry::IsCADBinding(cut.point.binding)) throw std::runtime_error("Wrong reopened cut");
        return cut;
      };
      auto incident=parent(600,601,0,63).point;
      auto foreign=parent(8233,9675,1,137).point;
      const auto side=cad.model->VertexIncidentFaces(63);
      const auto [left,right]=cad.model->EdgeFaces(137);
      if (std::find(side.begin(),side.end(),17)==side.end() ||
          left==17 || right==17 || left==24 || right==24) throw std::runtime_error("Invalid control supports");
      auto cut=parent(5622,5623,0,97);
      const auto mid=cut.point;
      local.Accept(std::move(cut));
      const auto faces=original.IncidentFaces({5622,5623});
      std::array<SurfaceFace,2> pair{*faces[0],*faces[1]};
      for (auto& f:pair) std::replace(f.v.begin(),f.v.end(),Id{5623},mid.node.id);
      if (!original.MixedSeamFaces(pair[0].facet,pair[1].facet)) throw std::runtime_error("Expected mixed seam");
      const auto& outer=*original.Find(5622);
      const auto child=local.Place({outer.node,mid.node},pair,next++);
      const auto& p=child.point;
      if (!child.Accepted() || child.children.size()!=2 || p.binding.dimension!=1 || p.binding.feature!=113)
        throw std::runtime_error("Missing split on member 113");
      incident.node.id=foreign.node.id=p.node.id;
      const auto interval=[&](const BoundaryPoint& a,const BoundaryPoint& b) {
        return original.ResolveCADCurveInterval(a,b,pair[0].facet,pair[1].facet);
      };
      unsigned rejected=0;
      for (const auto& [key,trace]:child.children) {
        const auto& end=key[0]==outer.node.id || key[1]==outer.node.id ? outer : mid;
        if (cad.facet_to_cad_face.at(trace.pieces.at(0).facet)!=17 || !interval(end,p) || !interval(p,end) ||
            interval(end,incident) || interval(incident,end)) throw std::runtime_error("Invalid curve membership");
        BoundaryPoints points{{end.node.id,end},{p.node.id,incident}};
        auto proof=trace;
        original.BindCADTraceEnds(key,proof,points,verify);
        points.at(p.node.id)=foreign;
        try {
          original.BindCADTraceEnds(key,proof,points,verify);
        } catch (const std::invalid_argument& error) {
          if (std::string(error.what())!="No incident chart for child CAD trace.") throw;
          ++rejected;
        }
      }
      if (rejected!=2) throw std::runtime_error("Accepted unrelated CAD chart");
      std::cout << "TRACE_REOPEN valid=4 bad_interval=4 incident=2 bad_chart=" << rejected << std::endl;
    }
