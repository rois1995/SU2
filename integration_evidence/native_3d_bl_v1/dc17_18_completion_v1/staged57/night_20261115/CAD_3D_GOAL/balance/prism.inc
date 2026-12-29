// For one sealed wall. Only read prescribed data from the column archive.
namespace forecast {
using Vector = std::array<double,3>;
struct Column {
  double h, last;
  Point wall, first, mid;
  PointRow skin;
  Vector area{};
};
static Point offset(Point p, Point d, double s) {
  return {p.x + s*d.x, p.y + s*d.y, p.z + s*d.z};
}
static Column plan(Point x, Point direction, double h, double growth, double miter, double limit) {
  if (!(h>0 && growth>=1 && miter>=1 && limit>=h)) throw std::runtime_error("Invalid column input");
  double depth=0, step=h, last=0;
  for (int i=0;i<48;++i) {
    const double room=limit-depth;
    if (room<=1.e-15 || room<.25*step) break;
    depth+=std::min(room,step);
    last=step;
    step*=growth;
  }
  Column out{h,last,x,offset(x,direction,h*miter),offset(x,direction,.5*h*miter),{}};
  out.skin.node.p=offset(x,direction,h*miter+(depth-h)*std::min(miter,2.85));
  return out;
}

static std::map<Id,Column> load() {
  std::ifstream input("original.csv");
  std::string line;
  std::getline(input,line);
  if (line!="wall,front,x,y,z,nominal,pred_fixed,pred_sampled,pred_actual,h0_no_altitude,h0,altitude,target_T,layers,top_x,top_y,top_z,dx,dy,dz,miter,growth")
    throw std::runtime_error("Unexpected header");
  std::map<Id,Column> data;
  while (std::getline(input,line)) {
    std::replace(line.begin(),line.end(),',',' ');
    std::istringstream s(line);
    Point x,d;
    Id id;
    double h,limit,angle,g,skip;
    if (!(s>>id>>skip>>x.x>>x.y>>x.z>>skip>>skip>>skip>>skip>>skip>>h>>skip>>limit
           >>skip>>skip>>skip>>skip>>d.x>>d.y>>d.z>>angle>>g) ||
        !data.emplace(id,plan(x,d,h,g,angle,limit)).second)
      throw std::runtime_error("Column archive");
  }
  if (!input.eof() || data.size()!=10570) throw std::runtime_error("Missing or repeated column");
  const auto unit=plan({0,0,0},{0,0,1},1.,2.,1.,7.);
  if (unit.skin.node.p.z!=7. || unit.last!=4. || unit.first.z!=1.) throw std::logic_error("Growth check");
  return data;
}

static double first_row(const std::array<const PointRow*,3>& base, const std::array<const Column*,3>& col) {
  const double inf=std::numeric_limits<double>::infinity();
  Point n,wall;
  if (!CADUnitNormal(col[0]->mid,col[1]->mid,col[2]->mid,n) ||
      !CADUnitNormal(col[0]->wall,col[1]->wall,col[2]->wall,wall)) return inf;
  OwnedCell row{};
  row.sensor_present=true;
  double h=0;
  for (int j=0;j<3;++j) {
    row.sensor[j]=base[j]->tensor;
    Constrain(row.sensor[j],{n.x,n.y,n.z},col[j]->h);
    h+=col[j]->h;
  }
  double best=inf;
  std::array<int,3> order{0,1,2};
  do {
    const auto p=col[order.front()]->first, origin=col[order.front()]->wall;
    const double ratio=3.*((p.x-origin.x)*wall.x+(p.y-origin.y)*wall.y+(p.z-origin.z)*wall.z)/h;
    if (!(ratio>=.9 && ratio<=1.08)) continue;
    for (int j=0;j<3;++j) row.cell.v[j]=base[j]->node;
    double penalty=0;
    for (int v:order) {
      row.cell.v[3].p=col[v]->first;
      row.sensor[3]=row.sensor[v];
      const double margin=NodalMargin(row);
      if (!(margin>0)) {penalty=inf;break;}
      penalty=std::max(penalty,1./margin);
      for (unsigned j=1;j<4;++j)
        for (unsigned i=0;i<j;++i)
          penalty=std::max(penalty,NodalEdgeLength(row,i,j)/SU2Native3D::MaximumMetricEdge);
      if (penalty>=best) break;
      row.cell.v[v].p=col[v]->first;
    }
    best=std::min(best,penalty);
  } while (std::next_permutation(order.begin(),order.end()));
  return best;
}
}  // namespace forecast
