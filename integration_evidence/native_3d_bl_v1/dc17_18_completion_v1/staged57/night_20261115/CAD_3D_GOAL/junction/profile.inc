      if (rec.face0 >= 0 && rec.face1 >= 0) {
        const int owners[] = {rec.face0, rec.face1};
        double lo[2], hi[2];
        Handle(Geom2d_Curve) uv[2];
        for (int k = 0; k < 2; ++k)
          uv[k] = BRep_Tool::CurveOnSurface(edge, impl->faces[owners[k]].face, lo[k], hi[k]);
        const int count = std::min(rec.face0,rec.face1)==6 && std::max(rec.face0,rec.face1)==17 ? 4096 : 256;
        for (int j = 0; j <= count; ++j) {
          const double f = double(j)/count, t = first+f*(last-first);
          const auto q = curve->Value(t);
          Point p{q.X(), q.Y(), q.Z()}, a[2], b[2];
          double error = 0.;
          bool projected = true, direct = true;
          for (int k = 0; k < 2; ++k) {
            const auto& face = impl->faces[owners[k]];
            projected &= eval_face_normal(owners[k], p, a[k]);
            if (uv[k].IsNull() || t < lo[k] || t > hi[k]) { direct = false; continue; }
            try {
              const auto u = uv[k]->Value(t);
              BRepAdaptor_Surface surface(face.face, Standard_False);
              error = std::max(error, q.Distance(surface.Value(u.X(),u.Y())));
              BRepLProp_SLProps props(surface,u.X(),u.Y(),1,1e-7);
              if (!props.IsNormalDefined()) { direct = false; continue; }
              gp_Dir n = props.Normal();
              if (face.reversed) n.Reverse();
              b[k] = {n.X(),n.Y(),n.Z()};
            } catch (const Standard_Failure&) { direct=false; }
          }
          profile << eid << ',' << rec.face0 << ',' << rec.face1 << ',' << rec.smooth_seam << ',' << f << ',' << t
                  << ',' << p.x << ',' << p.y << ',' << p.z << ',' << (projected?Dot(a[0],a[1]):NAN)
                  << ',' << (direct?Dot(b[0],b[1]):NAN) << ',' << (direct?error:NAN)
                  << ',' << BRep_Tool::Tolerance(edge) << ',' << BRep_Tool::SameParameter(edge) << '\n';
        }
      }
