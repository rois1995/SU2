namespace SU2NativeLocal3D {
namespace study {
// Labels are recorded at emission. Neither row heights nor normal directions depend on realized tet shape.
static std::array<Tensor,4> RowField(const WallSurfaceMesh& wall, const BLWallFrame& frame,
                                     const std::vector<BLWallSpec>& specs, const std::vector<Tensor>& sensor,
                                     IndexedLayer::Source source, const std::array<Tensor,4>& transitioned) {
  const auto& tri = wall.triangles.at(source.face);
  std::array<Point,3> mid;
  std::array<double,3> step;
  for (unsigned j = 0; j < 3; ++j) {
    const auto v = tri[j];
    const auto growth = specs.at(frame.vertex_spec[v]).growth;
    const auto first = frame.h0_loc.at(v);
    double h = first;
    for (unsigned k = 1; k < source.layer; ++k) h *= growth;
    step[j] = h;
    const double depth = growth == 1. ? first * (source.layer-1) : (h-first)/(growth-1.);
    const auto center = depth + .5*h;
    const double m = frame.miter_scale[v];
    const double offset = std::min(first,center)*m + std::max(0.,center-first)*std::min(m,2.85);
    mid[j] = Add(wall.coords[v],Scale(frame.growth_dir[v],offset));
  }
  const auto area = Cross(Sub(mid[1],mid[0]),Sub(mid[2],mid[0]));
  if (!(Norm(area)>0.)) throw std::runtime_error("Undefined mid-layer frame");
  const auto n = Scale(area,1./Norm(area));
  std::array<Tensor,3> target;
  for (unsigned j = 0; j < 3; ++j) {
    target[j] = sensor.at(tri[j]);
    Constrain(target[j],n,step[j]);
  }
  std::array<Tensor,4> result{};
  for (unsigned i = 0; i < 4; ++i) {
    auto& t = result[i];
    const unsigned j = (source.columns>>(2*i)) & 3;
    if (j == 3) {
      if (source.layer != 1) throw std::runtime_error("Unexpected cap above the wall");
      const auto mean = [&](double Tensor::*m) { return (target[0].*m+target[1].*m+target[2].*m)/3.; };
      t = {mean(&Tensor::xx),mean(&Tensor::xy),mean(&Tensor::xz),mean(&Tensor::yy),mean(&Tensor::yz),mean(&Tensor::zz)};
    } else {
      const auto& a = sensor[tri[j]];
      const auto& b = transitioned[i];
      t = target[j];
      t.xx += b.xx-a.xx; t.xy += b.xy-a.xy; t.xz += b.xz-a.xz;
      t.yy += b.yy-a.yy; t.yz += b.yz-a.yz; t.zz += b.zz-a.zz;
    }
  }
  return result;
}

static void CheckLayers(int rank, const WallSurfaceMesh& wall, const BLWallFrame& frame,
                        const std::vector<BLWallSpec>& specs, const IndexedLayer& data, const Owned& boundary) {
  if (data.labels.size()!=boundary.size()+data.cells.size()) throw std::runtime_error("Missing layer labels");
  auto cell = data.cells.begin();
  auto face = boundary.begin();
  std::ofstream out("rows-"+std::to_string(rank)+".csv");
  out.exceptions(std::ios::badbit | std::ios::failbit);
  out.precision(17);
  out << "id,panel,layer,shape,L,axial,margin,longest\n";
  Id previous=0;
  for (const auto& source : data.labels) {
    OwnedCell row;
    if (face != boundary.end() && (cell == data.cells.end() || face->first < cell->id)) {
      row=face++->second;
    } else {
      if (cell==data.cells.end() || cell->triangle!=source.face || cell->layer!=source.layer)
        throw std::runtime_error("Inconsistent layer order");
      row.cell.id=cell->id;
      for (unsigned i=0; i<4; ++i) {
        const auto& vertex=data.nodes.at(cell->v[i]);
        row.cell.v[i]=vertex.node;
        row.sensor[i]=vertex.metric;
      }
      row.sensor_present=true;
      ++cell;
    }
    if (!row.sensor_present || row.cell.id<=previous) throw std::runtime_error("Missing sensor or repeated cell");
    previous=row.cell.id;
    row.sensor=RowField(wall,frame,specs,data.sensor,source,row.sensor);
    const auto margin=NodalMargin(row);
    double longest=0.;
    bool axial=false;
    for (unsigned i=0; i<3; ++i)
      for (unsigned j=i+1; j<4; ++j) {
        const auto length=NodalEdgeLength(row,i,j);
        const unsigned a=(source.columns>>(2*i)) & 3, b=(source.columns>>(2*j)) & 3;
        if (!(length>0.) || !std::isfinite(length)) throw std::runtime_error("Invalid protected length");
        longest=std::max(longest,length);
        axial |= a==b && a<3 && length>SU2Native3D::MaximumMetricEdge;
      }
    const bool poor=margin<1., large=longest>SU2Native3D::MaximumMetricEdge;
    if (poor || large)
      out << row.cell.id << ',' << source.face << ',' << unsigned(source.layer) << ',' << poor << ',' << large
          << ',' << axial << ',' << margin << ',' << longest << '\n';
  }
  if (cell!=data.cells.end() || face!=boundary.end()) throw std::runtime_error("Unmeasured cell");
  out.close();
  std::cout << "ROW_CELLS rank=" << rank << " count=" << data.labels.size() << std::endl;
}
}  // namespace study
}  // namespace SU2NativeLocal3D
