    NormalDerivative fit;
    for (uint32_t w : v_nbrs[v]) {
      const auto dx = Sub(wall.coords[w], wall.coords[v]);
      const auto dn = Sub(frame.normal[w], frame.normal[v]);
      fit.Add(Dot(dx, frame.tangent1[v]), Dot(dx, frame.tangent2[v]), Dot(dn, frame.tangent1[v]),
              Dot(dn, frame.tangent2[v]));
    }
    const auto curvatures = fit.PrincipalCurvatures();
    frame.k1[v] = curvatures[0];
    frame.k2[v] = curvatures[1];
