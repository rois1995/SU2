void Improve(World& world, BLExtrusionResult& extrusion, const std::vector<BLWallSpec>& specs, Owned& layers,
             Owned& outer, double floor) {
  auto& survey = rows::census;
  auto& stars = survey.stars;
  survey.stations.Report(world,*survey.frame,extrusion);
  survey.phase = rows::Census::Route;
  const auto start = world.seconds();
  stars.Prepare(world,floor);
  survey.Retained(layers,specs,outer,world.rank);
  if (!world.rank) std::cout << "BL_ROUTE seconds=" << world.seconds()-start << std::endl;
  stars.Solve(world);
  stars.Install(layers);
  stars.Install(outer);
  auto& skin = extrusion.outer_skin;
  for (size_t j = 0; j < skin.coords.size(); ++j)
    skin.coords[j] = stars.Current({skin.vertex_ids[j],skin.coords[j]});
  if (!world.rank) std::cout << "BL_MOVED seconds=" << world.seconds()-start << std::endl;
  study::tag = "2";
  survey.phase = rows::Census::Verify;
  survey.Start(*survey.wall,*survey.frame,extrusion,world.rank);
  survey.stations.Init(survey.wall->coords.size(),specs);
  survey.Retained(layers,specs,outer,world.rank);
  survey.stations.Report(world,*survey.frame,extrusion);
  AuditExterior(outer,world.rank,"outer-after-2");
}

#include "checks.inc"
