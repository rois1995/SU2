// A half block ends at a single slip plane. Only the separate roof changes length.
#include <BRepPrimAPI_MakeBox.hxx>
#include <STEPControl_Writer.hxx>

int main() {
  const auto body = BRepPrimAPI_MakeBox(gp_Pnt(-.5, .25, 0.), 1., .5, .5).Shape();
  for (double gap : {0., .02}) {
    const auto roof = BRepPrimAPI_MakeBox(gp_Pnt(-1.5, 1., 0.), 3. + gap, .25, 1.).Shape();
    STEPControl_Writer writer;
    if (writer.Transfer(body, STEPControl_AsIs) != IFSelect_RetDone ||
        writer.Transfer(roof, STEPControl_AsIs) != IFSelect_RetDone ||
        writer.Write(gap ? "block_strip.stp" : "block.stp") != IFSelect_RetDone)
      return 1;
  }
}
