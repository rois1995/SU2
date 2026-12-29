namespace SU2NativeLocal3D {
void CheckJunctions(World& world, StateSurfaceGeometry& geometry) {
  const auto& original=geometry.State();
  const auto& source=original.CADAttachment()->ref_vertex_associations;
  std::ofstream out("endpoint-"+std::to_string(world.rank)+".csv");
  out<<"a,b,junction,left,right,code,back,dim,feature,x,y,z,same,minimum\n"<<std::setprecision(17);
  for (const std::array<Id,3>& query : std::vector<std::array<Id,3>>{
         {600,601,63},{5601,5602,98},{5622,5623,97},{5646,5647,96},{5755,5756,93},
         {5779,5780,92},{8233,9675,112},{25533,42443,113}}) {
    const auto [i,j,vertex]=query;
    const auto faces=original.IncidentFaces({i,j});
    if (!faces[0] || !faces[1]) throw std::runtime_error("Missing test seam");
    const auto& a=*original.Find(i);
    const auto& b=*original.Find(j);
    const auto corner=[&](const BoundaryPoint& p) {
      auto pos=source.find(p.binding.feature);
      if (p.binding.dimension!=0 || pos==source.end() || pos->second.dim!=0) return -1;
      return pos->second.entity_id;
    };
    const auto cut=geometry.Place({a.node,b.node},{*faces[0],*faces[1]},219474);
    const auto back=geometry.Place({b.node,a.node},{*faces[1],*faces[0]},219474);
    const auto& p=cut.point.node.p;
    const auto& q=back.point.node.p;
    auto d=[&](Point x){return std::hypot(p.x-x.x,p.y-x.y,p.z-x.z);};
    out<<i<<','<<j<<','<<vertex<<','<<corner(a)<<','<<corner(b)<<','<<int(cut.refusal)<<','<<int(back.refusal)<<','
       <<cut.point.binding.dimension<<','<<cut.point.binding.feature<<','<<p.x<<','<<p.y<<','<<p.z<<','
       <<(p.x==q.x && p.y==q.y && p.z==q.z && cut.point.binding.feature==back.point.binding.feature &&
          cut.point.binding.dimension==back.point.binding.dimension)<<','<<std::min(d(a.node.p),d(b.node.p))<<'\n';
  }
  out.close();
  if (!out) throw std::runtime_error("Lost junction test output");
}
}  // namespace SU2NativeLocal3D
