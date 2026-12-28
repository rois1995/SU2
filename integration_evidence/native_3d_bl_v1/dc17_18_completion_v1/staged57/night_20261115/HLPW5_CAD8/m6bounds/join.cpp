// Check possible adjacency on an independent import in mm. Never feed an inferred edge to SU2.
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepCheck_Shell.hxx>
#include <BRep_Tool.hxx>
#include <BRepTools.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <Geom_Surface.hxx>
#include <IGESControl_Reader.hxx>
#include <Interface_Static.hxx>
#include <Precision.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Shell.hxx>
#include <TopoDS_Vertex.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <set>
#include <vector>

using Charts = std::vector<Handle(Geom_Surface)>;

int index(const Charts& charts, const TopoDS_Shape& f) {
  auto h=BRep_Tool::Surface(TopoDS::Face(f));
  auto it=std::find(charts.begin(),charts.end(),h);
  return it==charts.end() ? -1 : int(it-charts.begin());
}

void inspect(const TopoDS_Shape& s, const Charts& charts) {
  TopTools_IndexedMapOfShape faces, vertices, shells;
  TopExp::MapShapes(s,TopAbs_FACE,faces);
  TopExp::MapShapes(s,TopAbs_VERTEX,vertices);
  TopExp::MapShapes(s,TopAbs_SHELL,shells);
  TopTools_IndexedDataMapOfShapeListOfShape edges;
  TopExp::MapShapesAndAncestors(s,TopAbs_EDGE,TopAbs_FACE,edges);
  BRepCheck_Analyzer geom(s,true,false,true);
  BRepCheck_Analyzer topo(s,false);
  std::set<int> seen;
  for (int i=1;i<=faces.Extent();++i) {
    auto f=faces(i);
    const int key=index(charts,f);
    if (key>=0) seen.insert(key);
    std::cout<<"face="<<key<<" sense="<<f.Orientation()<<" valid="<<geom.IsValid(f)<<'\n';
  }
  double edge_tol=0, vertex_tol=0;
  int paired=0, bad=0, free=0, root=0, oriented=0;
  for (int i=1;i<=vertices.Extent();++i)
    vertex_tol=std::max(vertex_tol,BRep_Tool::Tolerance(TopoDS::Vertex(vertices(i))));
  for (int i=1;i<=edges.Extent();++i) {
    auto e=TopoDS::Edge(edges.FindKey(i));
    const auto& inc=edges.FindFromIndex(i);
    edge_tol=std::max(edge_tol,BRep_Tool::Tolerance(e));
    const int a=index(charts,inc.First());
    if (inc.Extent()==2) {
      ++paired;
      const int b=index(charts,inc.Last());
      int balance=0;
      for (auto& f:inc) for (TopExp_Explorer t(f,TopAbs_EDGE);t.More();t.Next())
        if (e.IsSame(t.Current())) balance+=t.Current().Orientation()==TopAbs_FORWARD ? 1 : -1;
      if (a!=b && balance==0) ++oriented;
      std::cout<<"pair="<<std::min(a,b)<<'/'<<std::max(a,b)<<" balance="<<balance;
    } else if (inc.Extent()==1) {
      ++free;
      BRepAdaptor_Curve c(e);
      double ymax=0;
      for (int k=0;k<=20;++k)
        ymax=std::max(ymax,std::abs(c.Value(c.FirstParameter()+(c.LastParameter()-c.FirstParameter())*k/20.).Y()));
      if (ymax<=Precision::Confusion()) ++root;
      std::cout<<"free="<<a<<" sample_abs_y_mm="<<ymax;
    } else {
      ++bad;
      std::cout<<"other_incidence="<<inc.Extent();
    }
    std::cout<<" id="<<i-1<<" tol_mm="<<BRep_Tool::Tolerance(e)<<" valid="<<geom.IsValid(e)<<'\n';
  }
  for (int i=1;i<=shells.Extent();++i) {
    const auto& sh=TopoDS::Shell(shells(i));
    BRepCheck_Shell check(sh);
    std::cout<<"shell="<<i<<" orientation_status="<<check.Orientation()<<" valid="<<geom.IsValid(sh)<<'\n';
  }
  std::cout<<"result faces="<<faces.Extent()<<" original_supports="<<seen.size()<<" shells="<<shells.Extent()
           <<" edges="<<edges.Extent()<<" vertices="<<vertices.Extent()<<" paired="<<paired<<" opposite="<<oriented
           <<" free="<<free<<" sampled_root="<<root<<" other="<<bad<<" max_vertex_mm="<<vertex_tol
           <<" max_edge_mm="<<edge_tol<<" topo="<<topo.IsValid()<<" geom="<<geom.IsValid()<<std::endl;
}

int main(int argc,char **argv) {
  if (argc!=2) return 2;
  for (int mode=0;mode<3;++mode) {
    IGESControl_Reader input;
    Interface_Static::SetCVal("xstep.cascade.unit","MM");
    if (input.ReadFile(argv[1])!=IFSelect_RetDone) return 3;
    input.TransferRoots();
    const auto s=input.OneShape();
    TopTools_IndexedMapOfShape faces,edges;
    TopExp::MapShapes(s,TopAbs_FACE,faces);
    TopExp::MapShapes(s,TopAbs_EDGE,edges);
    if (faces.Extent()!=8 || edges.Extent()!=30) return 4;
    Charts charts;
    for (int i=1;i<=faces.Extent();++i) charts.push_back(BRep_Tool::Surface(TopoDS::Face(faces(i))));
    std::cout<<std::setprecision(12)<<"trial="<<mode<<" confusion_mm="<<Precision::Confusion()<<'\n';
    if (!mode) {
      inspect(s,charts);
      continue;
    }
    BRepBuilderAPI_Sewing sew(Precision::Confusion());
    sew.SetLocalTolerancesMode(mode==2);
    sew.SetNonManifoldMode(false);
    sew.Add(s);
    sew.Perform();
    std::cout<<"local_tolerances="<<sew.LocalTolerancesMode()<<" adjacent="<<sew.NbContigousEdges()
             <<" multiple="<<sew.NbMultipleEdges()<<" removed="<<sew.NbDeletedFaces()<<'\n';
    if (sew.SewedShape().IsNull()) return 5;
    inspect(sew.SewedShape(),charts);
  }
}
